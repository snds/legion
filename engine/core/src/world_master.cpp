#include "planet/world_master.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <functional>
#include <numbers>
#include <queue>
#include <stdexcept>
#include <thread>

#include <zlib.h>

namespace planet::world {
namespace {
constexpr double pi = std::numbers::pi;
constexpr double quarter = pi / 4.0;
constexpr char magic_v1[8] = {'L', 'W', 'M', 'S', 'T', 'R', '0', '1'};
constexpr char magic_v2[8] = {'L', 'W', 'M', 'S', 'T', 'R', '0', '2'};
constexpr char magic_v3[8] = {'L', 'W', 'M', 'S', 'T', 'R', '0', '3'};

// Storage step of each float layer, in the order they are written. The bake snaps every
// value to its step, so the compressed file holds exactly what the bake produced.
struct LayerSpec { std::vector<float> Master::*field; double step; };
const std::array<LayerSpec, 9> layer_specs_v2{{
    {&Master::bedrock_m, 1.0}, {&Master::edit_m, 0.1}, {&Master::cover_m, 0.5}, {&Master::ice_m, 0.1},
    {&Master::liquid_level_m, 0.1}, {&Master::wet, 1.0 / 255.0}, {&Master::crust_age_myr, 1.0},
    {&Master::continental, 1.0 / 255.0}, {&Master::orogeny_m, 10.0}}};
// v3 adds the detail shape's smooth inputs. The land fraction gets a fine step because the
// coastline is its 0.5 contour.
const std::array<LayerSpec, 12> layer_specs{{
    {&Master::bedrock_m, 1.0}, {&Master::edit_m, 0.1}, {&Master::cover_m, 0.5}, {&Master::ice_m, 0.1},
    {&Master::liquid_level_m, 0.1}, {&Master::wet, 1.0 / 255.0}, {&Master::crust_age_myr, 1.0},
    {&Master::continental, 1.0 / 255.0}, {&Master::orogeny_m, 10.0}, {&Master::land_frac, 1.0 / 16384.0},
    {&Master::land_relief_m, 0.5}, {&Master::sea_relief_m, 0.5}}};

std::int64_t quantize(float v, double step) { return static_cast<std::int64_t>(std::llround(static_cast<double>(v) / step)); }

// Lossless codec for one quantised layer: per face, predict each vertex from its left, upper
// and upper-left neighbours (the gradient predictor), zigzag the residual, split it into byte
// planes, then deflate. Smooth fields leave tiny residuals, which compress very well.
std::vector<unsigned char> encode_layer(const std::vector<std::int64_t>& q, unsigned res) {
  const std::size_t side = res + 1, fv = side * side, n = q.size();
  std::vector<std::uint32_t> z(n);
  for (std::size_t f = 0; f * fv < n; ++f)
    for (std::size_t j = 0; j < side; ++j)
      for (std::size_t i = 0; i < side; ++i) {
        const std::size_t k = f * fv + j * side + i;
        std::int64_t pred = 0;
        if (i > 0 && j > 0) pred = q[k - 1] + q[k - side] - q[k - side - 1];
        else if (i > 0) pred = q[k - 1];
        else if (j > 0) pred = q[k - side];
        const std::int64_t r = q[k] - pred;
        if (r > INT32_MAX || r < INT32_MIN) throw std::runtime_error("world master layer out of range");
        z[k] = static_cast<std::uint32_t>((r << 1) ^ (r >> 63));
      }
  std::vector<unsigned char> planes(4 * n);
  for (std::size_t k = 0; k < n; ++k)
    for (int b = 0; b < 4; ++b) planes[b * n + k] = static_cast<unsigned char>(z[k] >> (8 * b));
  uLongf len = compressBound(static_cast<uLong>(planes.size()));
  std::vector<unsigned char> out(len);
  if (compress2(out.data(), &len, planes.data(), static_cast<uLong>(planes.size()), 9) != Z_OK)
    throw std::runtime_error("world master compression failed");
  out.resize(len);
  return out;
}

std::vector<std::int64_t> decode_layer(const std::vector<unsigned char>& packed, unsigned res, std::size_t n) {
  std::vector<unsigned char> planes(4 * n);
  uLongf len = static_cast<uLongf>(planes.size());
  if (uncompress(planes.data(), &len, packed.data(), static_cast<uLong>(packed.size())) != Z_OK || len != planes.size())
    throw std::runtime_error("corrupt world master layer");
  const std::size_t side = res + 1, fv = side * side;
  std::vector<std::int64_t> q(n);
  for (std::size_t f = 0; f * fv < n; ++f)
    for (std::size_t j = 0; j < side; ++j)
      for (std::size_t i = 0; i < side; ++i) {
        const std::size_t k = f * fv + j * side + i;
        std::uint32_t zz = 0;
        for (int b = 0; b < 4; ++b) zz |= static_cast<std::uint32_t>(planes[b * n + k]) << (8 * b);
        const std::int64_t r = static_cast<std::int64_t>(zz >> 1) ^ -static_cast<std::int64_t>(zz & 1);
        std::int64_t pred = 0;
        if (i > 0 && j > 0) pred = q[k - 1] + q[k - side] - q[k - side - 1];
        else if (i > 0) pred = q[k - 1];
        else if (j > 0) pred = q[k - side];
        q[k] = pred + r;
      }
  return q;
}

double warp(std::int64_t c) {
  // Exact on shared edges: +/-Q maps to exactly +/-1 on every face.
  if (c == lattice_q) return 1.0;
  if (c == -lattice_q) return -1.0;
  return std::tan(quarter * static_cast<double>(c) / static_cast<double>(lattice_q));
}

double catmull(double p0, double p1, double p2, double p3, double t) {
  // Centripetal-free uniform Catmull-Rom: interpolates p1..p2 with continuous slope.
  const double t2 = t * t, t3 = t2 * t;
  return 0.5 * ((2.0 * p1) + (-p0 + p2) * t + (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t2 + (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t3);
}

std::array<double, 4> catmull_weights(double t) {
  const double t2 = t * t, t3 = t2 * t;
  return {0.5 * (-t + 2.0 * t2 - t3), 0.5 * (2.0 - 5.0 * t2 + 3.0 * t3), 0.5 * (t + 4.0 * t2 - 3.0 * t3), 0.5 * (-t2 + t3)};
}

struct KeyHasher {
  std::size_t operator()(const Key& k) const noexcept {
    std::uint64_t h = 0x9E3779B97F4A7C15ull;
    for (auto c : k) { h ^= static_cast<std::uint64_t>(c) + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2); }
    return static_cast<std::size_t>(h);
  }
};

void parallel_for(std::size_t n, const std::function<void(std::size_t, std::size_t)>& body) {
  const unsigned threads = std::max(1u, std::min(16u, std::thread::hardware_concurrency()));
  if (n < 4096 || threads == 1) { body(0, n); return; }
  std::vector<std::thread> pool;
  const std::size_t chunk = (n + threads - 1) / threads;
  for (unsigned t = 0; t < threads; ++t) {
    const std::size_t a = t * chunk, b = std::min(n, a + chunk);
    if (a < b) pool.emplace_back(body, a, b);
  }
  for (auto& th : pool) th.join();
}

// Unique vertices of the six faces (shared edges and corners merged) with their face copies.
struct NodeGraph {
  unsigned res = 0;
  std::vector<std::uint32_t> node_of;  // face vertex -> node
  std::vector<std::uint32_t> occ_start, occ;  // node -> face vertices (CSR)
  std::vector<Key> key;
  std::size_t size() const { return key.size(); }

  template <class F> void for_neighbors(std::uint32_t n, F&& f) const {
    const std::size_t fv = std::size_t{res + 1} * (res + 1);
    for (std::uint32_t k = occ_start[n]; k < occ_start[n + 1]; ++k) {
      const std::size_t v = occ[k];
      const std::size_t face = v / fv, rem = v % fv;
      const unsigned j = static_cast<unsigned>(rem / (res + 1)), i = static_cast<unsigned>(rem % (res + 1));
      auto visit = [&](unsigned ii, unsigned jj) { f(node_of[face * fv + std::size_t{jj} * (res + 1) + ii]); };
      if (i > 0) visit(i - 1, j);
      if (i < res) visit(i + 1, j);
      if (j > 0) visit(i, j - 1);
      if (j < res) visit(i, j + 1);
    }
  }
};

NodeGraph build_graph(unsigned res) {
  NodeGraph g;
  g.res = res;
  const std::size_t fv = std::size_t{res + 1} * (res + 1);
  g.node_of.assign(6 * fv, 0);
  std::unordered_map<Key, std::uint32_t, KeyHasher> border;
  const std::int64_t step = 2 * lattice_q / res;
  std::vector<std::uint32_t> count;
  for (int face = 0; face < 6; ++face)
    for (unsigned j = 0; j <= res; ++j)
      for (unsigned i = 0; i <= res; ++i) {
        const Key k = face_key(face, -lattice_q + i * step, -lattice_q + j * step);
        std::uint32_t id;
        if (i == 0 || j == 0 || i == res || j == res) {
          auto [it, fresh] = border.try_emplace(k, static_cast<std::uint32_t>(g.key.size()));
          id = it->second;
          if (fresh) { g.key.push_back(k); count.push_back(0); }
        } else {
          id = static_cast<std::uint32_t>(g.key.size());
          g.key.push_back(k);
          count.push_back(0);
        }
        g.node_of[face * fv + std::size_t{j} * (res + 1) + i] = id;
        ++count[id];
      }
  g.occ_start.assign(g.key.size() + 1, 0);
  for (std::size_t n = 0; n < g.key.size(); ++n) g.occ_start[n + 1] = g.occ_start[n] + count[n];
  g.occ.assign(g.occ_start.back(), 0);
  std::vector<std::uint32_t> fill(g.occ_start.begin(), g.occ_start.end() - 1);
  for (std::size_t v = 0; v < g.node_of.size(); ++v) g.occ[fill[g.node_of[v]]++] = static_cast<std::uint32_t>(v);
  return g;
}

void smooth(const NodeGraph& g, std::vector<double>& values, int iterations) {
  std::vector<double> next(values.size());
  for (int it = 0; it < iterations; ++it) {
    for (std::uint32_t n = 0; n < g.size(); ++n) {
      double sum = 0.0;
      int count = 0;
      g.for_neighbors(n, [&](std::uint32_t m) { sum += values[m]; ++count; });
      next[n] = 0.5 * values[n] + 0.5 * sum / std::max(1, count);
    }
    values.swap(next);
  }
}

template <class T> void put(std::ofstream& out, const T& v) { out.write(reinterpret_cast<const char*>(&v), sizeof v); }
template <class T> void get(std::ifstream& in, T& v) {
  in.read(reinterpret_cast<char*>(&v), sizeof v);
  if (!in) throw std::runtime_error("truncated world master");
}
template <class T> void put_vec(std::ofstream& out, const std::vector<T>& v) {
  put(out, static_cast<std::uint64_t>(v.size()));
  out.write(reinterpret_cast<const char*>(v.data()), static_cast<std::streamsize>(v.size() * sizeof(T)));
}
template <class T> void get_vec(std::ifstream& in, std::vector<T>& v, std::size_t expect) {
  std::uint64_t n = 0;
  get(in, n);
  if (n != expect) throw std::runtime_error("world master layer has the wrong size");
  v.resize(n);
  in.read(reinterpret_cast<char*>(v.data()), static_cast<std::streamsize>(n * sizeof(T)));
  if (!in) throw std::runtime_error("truncated world master");
}
}  // namespace

Key face_key(int face, std::int64_t u, std::int64_t v) {
  const std::int64_t q = lattice_q;
  switch (face) {
    case 0: return {q, u, v};
    case 1: return {-q, -u, v};
    case 2: return {-u, q, v};
    case 3: return {u, -q, v};
    case 4: return {u, v, q};
    case 5: return {u, -v, -q};
    default: throw std::invalid_argument("face must be 0..5");
  }
}

Vec3 key_direction(const Key& k) {
  const double x = warp(k[0]), y = warp(k[1]), z = warp(k[2]);
  const double n = std::sqrt(x * x + y * y + z * z);
  return {x / n, y / n, z / n};
}

FacePoint locate_face(const Vec3& d) {
  const double ax = std::abs(d[0]), ay = std::abs(d[1]), az = std::abs(d[2]);
  int axis = (ax >= ay && ax >= az) ? 0 : (ay >= az ? 1 : 2);
  const double m = std::abs(d[axis]);
  const Vec3 w{d[0] / m, d[1] / m, d[2] / m};
  FacePoint p;
  double ta = 0, tb = 0;
  if (axis == 0) { p.face = d[0] > 0 ? 0 : 1; ta = d[0] > 0 ? w[1] : -w[1]; tb = w[2]; }
  else if (axis == 1) { p.face = d[1] > 0 ? 2 : 3; ta = d[1] > 0 ? -w[0] : w[0]; tb = w[2]; }
  else { p.face = d[2] > 0 ? 4 : 5; ta = w[0]; tb = d[2] > 0 ? w[1] : -w[1]; }
  p.s = std::clamp(std::atan(ta) / quarter, -1.0, 1.0);
  p.t = std::clamp(std::atan(tb) / quarter, -1.0, 1.0);
  return p;
}

Master bake_master(const tectonics::World& world, const tectonics::Grid& grid, const tectonics::SurfaceField& field,
                   const MasterRecipe& recipe) {
  if (recipe.res < 8 || recipe.res > 4096 || (recipe.res & (recipe.res - 1)) != 0)
    throw std::invalid_argument("master res must be a power of two in [8, 4096]");
  Master m;
  m.res = recipe.res;
  m.radius_m = world.recipe.radius_m;
  m.sea_level_m = recipe.sea_level_m;
  m.seed = field.seed;
  m.shape.seed = static_cast<std::uint32_t>(field.seed ^ (field.seed >> 32));
  m.shape.base_freq = 1.0 / (2.0 * field.spacing_rad);
  m.cell_spacing_rad = field.spacing_rad;
  m.base_octaves = level_octaves(field.spacing_rad, (pi / 2.0) / recipe.res);
  const NodeGraph g = build_graph(recipe.res);
  const std::size_t n = g.size();

  // 1. Sample the tectonic surface and crust record at every unique vertex.
  std::vector<double> surface(n), continental(n), age(n), orogeny(n), land_in(n), land_rel(n), sea_rel(n);
  std::vector<double> cell_age(world.cells.size()), cell_orogeny(world.cells.size());
  for (std::size_t c = 0; c < world.cells.size(); ++c) {
    cell_age[c] = world.cells[c].age_myr;
    cell_orogeny[c] = world.cells[c].orogeny_m;
  }
  parallel_for(n, [&](std::size_t a, std::size_t b) {
    for (std::size_t i = a; i < b; ++i) {
      const Vec3 d = key_direction(g.key[i]);
      // Detail-shape inputs, snapped to their storage steps first so that the stored surface
      // is exactly what Detail produces at this vertex from the stored inputs.
      land_in[i] = std::round(tectonics::sample_cells(field.land, grid, d) * 16384.0) / 16384.0;
      land_rel[i] = std::round(tectonics::sample_cells(field.land_m, grid, d) * 2.0) / 2.0;
      sea_rel[i] = std::round(tectonics::sample_cells(field.sea_m, grid, d) * 2.0) / 2.0;
      surface[i] = shape_height({land_in[i], land_rel[i], sea_rel[i], 0.0}, d, m.base_octaves, m.shape);
      continental[i] = std::clamp(land_in[i], 0.0, 1.0);
      age[i] = tectonics::sample_cells(cell_age, grid, d);
      orogeny[i] = tectonics::sample_cells(cell_orogeny, grid, d);
    }
  });
  // The crust record is per cell; a few diffusion passes on the vertex graph remove any
  // trace of cell edges before it drives colour.
  smooth(g, continental, 3);
  smooth(g, age, 3);
  smooth(g, orogeny, 3);

  // 2. Loose cover. Ocean floor gathers pelagic sediment with crust age; gentle, low land
  // gathers alluvium. The stored surface is unchanged: cover is carved out of the top.
  // Slope comes from a smoothed copy of the surface, and the cover is smoothed again, so the
  // layer never carries vertex-to-vertex noise that would show as beads along a coast.
  const double vertex_m = m.radius_m * (pi / 2.0) / recipe.res;
  std::vector<double> cover(n, 0.0), soft = surface;
  smooth(g, soft, 4);
  for (std::uint32_t i = 0; i < n; ++i) {
    double slope = 0.0;
    int count = 0;
    g.for_neighbors(i, [&](std::uint32_t j) { slope += std::abs(soft[j] - soft[i]) / vertex_m; ++count; });
    slope /= std::max(1, count);
    if (surface[i] < m.sea_level_m) {
      cover[i] = (1.0 - continental[i]) * 600.0 * (1.0 - std::exp(-std::max(0.0, age[i]) / 80.0));
    } else {
      const double flat = std::clamp(1.0 - slope / 0.02, 0.0, 1.0), low = std::clamp(1.0 - surface[i] / 1500.0, 0.0, 1.0);
      cover[i] = 40.0 * flat * low;
    }
  }
  smooth(g, cover, 4);

  // 3. Liquids. The largest connected region below sea level is the ocean. A priority flood
  // from it gives every vertex its spill level: the lowest water level that would reach it.
  std::vector<std::int32_t> comp(n, -1);
  std::vector<std::size_t> comp_size;
  for (std::uint32_t s = 0; s < n; ++s) {
    if (comp[s] >= 0 || surface[s] >= m.sea_level_m) continue;
    const auto id = static_cast<std::int32_t>(comp_size.size());
    std::size_t size = 0;
    std::vector<std::uint32_t> stack{s};
    comp[s] = id;
    while (!stack.empty()) {
      const auto v = stack.back();
      stack.pop_back();
      ++size;
      g.for_neighbors(v, [&](std::uint32_t w) {
        if (comp[w] < 0 && surface[w] < m.sea_level_m) { comp[w] = id; stack.push_back(w); }
      });
    }
    comp_size.push_back(size);
  }
  const auto ocean = comp_size.empty() ? -1
                     : static_cast<std::int32_t>(std::max_element(comp_size.begin(), comp_size.end()) - comp_size.begin());
  std::vector<double> spill(n, std::numeric_limits<double>::infinity());
  using Entry = std::pair<double, std::uint32_t>;
  std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
  for (std::uint32_t i = 0; i < n; ++i)
    if (comp[i] == ocean && ocean >= 0) { spill[i] = m.sea_level_m; open.push({spill[i], i}); }
  if (open.empty()) {  // A dry world: flood from its lowest point.
    const auto lowest = static_cast<std::uint32_t>(std::min_element(surface.begin(), surface.end()) - surface.begin());
    spill[lowest] = surface[lowest];
    open.push({spill[lowest], lowest});
  }
  std::vector<char> done(n, 0);
  while (!open.empty()) {
    const auto [level, v] = open.top();
    open.pop();
    if (done[v]) continue;
    done[v] = 1;
    g.for_neighbors(v, [&](std::uint32_t w) {
      const double s = std::max(surface[w], level);
      if (!done[w] && s < spill[w]) { spill[w] = s; open.push({s, w}); }
    });
  }
  // Closed basins hold lakes only as large as their catchment can feed. Each vertex drains
  // downhill to a pit; a basin's catchment is every vertex whose pit lies in it. The lake
  // fills the basin's lowest vertices up to catchment / lake_catchment_ratio of its area, so
  // a small basin in a big catchment fills to its rim and a big flat basin stays mostly dry.
  // W2 replaces the fixed ratio with rainfall and evaporation from the climate stage.
  std::vector<double> level(n, 0.0), wet(n, 0.0);
  std::vector<std::uint8_t> kind(n, 0);
  for (std::uint32_t i = 0; i < n; ++i)
    if (comp[i] == ocean && ocean >= 0) { level[i] = m.sea_level_m; wet[i] = 1.0; kind[i] = 1; }
  std::vector<std::int32_t> basin(n, -1);
  std::vector<std::vector<std::uint32_t>> basins;
  for (std::uint32_t s = 0; s < n; ++s) {
    if (kind[s] || basin[s] >= 0 || spill[s] <= surface[s] + 1e-6) continue;
    const auto id = static_cast<std::int32_t>(basins.size());
    std::vector<std::uint32_t> members, stack{s};
    basin[s] = id;
    while (!stack.empty()) {
      const auto v = stack.back();
      stack.pop_back();
      members.push_back(v);
      g.for_neighbors(v, [&](std::uint32_t w) {
        if (!kind[w] && basin[w] < 0 && spill[w] > surface[w] + 1e-6 && std::abs(spill[w] - spill[s]) < 1e-6) {
          basin[w] = id;
          stack.push_back(w);
        }
      });
    }
    basins.push_back(std::move(members));
  }
  std::vector<std::uint32_t> receiver(n);
  for (std::uint32_t i = 0; i < n; ++i) {
    receiver[i] = i;
    double low = surface[i];
    g.for_neighbors(i, [&](std::uint32_t j) { if (surface[j] < low) { low = surface[j]; receiver[i] = j; } });
  }
  std::vector<std::int32_t> sink(n, -2);  // -2 unknown, -1 drains to the ocean or off a basin.
  std::vector<std::size_t> catchment(basins.size(), 0);
  for (std::uint32_t i = 0; i < n; ++i) {
    std::vector<std::uint32_t> path;
    std::uint32_t v = i;
    while (sink[v] == -2 && receiver[v] != v && basin[v] < 0) { path.push_back(v); v = receiver[v]; }
    const std::int32_t end = sink[v] != -2 ? sink[v] : basin[v];
    sink[v] = end;
    for (auto p : path) sink[p] = end;
    if (end >= 0) ++catchment[static_cast<std::size_t>(end)];
  }
  for (std::size_t b = 0; b < basins.size(); ++b) {
    auto& members = basins[b];
    std::sort(members.begin(), members.end(), [&](auto x, auto y) { return surface[x] < surface[y]; });
    const std::size_t fill = std::min(members.size(), static_cast<std::size_t>(catchment[b] / recipe.lake_catchment_ratio));
    if (fill == 0) continue;
    const double lake = fill == members.size() ? spill[members.front()] : surface[members[fill]];
    if (fill < recipe.min_lake_vertices || lake - surface[members.front()] < recipe.min_lake_depth_m) continue;
    for (auto v : members)
      if (surface[v] < lake) { level[v] = lake; wet[v] = 1.0; kind[v] = 1; }
  }
  // Carry each water body's level a few vertices past its shore, so fine detail decides
  // where the shoreline falls between coarse vertices. Beyond that, no water can appear.
  {
    std::vector<int> hops(n, -1);
    std::vector<std::uint32_t> frontier;
    for (std::uint32_t i = 0; i < n; ++i)
      if (kind[i]) { hops[i] = 0; frontier.push_back(i); }
    for (unsigned h = 1; h <= recipe.level_extrapolation && !frontier.empty(); ++h) {
      std::vector<std::uint32_t> next;
      for (auto v : frontier)
        g.for_neighbors(v, [&](std::uint32_t w) {
          if (hops[w] < 0) {
            hops[w] = static_cast<int>(h);
            level[w] = level[v];
            // Full strength for two vertices past the shore, where fine detail moves the
            // shoreline, then fading to nothing at the extrapolation limit.
            wet[w] = h <= 2 ? 1.0 : 1.0 - static_cast<double>(h - 2) / (recipe.level_extrapolation - 1.0);
            next.push_back(w);
          }
        });
      frontier.swap(next);
    }
    for (std::uint32_t i = 0; i < n; ++i)
      if (hops[i] < 0) level[i] = m.sea_level_m;  // No water can show here (wet is 0); a constant compresses to nothing.
  }

  // 4. Scatter node values back to the per-face layers.
  const std::size_t total = 6 * m.face_vertices();
  auto resize = [&](auto& v) { v.assign(total, {}); };
  resize(m.bedrock_m); resize(m.edit_m); resize(m.cover_m); resize(m.ice_m); resize(m.liquid_level_m); resize(m.wet);
  resize(m.crust_age_myr); resize(m.continental); resize(m.orogeny_m);
  resize(m.land_frac); resize(m.land_relief_m); resize(m.sea_relief_m); resize(m.liquid_kind); resize(m.cover_kind);
  for (std::size_t v = 0; v < total; ++v) {
    const auto i = g.node_of[v];
    m.bedrock_m[v] = static_cast<float>(surface[i] - cover[i]);
    m.cover_m[v] = static_cast<float>(cover[i]);
    m.liquid_level_m[v] = static_cast<float>(level[i]);
    m.wet[v] = static_cast<float>(wet[i]);
    m.crust_age_myr[v] = static_cast<float>(age[i]);
    m.continental[v] = static_cast<float>(continental[i]);
    m.orogeny_m[v] = static_cast<float>(orogeny[i]);
    m.land_frac[v] = static_cast<float>(land_in[i]);
    m.land_relief_m[v] = static_cast<float>(land_rel[i]);
    m.sea_relief_m[v] = static_cast<float>(sea_rel[i]);
    m.liquid_kind[v] = kind[i];
    m.cover_kind[v] = cover[i] > 0.5 ? static_cast<std::uint8_t>(CoverKind::sediment) : static_cast<std::uint8_t>(CoverKind::bare);
  }
  quantize_layers(m);
  return m;
}

LayerSample sample_master(const Master& m, const Vec3& unit, Filter filter) {
  const FacePoint p = locate_face(unit);
  const double x = (p.s + 1.0) * 0.5 * m.res, y = (p.t + 1.0) * 0.5 * m.res;
  const int last = static_cast<int>(m.res);
  const std::size_t base = static_cast<std::size_t>(p.face) * m.face_vertices();
  auto at = [&](const std::vector<float>& layer, int i, int j) {
    i = std::clamp(i, 0, last);
    j = std::clamp(j, 0, last);
    return static_cast<double>(layer[base + static_cast<std::size_t>(j) * (m.res + 1) + static_cast<std::size_t>(i)]);
  };
  LayerSample s;
  if (filter == Filter::nearest) {
    const int i = static_cast<int>(std::lround(x)), j = static_cast<int>(std::lround(y));
    s = {at(m.bedrock_m, i, j), at(m.edit_m, i, j), at(m.cover_m, i, j), at(m.ice_m, i, j), at(m.liquid_level_m, i, j), at(m.wet, i, j),
         at(m.crust_age_myr, i, j), at(m.continental, i, j), at(m.orogeny_m, i, j)};
    if (!m.land_frac.empty()) { s.land_frac = at(m.land_frac, i, j); s.land_relief_m = at(m.land_relief_m, i, j); s.sea_relief_m = at(m.sea_relief_m, i, j); }
    return s;
  }
  const int i0 = std::clamp(static_cast<int>(std::floor(x)), 0, last - 1);
  const int j0 = std::clamp(static_cast<int>(std::floor(y)), 0, last - 1);
  const auto wx = catmull_weights(x - i0), wy = catmull_weights(y - j0);
  auto filt = [&](const std::vector<float>& layer) {
    double sum = 0.0;
    for (int b = 0; b < 4; ++b) {
      double row = 0.0;
      for (int a = 0; a < 4; ++a) row += wx[a] * at(layer, i0 - 1 + a, j0 - 1 + b);
      sum += wy[b] * row;
    }
    return sum;
  };
  s.bedrock_m = filt(m.bedrock_m);
  s.edit_m = filt(m.edit_m);
  s.cover_m = std::max(0.0, filt(m.cover_m));
  s.ice_m = std::max(0.0, filt(m.ice_m));
  s.liquid_level_m = filt(m.liquid_level_m);
  s.wet = std::clamp(filt(m.wet), 0.0, 1.0);
  s.crust_age_myr = filt(m.crust_age_myr);
  s.continental = std::clamp(filt(m.continental), 0.0, 1.0);
  s.orogeny_m = std::max(0.0, filt(m.orogeny_m));
  if (!m.land_frac.empty()) {
    s.land_frac = filt(m.land_frac);
    s.land_relief_m = filt(m.land_relief_m);
    s.sea_relief_m = filt(m.sea_relief_m);
  }
  (void)catmull;
  return s;
}

void quantize_layers(Master& m) {
  for (const auto& spec : layer_specs)
    for (auto& v : m.*spec.field) v = static_cast<float>(static_cast<double>(quantize(v, spec.step)) * spec.step);
}

void write_master(const Master& m, const std::filesystem::path& path) {
  std::ofstream out(path, std::ios::binary);
  if (!out) throw std::runtime_error("cannot write " + path.string());
  out.write(magic_v3, sizeof magic_v3);
  put(out, static_cast<std::uint32_t>(m.res));
  put(out, m.radius_m);
  put(out, m.sea_level_m);
  put(out, static_cast<std::uint32_t>(m.base_octaves));
  put(out, m.seed);
  put(out, m.shape.seed);
  put(out, m.shape.base_freq);
  put(out, m.cell_spacing_rad);
  const std::size_t total = 6 * m.face_vertices();
  auto put_packed = [&](const std::vector<unsigned char>& bytes) {
    put(out, static_cast<std::uint64_t>(bytes.size()));
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  };
  for (const auto& spec : layer_specs) {
    const auto& layer = m.*spec.field;
    if (layer.size() != total) throw std::runtime_error("world master layer has the wrong size");
    std::vector<std::int64_t> q(total);
    for (std::size_t k = 0; k < total; ++k) q[k] = quantize(layer[k], spec.step);
    put(out, spec.step);
    put_packed(encode_layer(q, m.res));
  }
  for (const auto* kinds : {&m.liquid_kind, &m.cover_kind}) {
    std::vector<std::int64_t> q(kinds->begin(), kinds->end());
    put_packed(encode_layer(q, m.res));
  }
}

Master read_master(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) throw std::runtime_error("cannot read " + path.string());
  char head[8];
  in.read(head, sizeof head);
  const bool v1 = in && std::memcmp(head, magic_v1, sizeof head) == 0, v2 = in && std::memcmp(head, magic_v2, sizeof head) == 0;
  const bool v3 = in && std::memcmp(head, magic_v3, sizeof head) == 0;
  if (!v1 && !v2 && !v3) throw std::runtime_error("not a world master file");
  Master m;
  std::uint32_t res = 0, octaves = 0;
  get(in, res);
  if (res < 8 || res > 4096 || (res & (res - 1)) != 0) throw std::runtime_error("bad world master resolution");
  m.res = res;
  get(in, m.radius_m);
  get(in, m.sea_level_m);
  get(in, octaves);
  m.base_octaves = octaves;
  get(in, m.seed);
  if (v3) {
    get(in, m.shape.seed);
    get(in, m.shape.base_freq);
    get(in, m.cell_spacing_rad);
  }
  const std::size_t total = 6 * m.face_vertices();
  if (v1) {  // Uncompressed float32 layers, from the first W1 build. No detail inputs.
    for (const auto& spec : layer_specs_v2) get_vec(in, m.*spec.field, total);
    get_vec(in, m.liquid_kind, total);
    get_vec(in, m.cover_kind, total);
    return m;
  }
  auto get_packed = [&] {
    std::uint64_t len = 0;
    get(in, len);
    if (len > (std::uint64_t{1} << 32)) throw std::runtime_error("corrupt world master layer");
    std::vector<unsigned char> bytes(len);
    in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(len));
    if (!in) throw std::runtime_error("truncated world master");
    return decode_layer(bytes, m.res, total);
  };
  const auto read_layer = [&](const LayerSpec& spec) {
    double step = 0.0;
    get(in, step);
    if (!(step > 0.0)) throw std::runtime_error("corrupt world master layer step");
    const auto q = get_packed();
    auto& layer = m.*spec.field;
    layer.resize(total);
    for (std::size_t k = 0; k < total; ++k) layer[k] = static_cast<float>(static_cast<double>(q[k]) * step);
  };
  if (v3) for (const auto& spec : layer_specs) read_layer(spec);
  else for (const auto& spec : layer_specs_v2) read_layer(spec);
  for (auto* kinds : {&m.liquid_kind, &m.cover_kind}) {
    const auto q = get_packed();
    kinds->resize(total);
    for (std::size_t k = 0; k < total; ++k) (*kinds)[k] = static_cast<std::uint8_t>(q[k]);
  }
  return m;
}

