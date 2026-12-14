// planet-erode: runs the regional erosion model (rivers, glaciers, slope collapse, rock units)
// and writes the heights, a hillshade and relief measures for comparison with real terrain.
//   planet-erode --out DIR [--size 1024] [--spacing 53] [--seed 1] [--glacial-steps 30]
//                [--ela 2200] [--gullies 1] [--window 256] [--belt 0] [--gpu-shaped 0]
//                [--lakes 1] [--erodibility 1.4e-5] [--dump-step S --dump-dir D]
//                [--refine-cells C [--refine-factor 8] [--refine-steps 100] [--belt-glacial-steps 0]]
// Outputs: height.f64 (row-major doubles), ice.f64, hillshade.pgm, stats.json.
#include "planet/erosion.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

using namespace planet::erosion;

namespace {
void write_doubles(const std::filesystem::path& path, const std::vector<double>& v) {
  std::ofstream f(path, std::ios::binary);
  f.write(reinterpret_cast<const char*>(v.data()), static_cast<std::streamsize>(v.size() * sizeof(double)));
}
// Hillshade with the light from the north-west, 35 degrees up (as the DEM comparisons).
void write_hillshade(const std::filesystem::path& path, const std::vector<double>& z, int n, double dx) {
  std::ofstream f(path, std::ios::binary);
  f << "P5\n" << n << ' ' << n << "\n255\n";
  const double lx = -0.6, ly = 0.5, lz = 0.35, ll = std::sqrt(lx * lx + ly * ly + lz * lz);
  for (int y = 0; y < n; ++y)
    for (int x = 0; x < n; ++x) {
      const int xm = std::max(x - 1, 0), xp = std::min(x + 1, n - 1), ym = std::max(y - 1, 0), yp = std::min(y + 1, n - 1);
      const double gx = (z[y * n + xp] - z[y * n + xm]) / ((xp - xm) * dx), gy = (z[yp * n + x] - z[ym * n + x]) / ((yp - ym) * dx);
      const double nl = std::sqrt(gx * gx + gy * gy + 1);
      const double v = std::clamp((-gx * lx - gy * ly + lz) / (nl * ll), 0.0, 1.0);
      f.put(static_cast<char>(static_cast<unsigned char>(std::clamp(0.2 + 0.9 * v, 0.0, 1.0) * 230)));
    }
}
}  // namespace

