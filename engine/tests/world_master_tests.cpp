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
  const world::Detail detail(fx.master, fx.grid, fx.field);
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
  const unsigned base = fx.master.base_octaves;
  // 1. How large the draft's error was: filtered master against the analytic surface it was
  // sampled from, at points between vertices along shores.
  double draft_error = 0.0;
  std::vector<Vec3> probes;
  for (int k = 0; k < 20000 && probes.size() < 400; ++k) {
    const double z = 2 * uni() - 1, a = 2 * std::numbers::pi * uni(), r = std::sqrt(1 - z * z);
    const Vec3 p{r * std::cos(a), r * std::sin(a), z};
    if (std::abs(tectonics::sample_surface(fx.field, fx.grid, p, base)) < 150.0) probes.push_back(p);
  }
  for (const auto& p : probes)
    draft_error = std::max(draft_error, std::abs(world::sample_master(fx.master, p).surface_m() - tectonics::sample_surface(fx.field, fx.grid, p, base)));
  check(draft_error > 5.0, "planted defect: grid-rebuilt shores differ from the true shore");
  // 2. Detail ignores the master's height grid entirely: scrambling it with a vertex-periodic
  // pattern changes nothing in the tiles.
  world::Master scrambled = fx.master;
  for (std::size_t k = 0; k < scrambled.bedrock_m.size(); ++k) scrambled.bedrock_m[k] += (k % 2 ? 300.0f : -300.0f);
  const world::Detail a(fx.master, fx.grid, fx.field), b(scrambled, fx.grid, fx.field);
  bool same = true;
  for (const auto& p : probes) same = same && a.surface_m(p, 9) == b.surface_m(p, 9);
  check(same, "detail tiles take no shape from the master's vertex grid");
  std::cout << "  shore error a grid rebuild would show: " << draft_error << " m (detail tiles: 0 by construction)\n";
}
}  // namespace

int main() {
  lattice();
  const Fixture fx;
  master_layers(fx);
  round_trip(fx);
  continuity(fx);
  tiles_and_levels(fx);
  no_grid_in_detail(fx);
  if (failures) std::cerr << failures << " world master check(s) failed\n";
  else std::cout << "world master: all checks passed\n";
  return failures ? 1 : 0;
}