Key tile_vertex_key(const TileKey& t, unsigned i, unsigned j) {
  if (t.level < 0 || t.level > max_level) throw std::invalid_argument("tile level out of range");
  const std::int64_t per_edge = std::int64_t{tile_quads} << t.level;
  const std::int64_t step = 2 * lattice_q / per_edge;
  return face_key(t.face, -lattice_q + (t.x * tile_quads + i) * step, -lattice_q + (t.y * tile_quads + j) * step);
}

double level_spacing_rad(int level) { return (pi / 2.0) / (static_cast<double>(tile_quads) * std::ldexp(1.0, level)); }

unsigned level_octaves(double cell_spacing_rad, double spacing_rad) {
  // The finest detail band (abyssal hills, 4x the base frequency) must keep at least two
  // vertices per wavelength, or it would alias into shimmer.
  const double ratio = cell_spacing_rad / (4.0 * spacing_rad);
  if (ratio < 1.0) return 0;
  return std::min(max_shape_octaves, 1u + static_cast<unsigned>(std::floor(std::log(ratio) / std::log(2.03))));
}

Detail::Detail(const Master& master) : master_(master) {
  if (master.land_frac.empty()) throw std::invalid_argument("this master has no detail inputs (written before v3)");
  for (int l = 0; l <= max_level; ++l) octaves_[l] = std::max(master.base_octaves, level_octaves(master.cell_spacing_rad, level_spacing_rad(l)));
}

