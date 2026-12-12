// Tile streaming checks. The adversarial ones first plant a defect (no prefetch, nearest-first
// order, no all-around ring, a lying height bound) and show the measure catches it, before
// trusting that measure to pass the real scheduler.
#include "planet/tile_stream.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <numbers>
#include <set>
#include <source_location>
#include <string_view>
#include <tuple>

namespace {
using namespace planet::world;
int failures = 0;

void check(bool condition, std::string_view description,
           const std::source_location location = std::source_location::current()) {
  if (!condition) {
    std::cerr << location.file_name() << ':' << location.line() << ": " << description << '\n';
    ++failures;
  }
}

using K = std::tuple<int, int, std::int64_t, std::int64_t>;
K tup(const TileKey& k) { return {k.face, k.level, k.x, k.y}; }
TileKey up(const TileKey& k) { return {k.face, k.level - 1, k.x / 2, k.y / 2}; }

// A planet whose ground is everywhere 200 m up with bounds of 500 m, and real viewport settings.
HeightBounds uniform_bounds(float top) {
  HeightBounds b;
  b.levels = 7;
  b.max_m.resize(7);
  for (int l = 0; l < 7; ++l) b.max_m[static_cast<std::size_t>(l)].assign(static_cast<std::size_t>(6) << (2 * l), top);
  return b;
}
const HeightBounds fixture_bounds = uniform_bounds(500.0f);

StreamParams small() {
  StreamParams p;
  p.bounds = &fixture_bounds;
  return p;
}

// Paths fly over the fixture's 200 m ground; trimmed to keep the run to seconds.
std::vector<StreamCamera> head(std::vector<StreamCamera> path, std::size_t frames) {
  path.resize(std::min(path.size(), frames));
  for (auto& c : path) {
    const double r = std::sqrt(c.position_m[0] * c.position_m[0] + c.position_m[1] * c.position_m[1] + c.position_m[2] * c.position_m[2]);
    for (auto& x : c.position_m) x *= (r + 200.0) / r;
  }
  return path;
}

// Frames after `from` until the view is back to 99% of height tiles at their target level.
int recovery_frames(const StreamSummary& s, std::size_t from) {
  for (std::size_t f = from; f < s.frames.size(); ++f)
    if (s.frames[f].at_target >= 0.99) return static_cast<int>(f - from);
  return 1 << 20;
}

void selection_is_a_quadtree() {
  const auto p = small();
  for (auto kind : {PathKind::descent, PathKind::ground_walk}) {
    const auto path = head(make_path(kind, p.radius_m), 1200);
    const auto sel = select_tiles(path[path.size() / 2], p);
    std::set<K> leaves, anc;
    for (const auto& k : sel.leaves) leaves.insert(tup(k));
    for (const auto& k : sel.ancestors) anc.insert(tup(k));
    bool closed = true, disjoint = true;
    for (const auto& k : sel.leaves) {
      for (TileKey a = k; a.level > 0;) {
        a = up(a);
        closed = closed && anc.count(tup(a));
        disjoint = disjoint && !leaves.count(tup(a));
      }
    }
    check(!sel.leaves.empty(), "the camera sees some terrain");
    check(closed, "every leaf's ancestors are selected (the fallback chain exists)");
    check(disjoint, "no leaf is an ancestor of another leaf (no double-drawn terrain)");
  }
  // From the ground the nearest tiles are fine and the distant ones coarse.
  const auto walk = head(make_path(PathKind::ground_walk, p.radius_m), 1);
  const auto sel = select_tiles(walk.front(), p);
  int finest = 0, coarsest = 99;
  for (const auto& k : sel.leaves) { finest = std::max(finest, k.level); coarsest = std::min(coarsest, k.level); }
  check(finest >= 18, "tiles under a walking camera reach centimetre levels");
  check(finest - coarsest >= 8, "distance spreads the levels (the far field is not drawn at walking detail)");
}

void height_bounds_drive_the_horizon() {
  // A flat planet with one 8 km mountain tile about 250 km ahead of a camera on the ground.
  StreamParams p;
  HeightBounds flat;
  flat.levels = 7;
  flat.max_m.resize(7);
  for (int l = 0; l < 7; ++l) flat.max_m[static_cast<std::size_t>(l)].assign(static_cast<std::size_t>(6) << (2 * l), 50.0f);
  // Camera on face 0 (the +x face) at its centre, looking along +y over the horizon.
  const StreamCamera cam{{p.radius_m + 2.0, 0.0, 0.0}, {0.0, 1.0, 0.0}};
  // The level-6 tile 250 km along +y: face 0, t axis is z, s axis is y in face_direction(0, s, t).
  const double angle = 250e3 / p.radius_m;
  const double s = std::tan(angle) / std::tan(std::numbers::pi / 4.0);
  const std::int64_t n = 64;
  const TileKey peak{0, 6, static_cast<std::int64_t>((s + 1.0) * 0.5 * n), n / 2};
  HeightBounds mountain = flat;
  for (TileKey k = peak; k.level >= 0; k = up(k)) {
    const std::int64_t m = std::int64_t{1} << k.level;
    mountain.max_m[static_cast<std::size_t>(k.level)][static_cast<std::size_t>((k.face * m + k.y) * m + k.x)] = 8000.0f;
    if (k.level == 0) break;
  }
  auto selected_under = [&](const HeightBounds& b) {
    auto q = p;
    q.bounds = &b;
    const auto sel = select_tiles(cam, q);
    for (const auto& k : sel.leaves) {
      TileKey a = k;
      while (a.level > 6) a = up(a);
      if (a.level == 6 && tup(a) == tup(peak)) return true;
    }
    return false;
  };
  // Planted: a bound that lies (flat) hides the mountain behind the horizon.
  check(!selected_under(flat), "planted: with a flat bound the tile 250 km away is behind the horizon");
  check(selected_under(mountain), "the 8 km peak 250 km away rises over the horizon and is streamed");
  // Tighter bounds stream less: the flat bound selects fewer tiles than a blanket 9 km margin.
  auto q = p;
  q.bounds = &flat;
  const auto tight = select_tiles(cam, q).leaves.size();
  const auto loose = select_tiles(cam, p).leaves.size();
  check(tight < loose, "per-tile bounds select fewer tiles than the blanket 9 km margin");
}

void streams_without_holes_within_budget() {
  const auto p = small();
  for (auto kind : {PathKind::descent, PathKind::low_flight, PathKind::rapid_turns, PathKind::teleport, PathKind::ground_walk}) {
    const auto s = simulate_stream(head(make_path(kind, p.radius_m), 360), p);
    bool budget = true;
    for (const auto& f : s.frames) budget = budget && f.generated <= p.tiles_per_frame;
    check(s.holes == 0, "no leaf is ever without a resident ancestor (pinned coarse levels)");
    check(budget, "never more tiles generated in a frame than the budget");
    check(s.peak_resident <= p.capacity_tiles, "residency stays within capacity");
    check(s.worst_leaf_shortfall <= (kind == PathKind::teleport ? 8 : 1),
          "fallback is at most one level short (geomorphing hides one level), except a cold teleport");
  }
}

void planted_defects_are_caught() {
  const auto p = small();
  const auto turns = head(make_path(PathKind::rapid_turns, p.radius_m), 360);
  const auto good = simulate_stream(turns, p);
  std::cout << "rapid turns: height tiles at target " << good.at_target_mean << ", worst " << good.worst_leaf_shortfall << '\n';
  // 1. Without the all-around ring, a fast turn lands on terrain several levels short.
  {
    auto q = p;
    q.omni_prefetch = false;
    const auto bad = simulate_stream(turns, q);
    check(bad.worst_leaf_shortfall > good.worst_leaf_shortfall, "planted: no all-around ring shows deeper shortfall on fast turns");
    check(bad.at_target_mean < good.at_target_mean, "planted: no all-around ring leaves more height tiles below target on fast turns");
  }
  // 2. Without look-ahead (turn prediction), fast turns lose detail.
  {
    auto q = p;
    q.prefetch = false;
    const auto bad = simulate_stream(turns, q);
    check(bad.at_target_mean + 0.03 < good.at_target_mean, "planted: no look-ahead leaves more height tiles below target on fast turns");
  }
  // 3. A starved capacity thrashes.
  {
    auto q = p;
    q.capacity_tiles = 12000;
    const auto bad = simulate_stream(turns, q);
    check(bad.regenerated > good.regenerated, "planted: starved capacity regenerates evicted tiles");
    check(bad.at_target_mean + 0.1 < good.at_target_mean, "planted: starved capacity leaves more height tiles below target");
  }
  // 4. An unforeseen teleport: coarse-first recovers within half a second, and nearest-first
  // leaves the far field coarser in the meantime.
  {
    const auto path = head(make_path(PathKind::teleport, p.radius_m), 600);
    const auto tp = simulate_stream(path, p);
    auto q = p;
    q.coarse_first = false;
    const auto bad = simulate_stream(path, q);
    const int rec = recovery_frames(tp, 300);
    check(rec <= 30, "a teleport recovers to 99% of height tiles at target within half a second");
    check(bad.shortfall_p99 > tp.shortfall_p99, "planted: nearest-first leaves deeper gaps after a teleport");
    std::cout << "teleport: recovery " << rec << " frames, worst " << tp.worst_leaf_shortfall << ", p99 mean shortfall "
              << tp.shortfall_p99 << " (nearest-first " << bad.shortfall_p99 << ")\n";
  }
}
void announced_jumps_land_ready() {
  // A jump announced two seconds ahead lands on height tiles already at their target level,
  // without starving the view before the jump. A hint naming the wrong place does not help
  // (planted), which shows the arrival measure is real.
  const auto p = small();
  const auto path = head(make_path(PathKind::teleport, p.radius_m), 600);
  const auto ready = simulate_stream(path, p, {JumpHint{180, 300, path[300]}});
  const auto cold = simulate_stream(path, p);
  StreamCamera elsewhere = path[300];
  for (auto& x : elsewhere.position_m) x = -x;  // The antipode of the real destination.
  const auto wrong = simulate_stream(path, p, {JumpHint{180, 300, elsewhere}});
  int before = 0;
  for (std::size_t f = 180; f < 300; ++f) before = std::max(before, ready.frames[f].max_shortfall);
  check(ready.frames[300].max_shortfall <= 1, "an announced jump lands at most one level short (blended)");
  check(ready.frames[300].at_target >= 0.95, "an announced jump lands with 95% of height tiles at target");
  check(before <= 1, "preloading the destination does not starve the view before the jump");
  check(cold.frames[300].max_shortfall >= 4, "planted: an unannounced jump lands several levels short");
  check(wrong.frames[300].max_shortfall >= 4, "planted: a hint for the wrong place does not help");
  check(ready.peak_resident <= p.capacity_tiles, "preloading stays within capacity");
  std::cout << "announced jump: lands " << ready.frames[300].max_shortfall << " levels short, " << ready.frames[300].at_target
            << " at target (unannounced " << cold.frames[300].max_shortfall << ", wrong hint " << wrong.frames[300].max_shortfall << ")\n";
}
}  // namespace

int main() {
  selection_is_a_quadtree();
  height_bounds_drive_the_horizon();
  streams_without_holes_within_budget();
  planted_defects_are_caught();
  announced_jumps_land_ready();
  if (failures) {
    std::cerr << failures << " tile streaming check(s) failed\n";
    return 1;
  }
  std::cout << "tile streaming checks passed\n";
  return 0;
}
