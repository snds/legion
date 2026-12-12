// planet-tectonics: run a World Engine W0 tectonic history and write debug globes.
//
//   planet-tectonics --seed 1847 --cells 40000 --plates 14 --duration-myr 1000
//                    --out build/tectonics --width 1024 --frames 10
//
// Writes equirectangular PPM images (elevation, plates with boundaries, crust age),
// optional elevation frames through time, and summary.json with timing and stats.

#include "planet/tectonics.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numbers>
#include <string>
#include <vector>

namespace {
using namespace planet::tectonics;
using RGB = std::array<unsigned char, 3>;
constexpr double pi = std::numbers::pi_v<double>;

RGB lerp(RGB a, RGB b, double t) {
  t = std::clamp(t, 0.0, 1.0);
  RGB o{};
  for (int k = 0; k < 3; ++k) o[k] = static_cast<unsigned char>(std::lround(a[k] + (b[k] - a[k]) * t));
  return o;
}

RGB ramp(const std::vector<std::pair<double, RGB>>& stops, double x) {
  if (x <= stops.front().first) return stops.front().second;
  for (std::size_t i = 1; i < stops.size(); ++i)
    if (x <= stops[i].first)
      return lerp(stops[i - 1].second, stops[i].second, (x - stops[i - 1].first) / (stops[i].first - stops[i - 1].first));
  return stops.back().second;
}

RGB elevation_colour(double e) {
  static const std::vector<std::pair<double, RGB>> stops{
      {-9000, {6, 14, 40}},   {-6000, {12, 34, 78}},  {-4000, {24, 64, 120}}, {-2000, {44, 104, 160}},
      {-200, {92, 156, 196}}, {0, {120, 180, 205}},   {1, {82, 124, 70}},     {500, {120, 148, 84}},
      {1500, {168, 150, 104}}, {3000, {136, 108, 84}}, {4500, {180, 170, 160}}, {6000, {245, 245, 245}}};
  return ramp(stops, e);
}

RGB age_colour(const Cell& c) {
  if (c.crust == Crust::continental) return {150, 150, 150};
  static const std::vector<std::pair<double, RGB>> stops{
      {0, {220, 50, 40}}, {30, {235, 160, 40}}, {70, {200, 220, 70}}, {120, {60, 170, 140}}, {200, {40, 70, 170}}};
  return ramp(stops, c.age_myr);
}

RGB plate_colour(unsigned plate, const Cell& c) {
  if (c.boundary == Boundary::convergent) return {200, 30, 30};
  if (c.boundary == Boundary::divergent) return {20, 200, 230};
  if (c.boundary == Boundary::transform) return {240, 210, 30};
  std::uint32_t h = plate * 2654435761u;
  RGB base{static_cast<unsigned char>(80 + (h & 0x7F)), static_cast<unsigned char>(80 + ((h >> 8) & 0x7F)),
           static_cast<unsigned char>(80 + ((h >> 16) & 0x7F))};
  return c.crust == Crust::continental ? lerp(base, {255, 255, 255}, 0.35) : lerp(base, {0, 0, 0}, 0.25);
}

// Smooth elevation globe: interpolated field plus simple hillshade from its gradient.
void write_smooth_elevation(const std::filesystem::path& path, const World& w, const Grid& g, unsigned width,
                            const SurfaceField& field, unsigned octaves, double lat0 = pi / 2, double lat1 = -pi / 2,
                            double lon0 = -pi, double lon1 = pi) {
  const unsigned height = width / 2;
  std::vector<double> e(static_cast<std::size_t>(width) * height);
  auto dir = [&](double x, double y) {
    const double lat = lat0 + (y + 0.5) / height * (lat1 - lat0), lon = lon0 + (x + 0.5) / width * (lon1 - lon0);
    return Vec3{std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)};
  };
  for (unsigned y = 0; y < height; ++y)
    for (unsigned x = 0; x < width; ++x) e[static_cast<std::size_t>(y) * width + x] = sample_surface(field, g, dir(x, y), octaves);
  std::ofstream out(path, std::ios::binary);
  out << "P6\n" << width << ' ' << height << "\n255\n";
  const double px_m = std::abs(lon1 - lon0) * w.recipe.radius_m / width;
  const double py_m = std::abs(lat1 - lat0) * w.recipe.radius_m / height;
  for (unsigned y = 0; y < height; ++y) {
    const double coslat = std::max(0.05, std::cos(lat0 + (y + 0.5) / height * (lat1 - lat0)));
    for (unsigned x = 0; x < width; ++x) {
      const double h = e[static_cast<std::size_t>(y) * width + x];
      const double hx = e[static_cast<std::size_t>(y) * width + (x + 1) % width] - e[static_cast<std::size_t>(y) * width + (x + width - 1) % width];
      const double hy = e[static_cast<std::size_t>(std::min(height - 1, y + 1)) * width + x] - e[static_cast<std::size_t>(y > 0 ? y - 1 : 0) * width + x];
      // Light from the north-west; land relief exaggerated 20x so 110 km cells still read.
      const double k = h > 0.0 ? 20.0 : 4.0;
      const double shade = std::clamp(1.0 + k * (-hx / (2.0 * px_m * coslat) + hy / (2.0 * py_m)) * 0.5, 0.55, 1.35);
      RGB c = elevation_colour(h);
      for (auto& ch : c) ch = static_cast<unsigned char>(std::clamp(ch * shade, 0.0, 255.0));
      out.write(reinterpret_cast<const char*>(c.data()), 3);
    }
  }
}