ShapeInputs Detail::inputs(const Vec3& unit) const {
  const LayerSample s = sample_master(master_, unit);
  return {s.land_frac, s.land_relief_m, s.sea_relief_m, s.edit_m};
}

double Detail::surface_m(const Vec3& unit, int level) const {
  const LayerSample s = sample_master(master_, unit);
  double h = shape_height({s.land_frac, s.land_relief_m, s.sea_relief_m, s.edit_m}, unit, octaves(level), master_.shape);
  if (mountains) {
    // Inland only: relief fades in over the coast's first few kilometres of land fraction.
    const double inland = std::clamp((s.land_frac - 0.5) / 0.2, 0.0, 1.0);
    const double amp = mountain_gain * std::max(0.0, s.orogeny_m) * inland * inland * (3.0 - 2.0 * inland);
    h += mountain_height(unit, amp, master_.radius_m, master_.radius_m * level_spacing_rad(level), static_cast<std::uint32_t>(master_.seed));
  }
  return h;
}

std::vector<Float4> gpu_master_inputs(const Master& m) {
  if (m.land_frac.empty()) throw std::invalid_argument("this master has no detail inputs (written before v3)");
  std::vector<Float4> out(m.land_frac.size());
  for (std::size_t v = 0; v < out.size(); ++v) out[v] = {m.land_frac[v], m.land_relief_m[v], m.sea_relief_m[v], m.edit_m[v]};
  return out;
}