int main(int argc, char** argv) {
  std::filesystem::path out = "erode";
  Params p;
  p.size = 1024;
  int gullies = -1;  // -1: on for a single region, off when refining (the refine levels grow their own).
  double fill_slope = 0.0;  // >0: filled floors fall this gradient (m/m) at every level.
  int window = 256;
  int dump_step = -2;
  int refine_cells = 0, refine_factor = 8, refine_steps = 100, belt_glacial = 0, refine2_steps = 0;
  double refine2_diffusivity = 0.01;
  int belt_ice_coarsen = 1;
  std::filesystem::path dump_dir;
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string k = argv[i], v = argv[i + 1];
    if (k == "--out") out = v;
    else if (k == "--size") p.size = std::stoi(v);
    else if (k == "--spacing") p.spacing_m = std::stod(v);
    else if (k == "--seed") p.seed = static_cast<std::uint32_t>(std::stoul(v));
    else if (k == "--glacial-steps") p.glacial_steps = std::stoi(v);
    else if (k == "--trunk-ice") p.trunk_ice_m = std::stod(v);
    else if (k == "--fluvial-steps") p.fluvial_steps = std::stoi(v);
    else if (k == "--ela") p.ela_m = std::stod(v);
    else if (k == "--belt") p.belt_width_m = std::stod(v);
    else if (k == "--uplift") p.uplift_m_per_yr = std::stod(v);
    else if (k == "--gullies") gullies = v != "0";
    else if (k == "--fill-slope") fill_slope = std::stod(v);
    else if (k == "--window") window = std::stoi(v);
    else if (k == "--gpu-shaped") p.gpu_shaped = v != "0";
    else if (k == "--lakes") p.glacial_lakes = v != "0";
    else if (k == "--erodibility") p.erodibility = std::stod(v);
    else if (k == "--overdeepening") p.overdeepening_m = std::stod(v);
    else if (k == "--diffusivity") p.diffusivity_m2_per_yr = std::stod(v);
    else if (k == "--critical") p.critical_slope_deg = std::stod(v);
    else if (k == "--lithology") p.lithology = std::stod(v);
    else if (k == "--joints") p.joints = std::stod(v);
    else if (k == "--glacial-dt") p.glacial_dt_yr = std::stod(v);
    else if (k == "--glacial-erodibility") p.glacial_erodibility = std::stod(v);
    else if (k == "--refine-cells") refine_cells = std::stoi(v);
    else if (k == "--refine-factor") refine_factor = std::stoi(v);
    else if (k == "--refine-steps") refine_steps = std::stoi(v);
    else if (k == "--belt-glacial-steps") belt_glacial = std::stoi(v);
    else if (k == "--belt-ice-coarsen") belt_ice_coarsen = std::stoi(v);
    else if (k == "--refine2-steps") refine2_steps = std::stoi(v);
    else if (k == "--refine2-diffusivity") refine2_diffusivity = std::stod(v);
    else if (k == "--dump-step") dump_step = std::stoi(v);
    else if (k == "--dump-dir") dump_dir = v;
  }
  std::filesystem::create_directories(out);
  StageHook hook;
  if (dump_step >= 0 && !dump_dir.empty()) {
    // Every stage of one step, plus the fixed fields, for the GPU kernel check.
    std::filesystem::create_directories(dump_dir);
    hook = [&](int step, std::string_view stage, const std::vector<double>& v) {
      if (step == -1 || step == dump_step) write_doubles(dump_dir / (std::string(stage) + ".f64"), v);
    };
    const bool glacial = dump_step >= p.fluvial_steps;
    const double dt = glacial ? p.glacial_dt_yr : p.fluvial_dt_yr;
    std::ofstream meta(dump_dir / "meta.json");
    meta.precision(17);
    meta << "{\"size\":" << p.size << ",\"spacing_m\":" << p.spacing_m << ",\"seed\":" << p.seed << ",\"step\":" << dump_step << ",\"dt_yr\":" << dt
         << ",\"glacial\":" << (glacial ? "true" : "false") << ",\"lakes\":" << (glacial && p.glacial_lakes ? "true" : "false")
         << ",\"fill_drop_m\":" << std::max(glacial && !p.glacial_lakes ? p.floor_drop_m : p.fill_drop_m, p.fill_slope * p.spacing_m) << ",\"erodibility\":" << p.erodibility
         << ",\"area_exponent\":" << p.area_exponent << ",\"critical_slope_deg\":" << p.critical_slope_deg << ",\"diffusivity\":" << p.diffusivity_m2_per_yr
         << ",\"slope_neighbours\":" << p.slope_neighbours << ",\"ela_m\":" << p.ela_m << ",\"ice_coarsen\":" << p.ice_coarsen
         << ",\"ice_iterations\":" << (dump_step == p.fluvial_steps ? 20000 : 3000) << ",\"glacial_erodibility\":" << p.glacial_erodibility << ",\"trunk_ice_m\":" << p.trunk_ice_m << "}\n";
  }
  // Floor gradient only below belt scale: at 424 m a 0.5% fall is 2 m a cell, and the fill then
  // lifts whole basins and the belt collapses into a plateau.
  if (refine_cells <= 0) p.fill_slope = fill_slope;
  // Fracture hardness also only below belt scale: at 424 m the 120-300 m pattern
  // aliases, and the belt collapses into a plateau (seen: slope 6 deg, 81% flat).
  const double joints = p.joints;
  if (refine_cells > 0) p.joints = 0.0;
  if (gullies < 0) gullies = refine_cells > 0 ? 0 : 1;
  Result r;
  if (refine_cells > 0) {
    // Two-scale: this run's grid is the belt; then the centre square, refine_cells coarse
    // cells across, is refined refine_factor times with refine_steps river steps.
    Params belt = p;
    belt.glacial_steps = belt_glacial;
    belt.ice_coarsen = belt_ice_coarsen;
    const Result b = erode_region(belt);
    std::filesystem::create_directories(out / "belt");
    write_doubles(out / "belt" / "height.f64", b.height_m);
    write_hillshade(out / "belt" / "hillshade.pgm", b.height_m, b.size, b.spacing_m);
    std::cout << "belt: " << b.size << " cells at " << b.spacing_m << " m, " << b.fluvial_seconds + b.glacial_seconds << " s\n";
    Params region = p;
    region.fluvial_steps = refine_steps;
    region.fill_slope = fill_slope;
    region.joints = joints;
    const int x0 = (b.size - refine_cells) / 2;
    r = refine_region(b, x0, x0, refine_cells, refine_factor, region);
    // nest.txt: each level's file, cells, spacing and the centre of its cell (0, 0) in metres
    // east and south of the belt's centre (refine_region puts fine cell x's centre at coarse
    // coordinate x0 + (x + 0.5) / factor - 0.5). The Unreal spike's nest= option reads it.
    const double bx0 = -0.5 * (b.size - 1) * b.spacing_m;
    const double rx0 = bx0 + (x0 + 0.5 / refine_factor - 0.5) * b.spacing_m;
    std::ofstream nest(out / "nest.txt");
    nest.precision(10);
    nest << "belt/height.f64 " << b.size << ' ' << b.spacing_m << ' ' << bx0 << ' ' << bx0 << '\n';
    std::cout << "region: " << r.size << " cells at " << r.spacing_m << " m, " << r.fluvial_seconds << " s rivers, " << r.glacial_seconds << " s glaciers\n";
    if (refine2_steps > 0) {
      // Third level: the centre half of the region at half the spacing, rivers only.
      std::filesystem::create_directories(out / "region");
      write_doubles(out / "region" / "height.f64", r.height_m);
      write_hillshade(out / "region" / "hillshade.pgm", r.height_m, r.size, r.spacing_m);
      Params third = p;
      third.fluvial_steps = refine2_steps;
      third.fill_slope = fill_slope;
      third.joints = joints;
      third.glacial_steps = 0;
      third.initial_relief_m = 4.0;
      third.fluvial_dt_yr = 5e3;
      third.diffusivity_m2_per_yr = refine2_diffusivity;
      const int half = r.size / 2;
      r = refine_region(r, half / 2, half / 2, half, 2, third);
      nest << "region/height.f64 " << refine_cells * refine_factor << ' ' << b.spacing_m / refine_factor << ' ' << rx0 << ' ' << rx0 << '\n';
      const double tx0 = rx0 + (half / 2 + 0.5 / 2 - 0.5) * (b.spacing_m / refine_factor);
      nest << "height.f64 " << r.size << ' ' << r.spacing_m << ' ' << tx0 << ' ' << tx0 << '\n';
    } else {
      nest << "height.f64 " << r.size << ' ' << r.spacing_m << ' ' << rx0 << ' ' << rx0 << '\n';
    }
  } else {
    r = erode_region(p, hook);
  }
  const ReliefStats before = relief_stats(r.height_m, r.size, r.spacing_m, window);
  if (gullies) add_gullies(r.height_m, r.size, r.spacing_m);
  const ReliefStats st = relief_stats(r.height_m, r.size, r.spacing_m, window);
  write_doubles(out / "height.f64", r.height_m);
  write_doubles(out / "ice.f64", r.ice_m);
  write_doubles(out / "lake.f64", r.lake_m);
  write_hillshade(out / "hillshade.pgm", r.height_m, r.size, r.spacing_m);
  std::ofstream js(out / "stats.json");
  auto put = [&](const char* name, const ReliefStats& s) {
    js << '"' << name << "\":{\"relief_m\":" << s.relief_m << ",\"slope_mean_deg\":" << s.slope_mean_deg << ",\"slope_p90_deg\":" << s.slope_p90_deg
       << ",\"flat_share\":" << s.flat_share << ",\"steep_share\":" << s.steep_share << ",\"hypsometric_integral\":" << s.hypsometric_integral << '}';
  };
  js << "{\"size\":" << r.size << ",\"spacing_m\":" << r.spacing_m << ",\"seed\":" << p.seed << ",\"window\":" << window << ",\"fluvial_s\":" << r.fluvial_seconds
     << ",\"glacial_s\":" << r.glacial_seconds << ",\"gpu_shaped\":" << (p.gpu_shaped ? "true" : "false");
  const KernelCounts& kc = r.kernels;
  if (p.gpu_shaped)
    js << ",\"kernels\":{\"fill_max\":" << kc.fill_max << ",\"fill_total\":" << kc.fill_total << ",\"area_rounds_max\":" << kc.area_rounds_max
       << ",\"area_rounds_total\":" << kc.area_rounds_total << ",\"incision_rounds_max\":" << kc.incision_rounds_max
       << ",\"incision_rounds_total\":" << kc.incision_rounds_total << ",\"slope_max\":" << kc.slope_max << ",\"slope_total\":" << kc.slope_total << '}';
  js << ',';
  put("simulated", before);
  js << ',';
  put("with_gullies", st);
  js << "}\n";
  std::cout << "relief " << st.relief_m << " m, slope " << st.slope_mean_deg << " deg, flat " << st.flat_share << ", steep " << st.steep_share << ", HI "
            << st.hypsometric_integral << "; " << r.fluvial_seconds << " s rivers, " << r.glacial_seconds << " s glaciers\n";
}
