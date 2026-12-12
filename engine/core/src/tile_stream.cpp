#include "planet/tile_stream.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <sstream>
#include <unordered_set>

namespace planet::world {
namespace {
constexpr double pi = std::numbers::pi;

double dot3(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
double norm3(const Vec3& a) { return std::sqrt(dot3(a, a)); }
Vec3 scale3(const Vec3& a, double s) { return {a[0] * s, a[1] * s, a[2] * s}; }
Vec3 add3(const Vec3& a, const Vec3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
Vec3 sub3(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 unit3(const Vec3& a) { return scale3(a, 1.0 / norm3(a)); }
double angle_between(const Vec3& a, const Vec3& b) { return std::acos(std::clamp(dot3(a, b) / (norm3(a) * norm3(b)), -1.0, 1.0)); }

std::uint64_t pack(const TileKey& k) {
  return (std::uint64_t(k.face) << 61) | (std::uint64_t(k.level) << 56) | (std::uint64_t(k.x) << 28) | std::uint64_t(k.y);
}
TileKey parent_of(const TileKey& k) { return {k.face, k.level - 1, k.x / 2, k.y / 2}; }

// Same as continuous_level, from the radius alone.
double level_for(double radius_m, double distance_m, const LodParams& lod) {
  const double focal_px = 0.5 * lod.viewport_px / std::tan(0.5 * lod.vertical_fov_rad);
  const double l = std::log2(radius_m * level_spacing_rad(0) * focal_px / (std::max(distance_m, 1e-3) * lod.vertex_px));
  return std::clamp(l, 0.0, static_cast<double>(max_level));
}

struct Node {
  TileKey key;
  double distance_m;
};

// Tile centre direction and angular radius (to its farthest corner).
void tile_cap(const TileKey& k, Vec3& centre, double& radius) {
  const double size = std::ldexp(2.0, -k.level);
  const double s0 = -1.0 + (static_cast<double>(k.x) + 0.5) * size, t0 = -1.0 + (static_cast<double>(k.y) + 0.5) * size;
  centre = face_direction(k.face, s0, t0);
  // Equal-angle cube map: one unit of s or t spans at most pi/4 radians along each axis, so the
  // centre-to-corner angle is at most (pi/4) * (size/2) * sqrt(2). Conservative and trig-free.
  radius = 0.25 * pi * 0.5 * size * std::numbers::sqrt2;
}

// view_cone = false selects all around the camera (omnidirectional prefetch).
void select_into(const StreamCamera& cam, const StreamParams& p, std::vector<Node>& leaves, std::vector<Node>& ancestors,
                 bool view_cone = true) {
  const double r = norm3(cam.position_m), R = p.radius_m;
  const double camera_horizon = std::acos(std::min(1.0, R / std::max(r, R)));
  const double tan_v = std::tan(0.5 * p.lod.vertical_fov_rad), tan_h = tan_v * p.aspect;
  const double half_v = std::atan(tan_v), half_h = std::atan(tan_h);
  const double half_diag = std::atan(std::sqrt(tan_v * tan_v + tan_h * tan_h));
  const Vec3 up = scale3(cam.position_m, 1.0 / r);
  // Camera basis: right is level with the ground under the camera.
  Vec3 right{cam.forward[1] * up[2] - cam.forward[2] * up[1], cam.forward[2] * up[0] - cam.forward[0] * up[2],
             cam.forward[0] * up[1] - cam.forward[1] * up[0]};
  right = norm3(right) > 1e-9 ? unit3(right) : Vec3{1.0, 0.0, 0.0};
  const Vec3 cam_up{right[1] * cam.forward[2] - right[2] * cam.forward[1], right[2] * cam.forward[0] - right[0] * cam.forward[2],
                    right[0] * cam.forward[1] - right[1] * cam.forward[0]};
  // Each entry carries whether its parent lies wholly inside the view, so its children skip the test.
  std::vector<std::pair<TileKey, bool>> stack;
  for (int f = 0; f < 6; ++f) stack.push_back({{f, 0, 0, 0}, false});
  while (!stack.empty()) {
    const auto [k, inside_parent] = stack.back();
    stack.pop_back();
    bool inside = inside_parent || !view_cone;
    Vec3 c;
    double cap;
    tile_cap(k, c, cap);
    const double theta = std::acos(std::clamp(dot3(up, c), -1.0, 1.0));
    // Highest ground in the tile: a tall tile is seen from farther and over more horizon.
    const double top = std::max(0.0, p.bounds ? double(p.bounds->bound(k)) : p.max_terrain_m);
    const double Rt = R + top;
    if (theta - cap > camera_horizon + std::acos(R / Rt)) continue;  // Behind the horizon.
    const double near = std::max(0.0, theta - cap);
    // Nearest point of the tile's shell of possible ground, from the deepest trench to its
    // highest ground: a camera below the tile's top is inside that shell, not above it.
    const double shell_r = std::clamp(r, R - p.deepest_m, Rt);
    const double distance = std::sqrt(std::max(0.0, shell_r * shell_r + r * r - 2.0 * shell_r * r * std::cos(near)));
    if (!inside) {
      // The tile's centre seen from the camera, widened by its apparent size.
      const Vec3 to = sub3(scale3(c, R), cam.position_m);
      const double to_len = norm3(to);
      const double chord = 2.0 * Rt * std::sin(0.5 * cap) + top;
      const double apparent = to_len > chord ? std::asin(std::min(1.0, chord / to_len)) : pi;
      if (angle_between(cam.forward, to) - apparent > half_diag) continue;
      // Then each side of the rectangular frustum (only for tiles in front of the camera).
      const double z = dot3(cam.forward, to);
      if (z > 0.0 && apparent < 0.5 * pi) {
        if (std::abs(std::atan2(dot3(right, to), z)) - apparent > half_h) continue;
        if (std::abs(std::atan2(dot3(cam_up, to), z)) - apparent > half_v) continue;
      }
      inside = angle_between(cam.forward, to) + apparent < half_v;  // Wholly inside the view's inscribed cone.
    }
    if (k.level < max_level && level_for(R, distance, p.lod) > static_cast<double>(k.level)) {
      ancestors.push_back({k, distance});
      for (int q = 0; q < 4; ++q) stack.push_back({{k.face, k.level + 1, 2 * k.x + (q & 1), 2 * k.y + (q >> 1)}, inside});
    } else {
      leaves.push_back({k, distance});
    }
  }
}

double percentile(std::vector<double> v, double q) {
  if (v.empty()) return 0.0;
  std::sort(v.begin(), v.end());
  return v[static_cast<std::size_t>(std::min<double>(v.size() - 1, std::floor(q * (v.size() - 1) + 0.5)))];
}
}  // namespace

float HeightBounds::bound(const TileKey& key) const {
  if (levels == 0) return 0.0f;
  TileKey k = key;
  while (k.level >= levels) k = parent_of(k);
  const std::int64_t n = std::int64_t{1} << k.level;
  return max_m[static_cast<std::size_t>(k.level)][static_cast<std::size_t>((k.face * n + k.y) * n + k.x)];
}

HeightBounds HeightBounds::from_master(const Master& m, int bounds_level, float margin) {
  HeightBounds b;
  b.levels = bounds_level + 1;
  b.res = m.res;
  b.max_m.resize(static_cast<std::size_t>(b.levels));
  const std::size_t side = m.res + 1;
  // Finest level from the master's vertices (each tile also takes its border vertices).
  const std::int64_t n = std::int64_t{1} << bounds_level;
  auto& fine = b.max_m.back();
  fine.assign(static_cast<std::size_t>(6 * n * n), -1e9f);
  for (int face = 0; face < 6; ++face)
    for (std::size_t j = 0; j < side; ++j)
      for (std::size_t i = 0; i < side; ++i) {
        const std::size_t v = static_cast<std::size_t>(face) * side * side + j * side + i;
        float h = m.bedrock_m[v] + m.cover_m[v] + m.ice_m[v];
        if (m.wet[v] > 0.0f) h = std::max(h, m.liquid_level_m[v]);
        h += margin;
        const std::int64_t tx = std::min<std::int64_t>(n - 1, static_cast<std::int64_t>(i) * n / m.res);
        const std::int64_t ty = std::min<std::int64_t>(n - 1, static_cast<std::int64_t>(j) * n / m.res);
        for (std::int64_t dy = -1; dy <= 0; ++dy)  // A vertex on a tile border belongs to both tiles.
          for (std::int64_t dx = -1; dx <= 0; ++dx) {
            const std::int64_t x = static_cast<std::int64_t>(i) * n % m.res == 0 && dx ? tx - 1 : tx;
            const std::int64_t y = static_cast<std::int64_t>(j) * n % m.res == 0 && dy ? ty - 1 : ty;
            if (x < 0 || y < 0) continue;
            auto& slot = fine[static_cast<std::size_t>((face * n + y) * n + x)];
            slot = std::max(slot, h);
          }
      }
  for (int level = bounds_level - 1; level >= 0; --level) {
    const std::int64_t c = std::int64_t{1} << level;
    auto& out = b.max_m[static_cast<std::size_t>(level)];
    const auto& child = b.max_m[static_cast<std::size_t>(level + 1)];
    out.assign(static_cast<std::size_t>(6 * c * c), -1e9f);
    for (int face = 0; face < 6; ++face)
      for (std::int64_t y = 0; y < 2 * c; ++y)
        for (std::int64_t x = 0; x < 2 * c; ++x) {
          auto& slot = out[static_cast<std::size_t>((face * c + y / 2) * c + x / 2)];
          slot = std::max(slot, child[static_cast<std::size_t>((face * 2 * c + y) * 2 * c + x)]);
        }
  }
  return b;
}

Selection select_tiles(const StreamCamera& camera, const StreamParams& params) {
  std::vector<Node> leaves, ancestors;
  select_into(camera, params, leaves, ancestors);
  Selection s;
  for (const auto& n : leaves) s.leaves.push_back(n.key);
  for (const auto& n : ancestors) s.ancestors.push_back(n.key);
  return s;
}

StreamSummary simulate_stream(const std::vector<StreamCamera>& path, const StreamParams& p, const std::vector<JumpHint>& hints) {
  StreamSummary out;
  std::unordered_map<std::uint64_t, int> resident;  // key -> frame last needed
  std::unordered_set<std::uint64_t> evicted_ever;
  auto pinned = [&](std::uint64_t key) { return static_cast<int>((key >> 56) & 31u) < p.pinned_levels; };
  for (int level = 0; level < p.pinned_levels; ++level)
    for (int f = 0; f < 6; ++f)
      for (std::int64_t x = 0; x < (std::int64_t{1} << level); ++x)
        for (std::int64_t y = 0; y < (std::int64_t{1} << level); ++y) resident[pack({f, level, x, y})] = -1;

  if (p.warm_start && !path.empty()) {
    // Arrival: the first view loads in full (hidden by travel), like a system prefetch would.
    // That includes the all-around ring, so the first turn already has coarse terrain behind.
    std::vector<Node> l, a;
    if (p.omni_prefetch) {
      StreamParams coarse = p;
      coarse.lod.vertex_px = p.lod.vertex_px * std::ldexp(1.0, p.omni_coarsen);
      select_into(path.front(), coarse, l, a, false);
    }
    select_into(path.front(), p, l, a);
    for (const auto& n : a) resident[pack(n.key)] = -1;
    for (const auto& n : l) resident[pack(n.key)] = -1;
  }
  std::vector<Node> ahead_set, round_set, dest_set;
  const JumpHint* jump_loaded = nullptr;
  for (std::size_t frame = 0; frame < path.size(); ++frame) {
    const auto start = std::chrono::steady_clock::now();
    const int now = static_cast<int>(frame);
    FrameStats st;
    std::vector<Node> leaves, ancestors;
    select_into(path[frame], p, leaves, ancestors);
    st.select_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    st.leaves = leaves.size();
    std::vector<Node> needed = ancestors;
    needed.insert(needed.end(), leaves.begin(), leaves.end());
    st.needed = needed.size();

    auto order = [&](std::vector<Node>& v) {
      if (p.coarse_first)
        std::sort(v.begin(), v.end(), [](const Node& a, const Node& b) {
          return a.key.level != b.key.level ? a.key.level < b.key.level : a.distance_m < b.distance_m;
        });
      else
        std::sort(v.begin(), v.end(), [](const Node& a, const Node& b) { return a.distance_m < b.distance_m; });
    };
    unsigned budget = p.tiles_per_frame;
    // keep is the tile's eviction stamp: now for needed tiles, lower for prefetch (evicted first).
    auto generate = [&](std::vector<Node>& want, int keep, bool sorted = false) {
      if (!sorted) order(want);
      const bool prefetch = keep < now;
      for (const auto& n : want) {
        const auto key = pack(n.key);
        // Wanted tiles already resident are kept fresh, so prefetch does not churn.
        if (auto it = resident.find(key); it != resident.end()) { it->second = std::max(it->second, keep); continue; }
        if (!budget) continue;
        resident[key] = keep;
        --budget;
        ++st.generated;
        if (prefetch) ++st.prefetched;
        if (evicted_ever.count(key)) ++out.regenerated;
      }
    };
    std::vector<Node> missing;
    for (const auto& n : needed) {
      auto it = resident.find(pack(n.key));
      if (it != resident.end()) it->second = std::max(it->second, now);
      else missing.push_back(n);
    }
    generate(missing, now);
    // An announced jump: its destination view and ring outrank ordinary prefetch until arrival.
    const JumpHint* jump = nullptr;
    for (const auto& h : hints)
      if (frame >= h.announce_frame && frame < h.arrive_frame) { jump = &h; break; }
    if (jump) {
      if (jump != jump_loaded) {
        dest_set.clear();
        std::vector<Node> l;
        if (p.omni_prefetch) {
          StreamParams coarse = p;
          coarse.lod.vertex_px = p.lod.vertex_px * std::ldexp(1.0, p.omni_coarsen);
          select_into(jump->destination, coarse, l, dest_set, false);
          dest_set.insert(dest_set.end(), l.begin(), l.end());
          l.clear();
        }
        select_into(jump->destination, p, l, dest_set);
        dest_set.insert(dest_set.end(), l.begin(), l.end());
        order(dest_set);
        jump_loaded = jump;
      }
      generate(dest_set, now - 1, true);
    }
    const int prefetch_keep = jump ? now - 2 : now - 1;
    // Prefetch sets are re-selected every few frames (they look ahead, so a few frames of
    // staleness cost nothing) and kept sorted; every frame still refreshes and fills them.
    if (frame % static_cast<std::size_t>(std::max(1, p.prefetch_interval)) == 0) {
      ahead_set.clear();
      round_set.clear();
      if (p.prefetch) {
        std::vector<Node> l;
        // Predicted from motion so far (no oracle): position and view direction extrapolated
        // lookahead_frames on at their current rates. A jump is not foreseen.
        const StreamCamera& c = path[frame];
        const StreamCamera& prev = path[frame ? frame - 1 : 0];
        const double n = p.lookahead_frames;
        StreamCamera ahead{add3(c.position_m, scale3(sub3(c.position_m, prev.position_m), n)), c.forward};
        // Turning: rotate on by the same per-frame angle, capped at a half turn.
        const Vec3 turn = sub3(c.forward, prev.forward);
        if (norm3(turn) > 1e-9) {
          const double step = angle_between(prev.forward, c.forward);
          const double total = std::min(pi, step * n);
          const Vec3 side = unit3(sub3(turn, scale3(c.forward, dot3(turn, c.forward))));
          ahead.forward = unit3(add3(scale3(c.forward, std::cos(total)), scale3(side, std::sin(total))));
        }
        // Never predict below the ground.
        if (norm3(ahead.position_m) < p.radius_m + 1.0) ahead.position_m = scale3(unit3(ahead.position_m), p.radius_m + 1.0);
        select_into(ahead, p, l, ahead_set);
        ahead_set.insert(ahead_set.end(), l.begin(), l.end());
        order(ahead_set);
      }
      if (p.omni_prefetch) {
        // All around the camera, omni_coarsen levels coarser than needed: a fast turn then lands
        // on terrain at most that many levels short while the target level morphs in.
        StreamParams coarse = p;
        coarse.lod.vertex_px = p.lod.vertex_px * std::ldexp(1.0, p.omni_coarsen);
        std::vector<Node> l;
        select_into(path[frame], coarse, l, round_set, false);
        round_set.insert(round_set.end(), l.begin(), l.end());
        order(round_set);
      }
    }
    generate(ahead_set, prefetch_keep, true);
    generate(round_set, prefetch_keep, true);
    // Evict the least recently needed tiles over capacity; never pinned tiles or this frame's.
    if (resident.size() > p.capacity_tiles) {
      std::vector<std::pair<int, std::uint64_t>> candidates;
      for (const auto& [key, last] : resident)
        if (!pinned(key) && last < now) candidates.push_back({last, key});
      const std::size_t excess = std::min(candidates.size(), resident.size() - p.capacity_tiles);
      std::nth_element(candidates.begin(), candidates.begin() + static_cast<std::ptrdiff_t>(excess), candidates.end());
      for (std::size_t i = 0; i < excess; ++i) {
        resident.erase(candidates[i].second);
        evicted_ever.insert(candidates[i].second);
      }
      st.evicted = excess;
    }
    // What is shown: each leaf at its deepest resident ancestor (or itself).
    double shortfall_sum = 0.0;
    std::size_t full = 0;
    for (const auto& n : leaves) {
      TileKey k = n.key;
      while (k.level >= 0 && !resident.count(pack(k))) {
        if (k.level == 0) { k.level = -1; break; }
        k = parent_of(k);
      }
      if (k.level < 0) { ++st.holes; continue; }
      const int s = n.key.level - k.level;
      st.max_shortfall = std::max(st.max_shortfall, s);
      shortfall_sum += s;
      if (s == 0) ++full;
    }
    st.mean_shortfall = leaves.empty() ? 0.0 : shortfall_sum / static_cast<double>(leaves.size());
    st.at_target = leaves.empty() ? 1.0 : static_cast<double>(full) / static_cast<double>(leaves.size());
    st.resident = resident.size();
    st.frame_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    out.frames.push_back(st);
  }

  std::vector<double> shortfall, select, frame_ms;
  double full = 0.0;
  for (const auto& f : out.frames) {
    out.generated_total += f.generated;
    out.peak_resident = std::max(out.peak_resident, f.resident);
    out.peak_generated = std::max(out.peak_generated, f.generated);
    out.holes += f.holes;
    out.worst_leaf_shortfall = std::max(out.worst_leaf_shortfall, f.max_shortfall);
    shortfall.push_back(f.mean_shortfall);
    select.push_back(f.select_ms);
    frame_ms.push_back(f.frame_ms);
    full += f.at_target;
  }
  out.shortfall_p50 = percentile(shortfall, 0.5);
  out.shortfall_p95 = percentile(shortfall, 0.95);
  out.shortfall_p99 = percentile(shortfall, 0.99);
  out.shortfall_max = percentile(shortfall, 1.0);
  out.at_target_mean = out.frames.empty() ? 0.0 : full / static_cast<double>(out.frames.size());
  double sum = 0.0;
  for (double v : select) sum += v;
  out.select_ms_mean = select.empty() ? 0.0 : sum / static_cast<double>(select.size());
  out.select_ms_p99 = percentile(select, 0.99);
  out.frame_ms_p99 = percentile(frame_ms, 0.99);
  return out;
}

std::string StreamSummary::json() const {
  std::ostringstream s;
  s << "{\"frames\":" << frames.size() << ",\"generated_total\":" << generated_total << ",\"regenerated\":" << regenerated
    << ",\"peak_generated_per_frame\":" << peak_generated << ",\"peak_resident\":" << peak_resident << ",\"holes\":" << holes
    << ",\"mean_shortfall_p50\":" << shortfall_p50 << ",\"mean_shortfall_p95\":" << shortfall_p95 << ",\"mean_shortfall_p99\":" << shortfall_p99
    << ",\"mean_shortfall_max\":" << shortfall_max << ",\"worst_leaf_shortfall\":" << worst_leaf_shortfall
    << ",\"at_target_mean\":" << at_target_mean << ",\"select_ms_mean\":" << select_ms_mean << ",\"select_ms_p99\":" << select_ms_p99
    << ",\"frame_ms_p99\":" << frame_ms_p99 << '}';
  return s.str();
}

const char* path_name(PathKind kind) {
  switch (kind) {
    case PathKind::descent: return "descent";
    case PathKind::low_flight: return "low_flight";
    case PathKind::rapid_turns: return "rapid_turns";
    case PathKind::teleport: return "teleport";
    default: return "ground_walk";
  }
}

std::vector<StreamCamera> make_path(PathKind kind, double R, double lat_deg, double lon_deg) {
  constexpr double fps = 60.0, deg = pi / 180.0;
  std::vector<StreamCamera> path;
  // Camera at (lat, lon, altitude) looking along heading (from north, towards east) and pitch.
  auto camera = [&](double lat, double lon, double h, double heading, double pitch) {
    const Vec3 up{std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)};
    const Vec3 east{-std::sin(lon), std::cos(lon), 0.0};
    const Vec3 north{-std::sin(lat) * std::cos(lon), -std::sin(lat) * std::sin(lon), std::cos(lat)};
    const Vec3 dir = add3(scale3(north, std::cos(heading)), scale3(east, std::sin(heading)));
    return StreamCamera{scale3(up, R + h), unit3(add3(scale3(dir, std::cos(pitch)), scale3(up, std::sin(pitch))))};
  };
  double lat = lat_deg * deg, lon = lon_deg * deg;
  auto move = [&](double distance_m, double heading) {
    lat += distance_m * std::cos(heading) / R;
    lon += distance_m * std::sin(heading) / (R * std::cos(lat));
  };
  switch (kind) {
    case PathKind::descent:  // 3,000 km to 2 m in 20 s, logarithmic, looking 40 degrees below the horizon.
      for (int f = 0; f < 1200; ++f) {
        const double h = 3.0e6 * std::pow(2.0 / 3.0e6, f / 1199.0);
        path.push_back(camera(lat, lon, h, 0.3, -40.0 * deg));
      }
      break;
    case PathKind::low_flight:  // 300 m up at 1 km/s for 20 s, weaving 30 degrees either side.
      for (int f = 0; f < 1200; ++f) {
        const double heading = 1.2 + 0.5 * std::sin(f / fps * 0.8);
        move(1000.0 / fps, heading);
        path.push_back(camera(lat, lon, 300.0, heading, -10.0 * deg));
      }
      break;
    case PathKind::rapid_turns:  // 50 m up, drifting at 20 m/s, turning 360 degrees a second, reversing every 2 s.
      for (int f = 0; f < 1200; ++f) {
        const double t = f / fps;
        const double heading = 2.0 * pi * (std::fmod(t, 4.0) < 2.0 ? std::fmod(t, 2.0) : 2.0 - std::fmod(t, 2.0));
        move(20.0 / fps, 0.0);
        path.push_back(camera(lat, lon, 50.0, heading, -5.0 * deg));
      }
      break;
    case PathKind::teleport:  // 5 s at 1 km looking at the horizon, then a jump to the far side for 5 s.
      for (int f = 0; f < 600; ++f) {
        if (f == 300) { lat = -lat; lon += 150.0 * deg; }
        path.push_back(camera(lat, lon, 1000.0, 1.0, -3.0 * deg));
      }
      break;
    case PathKind::ground_walk:  // Eye height 1.8 m, walking 5 m/s for 20 s.
      for (int f = 0; f < 1200; ++f) {
        move(5.0 / fps, 0.7);
        path.push_back(camera(lat, lon, 1.8, 0.7, -2.0 * deg));
      }
      break;
  }
  return path;
}

}  // namespace planet::world