TileLayers build_tile(const Detail& detail, const TileKey& key) {
  TileLayers t;
  t.key = key;
  const unsigned side = tile_quads + 1;
  t.surface_m.resize(side * side);
  t.liquid_level_m.resize(side * side);
  t.wet.resize(side * side);
  t.cover_m.resize(side * side);
  for (unsigned j = 0; j < side; ++j)
    for (unsigned i = 0; i < side; ++i) {
      const Vec3 d = key_direction(tile_vertex_key(key, i, j));
      const LayerSample s = sample_master(detail.master(), d);
      const std::size_t k = std::size_t{j} * side + i;
      t.surface_m[k] = static_cast<float>(detail.surface_m(d, key.level));
      t.liquid_level_m[k] = static_cast<float>(s.liquid_level_m);
      t.wet[k] = static_cast<float>(s.wet);
      t.cover_m[k] = static_cast<float>(s.cover_m);
    }
  return t;
}

double continuous_level(const Master& m, double distance_m, const LodParams& lod) {
  const double focal_px = 0.5 * lod.viewport_px / std::tan(0.5 * lod.vertical_fov_rad);
  const double level0_m = m.radius_m * level_spacing_rad(0);
  const double l = std::log2(level0_m * focal_px / (std::max(distance_m, 1e-3) * lod.vertex_px));
  return std::clamp(l, 0.0, static_cast<double>(max_level));
}