template <class Colour>
void write_ppm(const std::filesystem::path& path, const World& w, const Grid& g, unsigned width, Colour colour,
               double lat0 = pi / 2, double lat1 = -pi / 2, double lon0 = -pi, double lon1 = pi) {
  const unsigned height = width / 2;
  std::ofstream out(path, std::ios::binary);
  out << "P6\n" << width << ' ' << height << "\n255\n";
  for (unsigned y = 0; y < height; ++y) {
    const double lat = lat0 + (y + 0.5) / height * (lat1 - lat0);
    for (unsigned x = 0; x < width; ++x) {
      const double lon = lon0 + (x + 0.5) / width * (lon1 - lon0);
      const Vec3 d{std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)};
      const unsigned i = g.nearest(d);
      const RGB c = colour(i, w.cells[i]);
      out.write(reinterpret_cast<const char*>(c.data()), 3);
    }
  }
}

bool arg(int& i, int argc, char** argv, const char* name, std::string& value) {
  if (std::string(argv[i]) != name || i + 1 >= argc) return false;
  value = argv[++i];
  return true;
}
}  // namespace

int main(int argc, char** argv) {
  Recipe r;
  std::string out_dir = "tectonics-out", v;
  unsigned width = 1024, frames = 0;
  bool zoom = false;
  double zoom_lat = 0.0, zoom_lon = 0.0;
  try {
    for (int i = 1; i < argc; ++i) {
      if (arg(i, argc, argv, "--seed", v)) r.seed = std::stoull(v);
      else if (arg(i, argc, argv, "--cells", v)) r.cells = static_cast<unsigned>(std::stoul(v));
      else if (arg(i, argc, argv, "--plates", v)) r.plates = static_cast<unsigned>(std::stoul(v));
      else if (arg(i, argc, argv, "--continental-fraction", v)) r.continental_fraction = std::stod(v);
      else if (arg(i, argc, argv, "--duration-myr", v)) r.duration_myr = std::stod(v);
      else if (arg(i, argc, argv, "--dt-myr", v)) r.dt_myr = std::stod(v);
      else if (arg(i, argc, argv, "--speed-cm-yr", v)) r.mean_plate_speed_cm_per_yr = std::stod(v);
      else if (arg(i, argc, argv, "--out", v)) out_dir = v;
      else if (arg(i, argc, argv, "--width", v)) width = static_cast<unsigned>(std::stoul(v));
      else if (arg(i, argc, argv, "--frames", v)) frames = static_cast<unsigned>(std::stoul(v));
      else if (arg(i, argc, argv, "--zoom-lat", v)) { zoom = true; zoom_lat = std::stod(v); }
      else if (arg(i, argc, argv, "--zoom-lon", v)) { zoom = true; zoom_lon = std::stod(v); }
      else { std::cerr << "planet-tectonics: unknown or incomplete argument " << argv[i] << '\n'; return 2; }
    }
  } catch (const std::exception&) {
    std::cerr << "planet-tectonics: bad number\n";
    return 2;
  }
  if (auto e = validate(r)) { std::cerr << "planet-tectonics: " << *e << '\n'; return 2; }
  if (width < 16 || width > 8192) { std::cerr << "planet-tectonics: width must be 16..8192\n"; return 2; }
  std::filesystem::create_directories(out_dir);

  const auto t0 = std::chrono::steady_clock::now();
  const Grid grid(r.cells);
  const auto t1 = std::chrono::steady_clock::now();
  World w = initialize(r, grid);
  auto elevation = [](unsigned, const Cell& c) { return elevation_colour(c.elevation_m); };
  const double frame_every = frames > 0 ? r.duration_myr / frames : 0.0;
  unsigned frame = 0;
  if (frames > 0) write_ppm(std::filesystem::path(out_dir) / "frame-000.ppm", w, grid, width / 2, elevation);
  while (w.time_myr + 1e-9 < r.duration_myr) {
    step(w, grid);
    if (frames > 0 && w.time_myr + 1e-9 >= (frame + 1) * frame_every) {
      ++frame;
      char name[32];
      std::snprintf(name, sizeof name, "frame-%03u.ppm", frame);
      write_ppm(std::filesystem::path(out_dir) / name, w, grid, width / 2, elevation);
    }
  }
  const auto t2 = std::chrono::steady_clock::now();
  write_ppm(std::filesystem::path(out_dir) / "elevation-cells.ppm", w, grid, width, elevation);
  const SurfaceField field = bake_surface(w, grid);
  write_smooth_elevation(std::filesystem::path(out_dir) / "elevation.ppm", w, grid, width, field, 6);
  write_smooth_elevation(std::filesystem::path(out_dir) / "elevation-smooth-only.ppm", w, grid, width, field, 0);
  // Close-ups: a 20 x 10 degree window at 1024 px (about 2 km per pixel), cells vs baked surface.
  if (zoom) {
    const double la = zoom_lat * pi / 180.0, lo = zoom_lon * pi / 180.0, hw = 10.0 * pi / 180.0, hh = 5.0 * pi / 180.0;
    write_ppm(std::filesystem::path(out_dir) / "zoom-cells.ppm", w, grid, 1024, elevation, la + hh, la - hh, lo - hw, lo + hw);
    write_smooth_elevation(std::filesystem::path(out_dir) / "zoom-baked.ppm", w, grid, 1024, field, 9, la + hh, la - hh, lo - hw, lo + hw);
    write_smooth_elevation(std::filesystem::path(out_dir) / "zoom-smooth-only.ppm", w, grid, 1024, field, 0, la + hh, la - hh, lo - hw, lo + hw);
  }
  write_ppm(std::filesystem::path(out_dir) / "plates.ppm", w, grid, width,
            [](unsigned, const Cell& c) { return plate_colour(c.plate, c); });
  write_ppm(std::filesystem::path(out_dir) / "age.ppm", w, grid, width, [](unsigned, const Cell& c) { return age_colour(c); });

  double max_e = -1e9, min_e = 1e9, max_age = 0;
  for (const auto& c : w.cells) {
    max_e = std::max(max_e, c.elevation_m);
    min_e = std::min(min_e, c.elevation_m);
    if (c.crust == Crust::oceanic) max_age = std::max(max_age, c.age_myr);
  }
  auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
  std::ofstream json(std::filesystem::path(out_dir) / "summary.json");
  json << "{\n  \"model\": \"" << model_version << "\",\n  \"seed\": " << r.seed << ",\n  \"cells\": " << r.cells
       << ",\n  \"time_myr\": " << w.time_myr << ",\n  \"steps\": " << w.stats.steps << ",\n  \"rifts\": " << w.stats.rifts
       << ",\n  \"sutures\": " << w.stats.sutures << ",\n  \"terranes\": " << w.stats.terranes << ",\n  \"initiations\": " << w.stats.initiations << ",\n  \"reorganizations\": " << w.stats.reorganizations << ",\n  \"live_plates\": " << w.stats.live_plates
       << ",\n  \"continental_fraction\": " << w.stats.continental_fraction << ",\n  \"max_elevation_m\": " << max_e
       << ",\n  \"min_elevation_m\": " << min_e << ",\n  \"max_oceanic_age_myr\": " << max_age
       << ",\n  \"grid_ms\": " << ms(t0, t1) << ",\n  \"history_ms\": " << ms(t1, t2) << ",\n  \"fingerprint\": \""
       << std::hex << fingerprint(w) << std::dec << "\"\n}\n";
  std::cout << "planet-tectonics: " << w.stats.steps << " steps in " << ms(t1, t2) << " ms, grid " << ms(t0, t1)
            << " ms, wrote " << out_dir << '\n';
  return 0;
}
