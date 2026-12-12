#include "planet/detail_fixture.hpp"

#include "planet/world_master.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace planet::world {

std::size_t DetailFixture::vertices_per_tile() const { return std::size_t{tile_quads + 1} * (tile_quads + 1); }

DetailFixture make_detail_fixture(int per_level) {
  tectonics::Recipe r;
  r.cells = 12000;
  r.plates = 10;
  r.duration_myr = 300;
  const tectonics::Grid grid(r.cells);
  const auto history = tectonics::run(r, grid);
  const auto field = tectonics::bake_surface(history, grid);
  MasterRecipe mr;
  mr.res = 64;
  const auto master = bake_master(history, grid, field, mr);
  const Detail detail(master);

  DetailFixture fx;
  fx.master_res = master.res;
  fx.master_inputs = gpu_master_inputs(master);
  std::uint64_t rng = 0x5eed1847ull;
  auto uni = [&] { rng = rng * 6364136223846793005ull + 1442695040888963407ull; return double(rng >> 11) * 0x1.0p-53; };
  const unsigned n = tile_quads + 1;
  auto add = [&](int face, int level, bool planted) {
    const std::int64_t count = std::int64_t{1} << level;
    const TileKey key{face, level, static_cast<std::int64_t>(uni() * count), static_cast<std::int64_t>(uni() * count)};
    const double size = 2.0 / static_cast<double>(count);
    const double s0 = -1.0 + (key.x + 0.5) * size, t0 = -1.0 + (key.y + 0.5) * size;
    const unsigned oct = detail.octaves(level);
    const auto centre = detail.inputs(face_direction(face, s0, t0));
    auto frame = tile_frame(face, level, s0, t0, oct, master.shape, centre);
    if (planted) {  // Float lattice coordinates and float coast sums, no tile-frame help.
      frame.level = rebase_level - 1;
      frame.taylor_octaves = 0;
      frame.c_ref = float(centre.land - 0.5);
    }
    const GpuTileFrame g = pack_gpu_frame(frame, oct, master.shape, centre, master.res);
    fx.frames.push_back(g);
    fx.levels.push_back(static_cast<std::uint32_t>(level));
    fx.planted.push_back(planted ? 1u : 0u);
    fx.spacing_m.push_back(master.radius_m * level_spacing_rad(level));
    for (unsigned j = 0; j < n; ++j)
      for (unsigned i = 0; i < n; ++i) {
        // The shader's own float vertex offsets, so the reference sees the same point.
        const float ds = (float(i) - tile_quads * 0.5f) * (g.size / tile_quads);
        const float dt = (float(j) - tile_quads * 0.5f) * (g.size / tile_quads);
        const auto d = face_direction(face, s0 + double(ds), t0 + double(dt));
        const auto in = detail.inputs(d);
        const std::array<float, 4> fin{float(in.land - centre.land), float(in.land_m - centre.land_m), float(in.sea_m - centre.sea_m),
                                       float(in.edit_m - centre.edit_m)};
        fx.inputs.insert(fx.inputs.end(), fin.begin(), fin.end());
        fx.reference.push_back(
            shape_height({centre.land + fin[0], centre.land_m + fin[1], centre.sea_m + fin[2], centre.edit_m + fin[3]}, d, oct, master.shape));
        // The shader's float direction, from float face coordinates.
        fx.cpu_float.push_back(shape_height_gpu(fin, face_direction_f(face, g.s0 + ds, g.t0 + dt), ds, dt, oct, master.shape.seed,
                                                float(master.shape.base_freq), frame));
        const auto sampled = sample_inputs_gpu(fx.master_inputs, g, ds, dt);
        fx.cpu_float_master.push_back(shape_height_gpu(sampled, face_direction_f(face, g.s0 + ds, g.t0 + dt), ds, dt, oct,
                                                       master.shape.seed, float(master.shape.base_freq), frame));
      }
  };
  for (int level : {0, 4, 8, 12, 15, 16, 18, 20})
    for (int k = 0; k < per_level; ++k) add(k % 6, level, false);
  for (int k = 0; k < per_level; ++k) add(k % 6, 20, true);
  return fx;
}

DetailCheck check_detail_fixture(const DetailFixture& fx, const std::vector<float>& gpu, double mirror_tolerance_m, bool master_path) {
  DetailCheck out;
  const auto& mirror_heights = master_path ? fx.cpu_float_master : fx.cpu_float;
  const std::size_t verts = fx.vertices_per_tile(), side = tile_quads + 1;
  if (gpu.size() != fx.frames.size() * verts) return out;
  double shipped20 = 0;
  bool ok = true;
  std::map<int, double> spacing;
  for (std::size_t t = 0; t < fx.frames.size(); ++t) {
    double height = 0, slope = 0, mirror = 0;
    auto err = [&](std::size_t v) { return double(fx.frames[t].h_ref) + double(gpu[t * verts + v]) - fx.reference[t * verts + v]; };
    for (std::size_t v = 0; v < verts; ++v) {
      height = std::max(height, std::abs(err(v)));
      mirror = std::max(mirror, std::abs(double(gpu[t * verts + v]) - double(mirror_heights[t * verts + v])));
      if (v % side + 1 < side) slope = std::max(slope, std::abs(err(v + 1) - err(v)) / fx.spacing_m[t]);
    }
    if (fx.planted[t]) { out.planted_slope = std::max(out.planted_slope, slope); continue; }
    const int level = static_cast<int>(fx.levels[t]);
    auto& e = out.levels[level];
    e.height_m = std::max(e.height_m, height);
    e.slope = std::max(e.slope, slope);
    e.vs_cpu_float_m = std::max(e.vs_cpu_float_m, mirror);
    spacing[level] = fx.spacing_m[t];
    if (level == 20) shipped20 = std::max(shipped20, slope);
  }
  for (const auto& [level, e] : out.levels) {
    const bool mirror_ok = level < rebase_level || mirror_tolerance_m < 0 || e.vs_cpu_float_m < mirror_tolerance_m;
    ok = ok && e.height_m < std::max(0.05, 1e-4 * spacing[level]) && e.slope < 0.01 && mirror_ok;
  }
  out.ok = ok && out.planted_slope > 5.0 * shipped20;
  return out;
}

std::string DetailCheck::json() const {
  std::ostringstream s;
  s << "{\"ok\":" << (ok ? "true" : "false") << ",\"planted_level20_slope\":" << planted_slope << ",\"levels\":{";
  bool first = true;
  for (const auto& [level, e] : levels) {
    s << (first ? "" : ",") << '"' << level << "\":{\"height_m\":" << e.height_m << ",\"slope\":" << e.slope
      << ",\"vs_cpu_float_m\":" << e.vs_cpu_float_m << '}';
    first = false;
  }
  s << "}}";
  return s.str();
}

}  // namespace planet::world