std::size_t MeshSampler::KeyHash::operator()(const std::array<std::int64_t, 4>& k) const noexcept {
  std::uint64_t h = 0xcbf29ce484222325ull;
  for (auto c : k) { h ^= static_cast<std::uint64_t>(c); h *= 0x100000001b3ull; h ^= h >> 29; }
  return static_cast<std::size_t>(h);
}

double MeshSampler::mesh_m(const Vec3& unit, int level) {
  level = std::clamp(level, 0, max_level);
  const FacePoint p = locate_face(unit);
  const std::int64_t per_edge = std::int64_t{tile_quads} << level;
  const double x = (p.s + 1.0) * 0.5 * static_cast<double>(per_edge), y = (p.t + 1.0) * 0.5 * static_cast<double>(per_edge);
  const std::int64_t i0 = std::clamp<std::int64_t>(static_cast<std::int64_t>(std::floor(x)), 0, per_edge - 1);
  const std::int64_t j0 = std::clamp<std::int64_t>(static_cast<std::int64_t>(std::floor(y)), 0, per_edge - 1);
  const double fx = x - static_cast<double>(i0), fy = y - static_cast<double>(j0);
  const std::int64_t step = 2 * lattice_q / per_edge;
  auto vertex = [&](std::int64_t i, std::int64_t j) {
    const Key k = face_key(p.face, -lattice_q + i * step, -lattice_q + j * step);
    const std::array<std::int64_t, 4> ck{k[0], k[1], k[2], level};
    if (auto it = cache_.find(ck); it != cache_.end()) return it->second;
    const double h = detail_.surface_m(key_direction(k), level);
    cache_.emplace(ck, h);
    return h;
  };
  const double h00 = vertex(i0, j0), h10 = vertex(i0 + 1, j0), h01 = vertex(i0, j0 + 1), h11 = vertex(i0 + 1, j0 + 1);
  return (1 - fy) * ((1 - fx) * h00 + fx * h10) + fy * ((1 - fx) * h01 + fx * h11);
}

double MeshSampler::rendered_m(const Vec3& unit, double level, const LodParams& lod) {
  const int l = static_cast<int>(std::floor(level));
  if (!lod.morph || l >= max_level) return mesh_m(unit, l);
  const double f = level - l;
  return (1.0 - f) * mesh_m(unit, l) + f * mesh_m(unit, l + 1);
}

}  // namespace planet::world
