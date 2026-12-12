// World Engine W1 checks. Several are adversarial: each detector is first shown to catch a
// planted defect (nearest-texel sampling, hard level switches) before it is trusted to pass.
#include "planet/world_master.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <map>
#include <numbers>
#include <set>
#include <source_location>
#include <string_view>

namespace {
using namespace planet;
using planet::tectonics::Vec3;
int failures = 0;

void check(bool condition, std::string_view description,
           const std::source_location location = std::source_location::current()) {
  if (!condition) {
    std::cerr << location.file_name() << ':' << location.line() << ": " << description << '\n';
    ++failures;
  }
}

double dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec3 cross(const Vec3& a, const Vec3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
Vec3 normalize(const Vec3& v) { const double n = std::sqrt(dot(v, v)); return {v[0] / n, v[1] / n, v[2] / n}; }
Vec3 along(const Vec3& p, const Vec3& t, double d) { return normalize({p[0] + t[0] * d, p[1] + t[1] * d, p[2] + t[2] * d}); }

std::uint64_t rng = 12345;
double uni() { rng = rng * 6364136223846793005ull + 1442695040888963407ull; return double(rng >> 11) * 0x1.0p-53; }

void lattice() {
  // Shared edges and corners collapse to one key: a cube grid of n has 6n^2 + 2 unique vertices.
  const unsigned n = 16;
  std::set<world::Key> keys;
  const std::int64_t step = 2 * world::lattice_q / n;
  for (int f = 0; f < 6; ++f)
    for (unsigned j = 0; j <= n; ++j)
      for (unsigned i = 0; i <= n; ++i) keys.insert(world::face_key(f, -world::lattice_q + i * step, -world::lattice_q + j * step));
  check(keys.size() == 6 * n * n + 2, "face edges and corners are shared exactly");
  // locate_face inverts the warp inside each face.
  double worst = 0.0;
  bool faces_ok = true;
  for (int k = 0; k < 600; ++k) {
    const int f = k % 6;
    const auto u = static_cast<std::int64_t>((uni() * 1.98 - 0.99) * world::lattice_q);
    const auto v = static_cast<std::int64_t>((uni() * 1.98 - 0.99) * world::lattice_q);
    const auto p = world::locate_face(world::key_direction(world::face_key(f, u, v)));
    faces_ok = faces_ok && p.face == f;
    worst = std::max({worst, std::abs(p.s - double(u) / world::lattice_q), std::abs(p.t - double(v) / world::lattice_q)});
  }
  check(faces_ok && worst < 1e-12, "locate_face inverts the cube warp");
}

struct Fixture {
  tectonics::Recipe recipe;
  tectonics::Grid grid;
  tectonics::World world;
  tectonics::SurfaceField field;
  world::Master master;
  Fixture() : recipe(make()), grid(recipe.cells), world(tectonics::run(recipe, grid)), field(tectonics::bake_surface(world, grid)) {
    world::MasterRecipe mr;
    mr.res = 64;
    master = world::bake_master(world, grid, field, mr);
  }
  static tectonics::Recipe make() {
    tectonics::Recipe r;
    r.cells = 12000;
    r.plates = 10;
    r.duration_myr = 300;
    return r;
  }
};

void master_layers(const Fixture& fx) {
  const auto& m = fx.master;
  const std::size_t total = 6 * m.face_vertices();
  check(m.bedrock_m.size() == total && m.liquid_level_m.size() == total && m.cover_kind.size() == total, "every layer covers every vertex");
  // Copies of a shared vertex on different faces hold identical values in every layer.
  const std::int64_t step = 2 * world::lattice_q / m.res;
  std::map<world::Key, std::size_t> first;
  bool same = true;
  for (int f = 0; f < 6; ++f)
    for (unsigned j = 0; j <= m.res; ++j)
      for (unsigned i = 0; i <= m.res; ++i) {
        if (i != 0 && j != 0 && i != m.res && j != m.res) continue;
        const auto k = world::face_key(f, -world::lattice_q + i * step, -world::lattice_q + j * step);
        const std::size_t idx = m.index(f, i, j);
        auto [it, fresh] = first.try_emplace(k, idx);
        if (!fresh) {
          const std::size_t o = it->second;
          same = same && m.bedrock_m[o] == m.bedrock_m[idx] && m.liquid_level_m[o] == m.liquid_level_m[idx] &&
                 m.cover_m[o] == m.cover_m[idx] && m.wet[o] == m.wet[idx] && m.continental[o] == m.continental[idx];
        }
      }
  check(same, "shared face-edge vertices agree in every layer");

  // Water is its own layer: the ocean sits at sea level, every wet vertex lies under its level,
  // and the sea floor (bedrock) keeps its relief under the water.
  std::size_t wet = 0, ocean = 0, below = 0, deep = 0;
  for (std::size_t k = 0; k < total; ++k) {
    if (!m.liquid_kind[k]) continue;
    ++wet;
    if (m.liquid_level_m[k] == m.sea_level_m) ++ocean;
    if (m.bedrock_m[k] + m.cover_m[k] <= m.liquid_level_m[k] + 0.8) ++below;  // Within storage steps.
    if (m.bedrock_m[k] < -3000.0) ++deep;
  }
  const double wet_share = double(wet) / total;
  check(wet_share > 1.0 - fx.world.stats.continental_fraction - 0.2 && wet_share < 1.0 - fx.world.stats.continental_fraction + 0.15,
        "ocean area tracks oceanic crust");
  check(below == wet, "every wet vertex is under its water level");
  check(ocean > wet * 9 / 10, "most water is one connected ocean at sea level");
  check(deep > wet / 4, "abyssal sea floor relief is kept under the water");
  double max_cover = 0.0;
  for (float c : m.cover_m) max_cover = std::max(max_cover, double(c));
  check(max_cover > 50.0, "sediment collects on old ocean floor");
}

void round_trip(const Fixture& fx) {
  const auto path = std::filesystem::temp_directory_path() / "world-master-roundtrip.lwm";
  world::write_master(fx.master, path);
  const world::Master back = world::read_master(path);
  check(back.res == fx.master.res && back.bedrock_m == fx.master.bedrock_m && back.liquid_level_m == fx.master.liquid_level_m &&
            back.wet == fx.master.wet && back.liquid_kind == fx.master.liquid_kind && back.base_octaves == fx.master.base_octaves,
        "master survives a compressed write and read unchanged");
  const auto bytes = std::filesystem::file_size(path);
  const auto raw = 6 * fx.master.face_vertices() * (9 * sizeof(float) + 2);
  check(bytes * 4 < raw, "compressed master is under a quarter of its raw size");
  std::cout << "  master file: " << bytes << " bytes vs " << raw << " raw\n";
  std::filesystem::remove(path);
  const world::Master again = world::bake_master(fx.world, fx.grid, fx.field, [] { world::MasterRecipe r; r.res = 64; return r; }());
  check(again.bedrock_m == fx.master.bedrock_m && again.liquid_level_m == fx.master.liquid_level_m, "master bake is deterministic");
}

// Largest jump between samples along short walks at two step sizes. A continuous surface
// shrinks its jumps with the step; a stair-step or seam does not.
std::pair<double, double> jumps(const world::Master& m, world::Filter filter, bool across_edges) {
  const double texel = (std::numbers::pi / 2.0) / m.res;
  double coarse = 0.0, fine = 0.0;
  for (int k = 0; k < 300; ++k) {
    Vec3 p;
    if (across_edges) {
      // Start just before a face edge and walk across it.
      const int f = k % 6;
      const auto v = static_cast<std::int64_t>((uni() * 1.8 - 0.9) * world::lattice_q);
      p = world::key_direction(world::face_key(f, world::lattice_q - world::lattice_q / (2 * m.res), v));
    } else {
      const double z = 2 * uni() - 1, a = 2 * std::numbers::pi * uni(), r = std::sqrt(1 - z * z);
      p = {r * std::cos(a), r * std::sin(a), z};
    }
    const Vec3 t = normalize(cross(p, std::abs(p[2]) < 0.9 ? Vec3{0, 0, 1} : Vec3{1, 0, 0}));
    for (int pass = 0; pass < 2; ++pass) {
      const double step = pass == 0 ? texel / 8.0 : texel / 128.0;
      const int n = pass == 0 ? 16 : 256;  // Both walks cover two texels.
      double prev = world::sample_master(m, p, filter).surface_m(), worst = 0.0;
      for (int s = 1; s <= n; ++s) {
        const double h = world::sample_master(m, along(p, t, step * s), filter).surface_m();
        worst = std::max(worst, std::abs(h - prev));
        prev = h;
      }
      (pass == 0 ? coarse : fine) = std::max(pass == 0 ? coarse : fine, worst);
    }
  }
  return {coarse, fine};
}

void continuity(const Fixture& fx) {
  const auto [nc, nf] = jumps(fx.master, world::Filter::nearest, false);
  check(nf > nc / 4.0, "planted defect: the detector catches nearest-texel stair-steps");
  const auto [c, f] = jumps(fx.master, world::Filter::catmull_rom, false);
  check(f < c / 8.0, "master sampling is continuous: no stair-steps between texels");
  const auto [ec, ef] = jumps(fx.master, world::Filter::catmull_rom, true);
  check(ef < ec / 8.0, "master sampling is continuous across cube-face edges");
  std::cout << "  continuity: nearest " << nc << " -> " << nf << " m, filtered " << c << " -> " << f << " m, across faces " << ec
            << " -> " << ef << " m\n";
}

void tiles_and_levels(const Fixture& fx) {
  const world::Detail detail(fx.master);
  // Neighbouring tiles, including across a cube-face edge, produce identical edge vertices.
  const int level = 3;
  const std::int64_t last = (std::int64_t{1} << level) - 1;
  const world::TileKey a{0, level, last, 2}, b{2, level, 0, 2};  // Face 0's +u edge meets face 2's -u edge.
  const auto ta = world::build_tile(detail, a), tb = world::build_tile(detail, b);
  bool seam = true;
  for (unsigned j = 0; j <= world::tile_quads; ++j) {
    const auto ka = world::tile_vertex_key(a, world::tile_quads, j), kb = world::tile_vertex_key(b, 0, j);
    seam = seam && ka == kb && ta.surface_m[j * (world::tile_quads + 1) + world::tile_quads] == tb.surface_m[j * (world::tile_quads + 1)];
  }
  check(seam, "tiles on either side of a cube-face edge share identical edge vertices");

  // Levels telescope: each level adds a smaller band than the one before.
  double band[6] = {};
  for (int k = 0; k < 400; ++k) {
    const double z = 2 * uni() - 1, ang = 2 * std::numbers::pi * uni(), r = std::sqrt(1 - z * z);
    const Vec3 p{r * std::cos(ang), r * std::sin(ang), z};
    for (int l = 0; l < 6; ++l) band[l] += std::abs(detail.surface_m(p, 6 + 2 * l + 2) - detail.surface_m(p, 6 + 2 * l));
  }
  bool shrinking = band[1] > 0.0;
  for (int l = 2; l < 6; ++l) shrinking = shrinking && band[l] < band[l - 1];
  check(shrinking, "each finer level adds a smaller band of detail");

  // Pops: rendered height at fixed points while the camera descends. Hard switches put a whole
  // band into one frame; blended levels spread it over the level's altitude range.
  const Vec3 ground = normalize({0.6, 0.5, 0.62});
  world::LodParams lod;
  world::LodParams hard = lod;
  hard.morph = false;
  auto score = [&](const world::LodParams& p) {
    world::MeshSampler sampler(detail);
    double worst = 0.0;
    for (int probe = 0; probe < 16; ++probe) {
      const Vec3 g = normalize({ground[0] + 1e-5 * probe, ground[1] - 7e-6 * probe, ground[2]});
      std::vector<double> h;
      for (int f = 0; f < 400; ++f) {
        const double alt = 2.0e6 * std::pow(500.0 / 2.0e6, f / 399.0);
        h.push_back(sampler.rendered_m(g, world::continuous_level(fx.master, alt, p), p));
      }
      for (std::size_t i = 1; i < h.size(); ++i) {
        const std::size_t a0 = i > 30 ? i - 30 : 1, a1 = std::min(h.size() - 1, i + 30);
        double total = 0.0;
        for (std::size_t k = a0; k <= a1; ++k) total += std::abs(h[k] - h[k - 1]);
        if (total > 0.05) worst = std::max(worst, std::abs(h[i] - h[i - 1]) / total);
      }
    }
    return worst;
  };
  const double planted = score(hard), blended = score(lod);
  check(planted > 0.5, "planted defect: the pop detector catches hard level switches");
  check(blended < 0.2, "blended levels never pop during a descent");
  std::cout << "  pops: hard switches " << planted << ", blended " << blended << '\n';
}

// The first W1 draft rebuilt shapes from the master's vertex grid and added only the octaves
// the master lacked. The descent showed beads along every coast, one per master vertex,
// because the grid cannot hold a shoreline's sharp turn. These checks keep that out.
void no_grid_in_detail(const Fixture& fx) {
  const world::Detail detail(fx.master);
  const unsigned base = fx.master.base_octaves;
  // 1. How large the draft's error was: the filtered master surface against the detail shape
  // at the same octaves, at points between vertices along shores.
  double draft_error = 0.0;
  std::vector<Vec3> probes;
  for (int k = 0; k < 40000 && probes.size() < 400; ++k) {
    const double z = 2 * uni() - 1, a = 2 * std::numbers::pi * uni(), r = std::sqrt(1 - z * z);
    const Vec3 p{r * std::cos(a), r * std::sin(a), z};
    if (std::abs(detail.surface_m(p, 0)) < 150.0) probes.push_back(p);
  }
  for (const auto& p : probes)
    draft_error = std::max(draft_error, std::abs(world::sample_master(fx.master, p).surface_m() -
                                                 world::shape_height(detail.inputs(p), p, base, fx.master.shape)));
  check(draft_error > 5.0, "planted defect: grid-rebuilt shores differ from the true shore");
  // 2. Detail ignores the master's height grid entirely: scrambling it with a vertex-periodic
  // pattern changes nothing in the tiles.
  world::Master scrambled = fx.master;
  for (std::size_t k = 0; k < scrambled.bedrock_m.size(); ++k) scrambled.bedrock_m[k] += (k % 2 ? 300.0f : -300.0f);
  const world::Detail a(fx.master), b(scrambled);
  bool same = true;
  for (const auto& p : probes) same = same && a.surface_m(p, 9) == b.surface_m(p, 9);
  check(same, "detail tiles take no shape from the master's vertex grid");
  // 3. At the master's own vertices, detail at the master's octaves reproduces the stored
  // surface, so far-away composites and close-up tiles agree.
  double worst = 0.0;
  const std::int64_t step = 2 * world::lattice_q / fx.master.res;
  for (int k = 0; k < 500; ++k) {
    const int f = k % 6;
    const unsigned i = static_cast<unsigned>(uni() * fx.master.res), j = static_cast<unsigned>(uni() * fx.master.res);
    const Vec3 d = world::key_direction(world::face_key(f, -world::lattice_q + i * step, -world::lattice_q + j * step));
    const auto idx = fx.master.index(f, i, j);
    worst = std::max(worst, std::abs(world::shape_height(detail.inputs(d), d, base, fx.master.shape) - (fx.master.bedrock_m[idx] + fx.master.cover_m[idx])));
  }
  check(worst < 1.0, "detail at master vertices matches the stored surface");
  std::cout << "  shore error a grid rebuild would show: " << draft_error << " m; vertex agreement " << worst << " m\n";
}

// The GPU path is float32. Below level 16 it evaluates noise directly; from 16 to 20 it
// rebases lattice coordinates on each tile's centre. Both must match the double reference in
// height and, because shading reads slopes, in the slope between neighbouring vertices: fine
// octaves are millimetres tall but as steep as coarse ones, so float noise would show as grain.
void gpu_precision(const Fixture& fx) {
  const world::Detail detail(fx.master);
  struct Err { double height = 0, slope = 0; };
  auto worst_at = [&](int level, bool force_direct) {
    Err worst;
    const unsigned oct = detail.octaves(level);
    const double spacing_m = fx.master.radius_m * world::level_spacing_rad(level);
    for (int face = 0; face < 6; ++face) {
      const std::int64_t tiles = std::int64_t{1} << level;
      const world::TileKey key{face, level, static_cast<std::int64_t>(uni() * tiles), static_cast<std::int64_t>(uni() * tiles)};
      const double size = 2.0 / static_cast<double>(tiles);
      const double s0 = -1.0 + (key.x + 0.5) * size, t0 = -1.0 + (key.y + 0.5) * size;
      const auto centre = detail.inputs(world::face_direction(face, s0, t0));
      auto frame = world::tile_frame(face, level, s0, t0, oct, fx.master.shape, centre);
      if (force_direct) {  // Planted: float lattice coordinates and float coast sums, no tile frame help.
        frame.level = world::rebase_level - 1;
        frame.taylor_octaves = 0;
        frame.c_ref = float(centre.land - 0.5);
      }
      auto both = [&](unsigned i, unsigned j) {
        const Vec3 d = world::key_direction(world::tile_vertex_key(key, i, j));
        const auto in = detail.inputs(d);
        // The shader interpolates master texels minus the centre values, so its inputs are
        // float offsets; the reference takes the same values in double.
        const std::array<float, 4> fin{float(in.land - centre.land), float(in.land_m - centre.land_m), float(in.sea_m - centre.sea_m),
                                       float(in.edit_m - centre.edit_m)};
        const double ref = world::shape_height({centre.land + fin[0], centre.land_m + fin[1], centre.sea_m + fin[2], centre.edit_m + fin[3]},
                                               d, oct, fx.master.shape);
        const float ds = static_cast<float>((static_cast<double>(i) - world::tile_quads / 2.0) * size / world::tile_quads);
        const float dt = static_cast<float>((static_cast<double>(j) - world::tile_quads / 2.0) * size / world::tile_quads);
        const float gpu = world::shape_height_gpu(fin, {float(d[0]), float(d[1]), float(d[2])}, ds, dt, oct, fx.master.shape.seed,
                                                  float(fx.master.shape.base_freq), frame);
        return std::pair<double, double>{ref, double(frame.h_ref) + double(gpu)};
      };
      for (int v = 0; v < 40; ++v) {
        const unsigned i = static_cast<unsigned>(uni() * world::tile_quads), j = static_cast<unsigned>(uni() * (world::tile_quads + 1));
        const auto [r0, g0] = both(i, j);
        const auto [r1, g1] = both(i + 1, j);
        worst.height = std::max(worst.height, std::abs(r0 - g0));
        worst.slope = std::max(worst.slope, std::abs((r1 - r0) - (g1 - g0)) / spacing_m);
      }
    }
    return worst;
  };
  std::cout << "  gpu float path, worst height / slope error by level:";
  bool ok = true;
  Err deepest;
  for (int level : {0, 4, 8, 12, 15, 16, 18, 20}) {
    const Err e = worst_at(level, false);
    if (level == 20) deepest = e;
    std::cout << ' ' << level << ':' << e.height << "m/" << e.slope;
    // Height: 5 cm, or a ten-thousandth of the vertex spacing on coarse levels (5 cm on a
    // 1.2 km level-8 grid is invisible, and the direct path depends on position alone, so
    // neighbouring tiles still agree exactly). Slope: under a 1% grade everywhere.
    const double spacing_m = fx.master.radius_m * world::level_spacing_rad(level);
    ok = ok && e.height < std::max(0.05, 1e-4 * spacing_m) && e.slope < 0.01;
  }
  const Err planted = worst_at(20, true);
  std::cout << "; level 20 without rebasing: " << planted.height << "m/" << planted.slope << '\n';
  check(ok, "float32 GPU path matches the double reference: invisible height error and under a 1% grade at every level");
  // Today's analytic spectrum is gentle at fine scales, so the planted error is modest in
  // absolute terms; rougher spectra (the landform library) scale it up. It must still stand
  // well clear of the rebased path's error.
  check(planted.slope > 5.0 * deepest.slope, "planted defect: unrebased float at level 20 shows as wrong slopes");
}

// A one-cell island's coarse land field is a hexagon (barycentric over the tectonic cells).
// The coast noise must bend it out of that shape: the hexagon's six-fold harmonic in the
// island's outline must not stand out of the noise. Planted: the earlier, weaker coast noise.
struct Hexness { double ratio, area; };
Hexness hexness(double coast_amp) {
  const double spacing = 0.0172;  // About 110 km of tectonic cell on an Earth-sized world.
  constexpr int islands = 24, rays = 360;
  // Land value at a triangular-lattice node: 1 at the island cell, 0.4 at its ring, 0 beyond.
  auto node = [](int q, int r) {
    const int d = (std::abs(q) + std::abs(r) + std::abs(q + r)) / 2;
    return d == 0 ? 1.0 : d == 1 ? 0.4 : 0.0;
  };
  auto field = [&](double x, double y) {  // x, y in cell units; barycentric like sample_cells.
    const double v = y / (std::sqrt(3.0) / 2.0), u = x - 0.5 * v;
    const int i = int(std::floor(u)), j = int(std::floor(v));
    const double fu = u - i, fv = v - j;
    if (fu + fv < 1.0) return (1.0 - fu - fv) * node(i, j) + fu * node(i + 1, j) + fv * node(i, j + 1);
    return (fu + fv - 1.0) * node(i + 1, j + 1) + (1.0 - fu) * node(i, j + 1) + (1.0 - fv) * node(i + 1, j);
  };
  double h6 = 0.0, rest = 0.0, area = 0.0;
  for (int k = 0; k < islands; ++k) {
    const double a = 0.7 + 2.399963 * k, z = -0.9 + 1.8 * (k + 0.5) / islands;  // Spread over the sphere.
    const Vec3 c{std::sqrt(1 - z * z) * std::cos(a), std::sqrt(1 - z * z) * std::sin(a), z};
    const Vec3 e1 = normalize(cross(c, std::abs(c[2]) < 0.9 ? Vec3{0, 0, 1} : Vec3{1, 0, 0})), e2 = cross(c, e1);
    world::ShapeParams params{static_cast<std::uint32_t>(9001 + k), 1.0 / (2.0 * spacing), coast_amp};
    std::vector<double> radius(rays);
    for (int r = 0; r < rays; ++r) {
      const double th = 2.0 * std::numbers::pi * r / rays;
      double t = 0.0;
      for (; t < 2.0; t += 0.004) {
        const double x = t * std::cos(th), y = t * std::sin(th);
        Vec3 d{c[0] + spacing * (x * e1[0] + y * e2[0]), c[1] + spacing * (x * e1[1] + y * e2[1]), c[2] + spacing * (x * e1[2] + y * e2[2])};
        d = normalize(d);
        if (world::shape_height({field(x, y), 300.0, -3000.0, 0.0}, d, 8, params) <= 0.0) break;
      }
      radius[r] = t;
    }
    double mean = 0.0;
    for (double v : radius) mean += v;
    mean /= rays;
    area += mean * mean;
    for (int m = 1; m <= 30; ++m) {
      double re = 0.0, im = 0.0;
      for (int r = 0; r < rays; ++r) {
        const double th = 2.0 * std::numbers::pi * r / rays;
        re += radius[r] * std::cos(m * th);
        im += radius[r] * std::sin(m * th);
      }
      const double p = (re * re + im * im) / (mean * mean * rays * rays);
      (m == 6 ? h6 : rest) += p;
    }
  }
  // Six-fold power against the mean power of the other 29 harmonics; 1 means it does not stand out.
  return {h6 / (rest / 29.0), area / islands / (0.83 * 0.83)};
}

void no_polygon_coasts() {
  const auto weak = hexness(0.35), now = hexness(world::ShapeParams{}.coast_amp), none = hexness(0.0);
  std::cout << "hexness: grid " << none.ratio << ", weak noise " << weak.ratio << ", shipped " << now.ratio << " (area x" << now.area << ")\n";
  check(none.ratio > 20.0, "planted defect: a bare grid island reads as a hexagon");
  check(weak.ratio > 4.0, "planted defect: the earlier coast noise leaves the hexagon visible");
  check(now.ratio < 3.0, "coast noise hides the tectonic grid's hexagon in small islands");
  check(now.area > 0.4 && now.area < 2.5, "small islands survive the coast noise at about their size");
}

// The shader samples the master itself. Its texel position is anchored on the tile centre
// (integer texel + float fraction); planted: one absolute float texel coordinate, which at
// level 20 rounds to steps wider than a vertex and stair-steps the inputs.
void gpu_master_sampling(const Fixture& fx) {
  const world::Detail detail(fx.master);
  const auto packed = world::gpu_master_inputs(fx.master);
  auto worst = [&](bool planted) {
    double slope = 0.0;
    for (int face = 0; face < 6; ++face) {
      const int level = 20;
      const double size = std::ldexp(2.0, -level);
      const double s0 = -0.9 + 1.8 * uni(), t0 = -0.9 + 1.8 * uni();
      const auto centre = detail.inputs(world::face_direction(face, s0, t0));
      const auto frame = world::tile_frame(face, level, s0, t0, detail.octaves(level), fx.master.shape, centre);
      auto g = world::pack_gpu_frame(frame, detail.octaves(level), fx.master.shape, centre, fx.master.res);
      if (planted) {
        g.texel_fx = float((s0 + 1.0) * 0.5 * fx.master.res);
        g.texel_fy = float((t0 + 1.0) * 0.5 * fx.master.res);
        g.texel_i = g.texel_j = 0;
      }
      const double spacing = fx.master.radius_m * world::level_spacing_rad(level);
      double prev_err = 0.0;
      for (unsigned i = 0; i <= world::tile_quads; ++i) {
        const float ds = (float(i) - world::tile_quads * 0.5f) * (g.size / world::tile_quads);
        const auto ref = detail.inputs(world::face_direction(face, s0 + double(ds), t0));
        const auto got = world::sample_inputs_gpu(packed, g, ds, 0.0f);
        const double err = (double(g.in_ref[1]) + got[1]) - ref.land_m + (double(g.in_ref[2]) + got[2]) - ref.sea_m;
        if (i) slope = std::max(slope, std::abs(err - prev_err) / spacing);
        prev_err = err;
      }
    }
    return slope;
  };
  const double anchored = worst(false), planted = worst(true);
  std::cout << "  gpu master sampling, level-20 relief slope error: anchored " << anchored << ", planted absolute float " << planted << '\n';
  // The test master is only 64 per face; at 1,024 per face the planted error grows 16-fold.
  check(planted > 10.0 * anchored, "planted defect: absolute float texel coordinates stair-step the inputs at level 20");
  check(anchored < 0.001, "anchored GPU master sampling keeps input slopes under a 0.1% grade at level 20");
}
}  // namespace

// Mountain landforms (experiment): continuous in space and across levels, zero where there is
// no orogeny, and in the range of real ranges' relief and slopes on a 13 km patch at 53 m.
void mountains() {
  const double R = 6.371e6;
  const Vec3 u0 = normalize({0.3, 0.8, 0.52});
  const Vec3 t1 = normalize(cross(u0, {0, 0, 1}));
  const Vec3 t2 = cross(u0, t1);
  check(world::mountain_height(u0, 0.0, R, 50.0, 7) == 0.0, "no orogeny, no mountains");
  // Continuity: the largest jump between neighbours shrinks with the step (no creases or seams).
  // Start on a slope (valley floors are flat by design and would pass trivially).
  Vec3 start = u0;
  for (int k = 0; k < 200; ++k) {
    const Vec3 c = along(u0, t2, k * 700.0 / R);
    if (std::abs(world::mountain_height(c, 2000.0, R, 10.0, 7) - world::mountain_height(along(c, t1, 50.0 / R), 2000.0, R, 10.0, 7)) > 10.0) { start = c; break; }
  }
  auto worst_jump = [&](double step_m) {
    double worst = 0.0;
    for (int k = 0; k < 4000; ++k) {
      const Vec3 a = along(start, t1, (k * step_m) / R), b = along(start, t1, ((k + 1) * step_m) / R);
      worst = std::max(worst, std::abs(world::mountain_height(a, 2000.0, R, 10.0, 7) - world::mountain_height(b, 2000.0, R, 10.0, 7)));
    }
    return worst;
  };
  const double coarse = worst_jump(1.0), fine = worst_jump(0.125);
  check(coarse > 0.05, "the continuity walk crosses real slopes");
  std::cout << "mountains: worst jump " << coarse << " m per 1 m step, " << fine << " m per 0.125 m step\n";
  check(fine < 0.3 * coarse, "mountain height is continuous: jumps shrink with the step");
  // Across levels: the last octave fades in, so a 1% finer spacing changes heights by little.
  double level_jump = 0.0;
  for (int k = 0; k < 400; ++k) {
    const Vec3 p = along(along(u0, t1, (k * 37.0) / R), t2, (k * 11.0) / R);
    level_jump = std::max(level_jump, std::abs(world::mountain_height(p, 2000.0, R, 50.0, 7) - world::mountain_height(p, 2000.0, R, 49.5, 7)));
  }
  check(level_jump < 2.0, "mountain detail grows continuously with level (no pops)");
  // Real-range statistics (Alps, Himalaya: relief 2.9 to 4.4 km, mean slope 25 to 28 degrees),
  // averaged over six 13 km patches, since one patch can sit on a valley floor.
  const int n = 128;
  const double sp = 106.0;
  double lo = 0.0, hi = 0.0, slope = 0.0;
  for (int patch = 0; patch < 6; ++patch) {
    const Vec3 c = normalize({std::cos(patch * 1.1), std::sin(patch * 1.1), 0.3 * patch - 0.8});
    const Vec3 a1 = normalize(cross(c, {0, 0, 1})), a2 = cross(c, a1);
    std::vector<double> h(n * n);
    for (int y = 0; y < n; ++y)
      for (int x = 0; x < n; ++x) h[y * n + x] = world::mountain_height(along(along(c, a1, (x - n / 2) * sp / R), a2, (y - n / 2) * sp / R), 4000.0, R, sp, 7);
    double plo = 1e9, phi = -1e9, ps = 0.0;
    for (int y = 1; y < n - 1; ++y)
      for (int x = 1; x < n - 1; ++x) {
        const double gx = (h[y * n + x + 1] - h[y * n + x - 1]) / (2 * sp), gy = (h[(y + 1) * n + x] - h[(y - 1) * n + x]) / (2 * sp);
        ps += std::atan(std::hypot(gx, gy)) * 180.0 / std::numbers::pi;
      }
    for (double v : h) { plo = std::min(plo, v); phi = std::max(phi, v); }
    lo += plo / 6.0; hi += phi / 6.0; slope += ps / double((n - 2) * (n - 2)) / 6.0;
  }
  std::cout << "mountains: mean patch relief " << hi - lo << " m, mean slope " << slope << " deg\n";
  check(hi - lo > 1500.0 && hi - lo < 7000.0, "mountain relief is in the range of real ranges");
  check(slope > 15.0 && slope < 35.0, "mountain slopes are in the range of real ranges");
}

int main() {
  lattice();
  mountains();
  const Fixture fx;
  master_layers(fx);
  round_trip(fx);
  continuity(fx);
  tiles_and_levels(fx);
  no_grid_in_detail(fx);
  gpu_precision(fx);
  no_polygon_coasts();
  gpu_master_sampling(fx);
  if (failures) std::cerr << failures << " world master check(s) failed\n";
  else std::cout << "world master: all checks passed\n";
  return failures ? 1 : 0;
}
