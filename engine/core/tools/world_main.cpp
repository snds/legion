// planet-world: bake a layered World Engine master from a tectonic history, then fly a
// camera from orbit to the ground over it, recording frames and a pop score.
#include "planet/tectonics.hpp"
#include "planet/world_master.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace planet;
using tectonics::Vec3;

namespace {
constexpr double pi = std::numbers::pi;
using RGB = std::array<double, 3>;

Vec3 add(Vec3 a, Vec3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
Vec3 mul(Vec3 a, double s) { return {a[0] * s, a[1] * s, a[2] * s}; }
double dot(Vec3 a, Vec3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec3 cross(Vec3 a, Vec3 b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
Vec3 norm(Vec3 a) { return mul(a, 1.0 / std::sqrt(dot(a, a))); }
RGB mix(RGB a, RGB b, double t) { t = std::clamp(t, 0.0, 1.0); return {a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t}; }

// Neutral debug palette: it shows layers and relief, it is not the art direction.
RGB land_colour(double h, const world::LayerSample& s) {
  RGB c = mix({0.30, 0.36, 0.20}, {0.47, 0.42, 0.30}, h / 1500.0);
  c = mix(c, {0.58, 0.55, 0.50}, (h - 1500.0) / 1500.0);
  c = mix(c, {0.60, 0.52, 0.36}, std::min(1.0, s.cover_m / 40.0) * 0.35);  // Alluvial plains.
  return c;
}
RGB water_colour(double depth) {
  return mix(mix({0.16, 0.42, 0.48}, {0.04, 0.16, 0.32}, depth / 200.0), {0.02, 0.06, 0.16}, (depth - 200.0) / 4000.0);
}

void write_ppm(const std::filesystem::path& p, unsigned w, unsigned h, const std::vector<RGB>& px) {
  std::ofstream out(p, std::ios::binary);
  out << "P6\n" << w << ' ' << h << "\n255\n";
  for (const auto& c : px)
    for (double v : c) out.put(static_cast<char>(std::clamp(std::pow(std::clamp(v, 0.0, 1.0), 1.0 / 2.2) * 255.0 + 0.5, 0.0, 255.0)));
}

bool arg(int& i, int argc, char** argv, const char* name, std::string& value) {
  if (std::string(argv[i]) != name || i + 1 >= argc) return false;
  value = argv[++i];
  return true;
}

Vec3 latlon(double lat_deg, double lon_deg) {
  const double la = lat_deg * pi / 180.0, lo = lon_deg * pi / 180.0;
  return {std::cos(la) * std::cos(lo), std::cos(la) * std::sin(lo), std::sin(la)};
}

// Nadir camera at altitude above `ground`, looking straight down, 60 degree field of view.
struct Camera {
  Vec3 pos, fwd, right, up;
  double focal_px;
  unsigned size;
};
Camera nadir(Vec3 ground, double radius_m, double altitude_m, unsigned size) {
  Camera c;
  c.pos = mul(ground, radius_m + altitude_m);
  c.fwd = mul(ground, -1.0);
  const Vec3 north{0, 0, 1};
  c.right = norm(cross(c.fwd, std::abs(ground[2]) > 0.99 ? Vec3{1, 0, 0} : north));
  c.up = cross(c.right, c.fwd);
  c.size = size;
  c.focal_px = 0.5 * size / std::tan(pi / 6.0);
  return c;
}
// Ground direction and distance for a pixel, or false if the ray misses the planet.
bool hit(const Camera& c, double radius_m, double px, double py, Vec3& ground, double& dist) {
  const Vec3 d = norm(add(c.fwd, add(mul(c.right, (px - 0.5 * c.size) / c.focal_px), mul(c.up, (0.5 * c.size - py) / c.focal_px))));
  const double b = dot(c.pos, d), q = dot(c.pos, c.pos) - radius_m * radius_m, disc = b * b - q;
  if (disc < 0) return false;
  dist = -b - std::sqrt(disc);
  if (dist <= 0) return false;
  ground = norm(add(c.pos, mul(d, dist)));
  return true;
}

void render(const world::Detail& detail, const Camera& cam, const world::LodParams& lod, const std::filesystem::path& out) {
  const auto& m = detail.master();
  const unsigned n = cam.size;
  std::vector<double> height(n * n, 0.0), lvl(n * n, 0.0);
  std::vector<world::LayerSample> layer(n * n);
  std::vector<char> ok(n * n, 0);
  std::vector<double> dist(n * n, 0.0);
  const unsigned threads = std::max(1u, std::thread::hardware_concurrency());
  std::vector<std::thread> pool;
  for (unsigned t = 0; t < threads; ++t)
    pool.emplace_back([&, t] {
      world::MeshSampler sampler(detail);
      for (unsigned y = t; y < n; y += threads)
        for (unsigned x = 0; x < n; ++x) {
          Vec3 g;
          double d;
          const std::size_t k = std::size_t{y} * n + x;
          if (!hit(cam, m.radius_m, x + 0.5, y + 0.5, g, d)) continue;
          ok[k] = 1;
          dist[k] = d;
          lvl[k] = world::continuous_level(m, d, lod);
          height[k] = sampler.rendered_m(g, lvl[k], lod);
          layer[k] = world::sample_master(m, g);
        }
    });
  for (auto& th : pool) th.join();
  std::vector<RGB> px(n * n, RGB{0.0, 0.0, 0.0});
  const Vec3 sun = norm({-0.6, 0.6, 0.55});  // In image space: from the upper left.
  for (unsigned y = 0; y < n; ++y)
    for (unsigned x = 0; x < n; ++x) {
      const std::size_t k = std::size_t{y} * n + x;
      if (!ok[k]) continue;
      const auto& s = layer[k];
      const double h = height[k];
      const double depth = s.water_level_m() - h;
      const bool water = s.wet > 0.0 && depth > 0.0;
      auto hh = [&](unsigned xx, unsigned yy) { const std::size_t q = std::size_t{yy} * n + xx; return ok[q] ? height[q] : h; };
      const double px_m = dist[k] / cam.focal_px;
      const double gx = (hh(std::min(n - 1, x + 1), y) - hh(x > 0 ? x - 1 : 0, y)) / (2.0 * px_m);
      const double gy = (hh(x, y > 0 ? y - 1 : 0) - hh(x, std::min(n - 1, y + 1))) / (2.0 * px_m);
      const Vec3 normal = norm({-gx, -gy, 1.0});
      const double shade = std::clamp(0.35 + 0.65 * dot(normal, sun) / sun[2], 0.0, 1.6);
      RGB c = water ? water_colour(depth) : land_colour(h, s);
      if (!water) for (auto& v : c) v *= shade;
      // Shallow water shows the shaded bed beneath it.
      if (water && depth < 30.0) c = mix(mix(land_colour(h, s), c, 0.5), c, depth / 30.0);
      px[k] = c;  // No sky here: the renderer's physically based atmosphere adds it.
    }
  write_ppm(out, n, n, px);
}

// Equirectangular previews of master layers.
void write_layer_maps(const world::Master& m, const std::filesystem::path& dir, unsigned w) {
  const unsigned h = w / 2;
  std::vector<RGB> relief(w * h), water(w * h), cover(w * h), age(w * h);
  std::vector<world::LayerSample> s(w * h);
  for (unsigned y = 0; y < h; ++y)
    for (unsigned x = 0; x < w; ++x)
      s[y * w + x] = world::sample_master(m, latlon(90.0 - (y + 0.5) * 180.0 / h, (x + 0.5) * 360.0 / w - 180.0));
  for (unsigned y = 0; y < h; ++y)
    for (unsigned x = 0; x < w; ++x) {
      const auto& v = s[y * w + x];
      const double b = v.bedrock_m;
      relief[y * w + x] = b < 0 ? mix({0.30, 0.30, 0.42}, {0.05, 0.05, 0.12}, -b / 7000.0) : mix({0.35, 0.33, 0.25}, {0.95, 0.92, 0.85}, b / 3000.0);
      const double depth = v.liquid_level_m - v.surface_m();
      water[y * w + x] = (v.wet > 0.5 && depth > 0) ? water_colour(depth) : RGB{0.12, 0.12, 0.12};
      if (v.wet > 0.5 && depth > 0 && v.liquid_level_m > m.sea_level_m + 1.0) water[y * w + x] = {0.2, 0.8, 0.9};  // Lakes.
      cover[y * w + x] = mix({0.1, 0.1, 0.1}, {0.9, 0.75, 0.45}, v.cover_m / 600.0);
      age[y * w + x] = v.continental > 0.5 ? RGB{0.55, 0.55, 0.55} : mix({0.9, 0.25, 0.1}, {0.1, 0.15, 0.6}, v.crust_age_myr / 300.0);
    }
  write_ppm(dir / "layer-bedrock.ppm", w, h, relief);
  write_ppm(dir / "layer-liquids.ppm", w, h, water);
  write_ppm(dir / "layer-cover.ppm", w, h, cover);
  write_ppm(dir / "layer-crust-age.ppm", w, h, age);
}

// Nearest coastal vertex to a requested point, so the descent always has land and sea in view.
Vec3 find_coast(const world::Master& m, Vec3 near) {
  Vec3 best = near;
  double best_d = 1e9;
  const std::int64_t step = 2 * world::lattice_q / m.res;
  for (int f = 0; f < 6; ++f)
    for (unsigned j = 1; j < m.res; ++j)
      for (unsigned i = 1; i < m.res; ++i) {
        const std::size_t k = m.index(f, i, j);
        if (m.liquid_kind[k] == 0 || m.liquid_level_m[k] != m.sea_level_m) continue;
        if (m.liquid_kind[m.index(f, i + 1, j)] != 0 && m.liquid_kind[m.index(f, i - 1, j)] != 0) continue;
        const Vec3 d = world::key_direction(world::face_key(f, -world::lattice_q + i * step, -world::lattice_q + j * step));
        const double a = std::acos(std::clamp(dot(d, near), -1.0, 1.0));
        if (a < best_d) { best_d = a; best = d; }
      }
  return best;
}

// Rendered height at fixed ground probes over the descent. A pop is one frame that carries a
// large share of the change seen across that level's whole altitude band.
double pop_score(const world::Detail& detail, Vec3 ground, const std::vector<double>& altitudes, const world::LodParams& lod) {
  const auto& m = detail.master();
  world::MeshSampler sampler(detail);
  const Vec3 e = norm(cross(ground, std::abs(ground[2]) > 0.99 ? Vec3{1, 0, 0} : Vec3{0, 0, 1}));
  const Vec3 nn = cross(e, ground);
  double worst = 0.0;
  const double levels = world::continuous_level(m, altitudes.back(), lod) - world::continuous_level(m, altitudes.front(), lod);
  const std::size_t window = std::max<std::size_t>(4, static_cast<std::size_t>(altitudes.size() / std::max(1.0, levels)));
  for (int p = 0; p < 48; ++p) {
    // Probes within the final frame's footprint, so every frame sees them.
    const double r = 0.4 * altitudes.back() / m.radius_m * std::sqrt((p + 0.5) / 48.0), a = p * 2.39996;
    const Vec3 g = norm(add(ground, add(mul(e, r * std::cos(a)), mul(nn, r * std::sin(a)))));
    std::vector<double> h;
    for (double alt : altitudes) {
      const double d = std::sqrt(alt * alt);  // Probes sit close to nadir.
      h.push_back(sampler.rendered_m(g, world::continuous_level(m, d, lod), lod));
    }
    for (std::size_t i = 1; i < h.size(); ++i) {
      const std::size_t a0 = i > window ? i - window : 1, a1 = std::min(h.size() - 1, i + window);
      double total = 0.0;
      for (std::size_t k = a0; k <= a1; ++k) total += std::abs(h[k] - h[k - 1]);
      if (total > 0.05) worst = std::max(worst, std::abs(h[i] - h[i - 1]) / total);  // Ignore sub-5 cm wobble.
    }
  }
  return worst;
}
}  // namespace

int main(int argc, char** argv) {
  tectonics::Recipe r;
  std::string out_dir = "build/world", v;
  unsigned res = 256, frames = 120, size = 256, map_width = 1024;
  double lat = 42.0, lon = -10.0, top_km = 3000.0, bottom_m = 300.0;
  try {
    for (int i = 1; i < argc; ++i) {
      if (arg(i, argc, argv, "--seed", v)) r.seed = std::stoull(v);
      else if (arg(i, argc, argv, "--cells", v)) r.cells = static_cast<unsigned>(std::stoul(v));
      else if (arg(i, argc, argv, "--plates", v)) r.plates = static_cast<unsigned>(std::stoul(v));
      else if (arg(i, argc, argv, "--duration-myr", v)) r.duration_myr = std::stod(v);
      else if (arg(i, argc, argv, "--res", v)) res = static_cast<unsigned>(std::stoul(v));
      else if (arg(i, argc, argv, "--frames", v)) frames = static_cast<unsigned>(std::stoul(v));
      else if (arg(i, argc, argv, "--size", v)) size = static_cast<unsigned>(std::stoul(v));
      else if (arg(i, argc, argv, "--map-width", v)) map_width = static_cast<unsigned>(std::stoul(v));
      else if (arg(i, argc, argv, "--lat", v)) lat = std::stod(v);
      else if (arg(i, argc, argv, "--lon", v)) lon = std::stod(v);
      else if (arg(i, argc, argv, "--top-km", v)) top_km = std::stod(v);
      else if (arg(i, argc, argv, "--bottom-m", v)) bottom_m = std::stod(v);
      else if (arg(i, argc, argv, "--out", v)) out_dir = v;
      else { std::cerr << "unknown argument " << argv[i] << '\n'; return 2; }
    }
    if (auto err = tectonics::validate(r)) { std::cerr << *err << '\n'; return 2; }
    const std::filesystem::path dir(out_dir);
    std::filesystem::create_directories(dir / "descent");
    std::filesystem::create_directories(dir / "descent-hard-switch");
    using clock = std::chrono::steady_clock;
    const auto t0 = clock::now();
    const tectonics::Grid grid(r.cells);
    const tectonics::World w = tectonics::run(r, grid);
    const tectonics::SurfaceField field = tectonics::bake_surface(w, grid);
    const auto t1 = clock::now();
    world::MasterRecipe mr;
    mr.res = res;
    const world::Master master = world::bake_master(w, grid, field, mr);
    const auto t2 = clock::now();
    world::write_master(master, dir / "planet.lwm");
    const auto tr0 = clock::now();
    const world::Master reread = world::read_master(dir / "planet.lwm");
    const double read_ms = std::chrono::duration<double, std::milli>(clock::now() - tr0).count();
    if (reread.bedrock_m != master.bedrock_m || reread.liquid_level_m != master.liquid_level_m) throw std::runtime_error("master did not round-trip");
    write_layer_maps(master, dir, map_width);
    const world::Detail detail(master, grid, field);

    // Put the camera's ground point exactly on the detailed shoreline: bisect from the coastal
    // water vertex towards nearby land at a fine level.
    Vec3 ground = find_coast(master, latlon(lat, lon));
    {
      const double texel = (pi / 2.0) / res;
      const Vec3 e = norm(cross(ground, std::abs(ground[2]) > 0.99 ? Vec3{1, 0, 0} : Vec3{0, 0, 1})), nn = cross(e, ground);
      for (int k = 0; k < 64; ++k) {
        const double a = k * 2.0 * pi / 64.0;
        const Vec3 land = norm(add(ground, mul(add(mul(e, std::cos(a)), mul(nn, std::sin(a))), 1.5 * texel)));
        if (detail.surface_m(land, 14) <= 5.0 || detail.surface_m(ground, 14) >= 0.0) continue;
        Vec3 lo = ground, hi = land;
        for (int it = 0; it < 40; ++it) {
          const Vec3 mid = norm(add(lo, hi));
          (detail.surface_m(mid, 14) < 0.0 ? lo : hi) = mid;
        }
        ground = lo;
        break;
      }
    }
    std::vector<double> alts;
    for (unsigned f = 0; f < frames; ++f) alts.push_back(top_km * 1000.0 * std::pow(bottom_m / (top_km * 1000.0), f / std::max(1.0, frames - 1.0)));
    world::LodParams lod;
    lod.viewport_px = size;
    world::LodParams hard = lod;
    hard.morph = false;
    const auto t3 = clock::now();
    for (unsigned f = 0; f < frames; ++f) {
      std::ostringstream name;
      name << "frame-" << std::setw(3) << std::setfill('0') << f << ".ppm";
      render(detail, nadir(ground, master.radius_m, alts[f], size), lod, dir / "descent" / name.str());
      render(detail, nadir(ground, master.radius_m, alts[f], size), hard, dir / "descent-hard-switch" / name.str());
    }
    const auto t4 = clock::now();
    std::vector<double> dense;
    for (unsigned f = 0; f < 600; ++f) dense.push_back(top_km * 1000.0 * std::pow(bottom_m / (top_km * 1000.0), f / 599.0));
    const double pop_morph = pop_score(detail, ground, dense, lod), pop_hard = pop_score(detail, ground, dense, hard);
    std::size_t wet = 0, lakes = 0;
    for (std::size_t k = 0; k < master.liquid_kind.size(); ++k) {
      if (master.liquid_kind[k]) ++wet;
      if (master.liquid_kind[k] && master.liquid_level_m[k] > master.sea_level_m + 1.0) ++lakes;
    }
    const double ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); }(t1, t2);
    std::ofstream s(dir / "summary.json");
    s << "{\n  \"format\": \"" << master.format << "\",\n  \"seed\": " << r.seed << ",\n  \"res\": " << res
      << ",\n  \"vertex_km\": " << master.radius_m * (pi / 2) / res / 1000.0 << ",\n  \"base_octaves\": " << master.base_octaves
      << ",\n  \"master_read_ms\": " << read_ms << ",\n  \"master_bytes\": " << std::filesystem::file_size(dir / "planet.lwm") << ",\n  \"wet_fraction\": "
      << double(wet) / master.liquid_kind.size() << ",\n  \"lake_fraction\": " << double(lakes) / master.liquid_kind.size()
      << ",\n  \"coast_lat\": " << std::asin(ground[2]) * 180 / pi << ",\n  \"coast_lon\": " << std::atan2(ground[1], ground[0]) * 180 / pi
      << ",\n  \"history_ms\": " << std::chrono::duration<double, std::milli>(t1 - t0).count() << ",\n  \"master_bake_ms\": " << ms
      << ",\n  \"render_ms_per_frame\": " << std::chrono::duration<double, std::milli>(t4 - t3).count() / (2.0 * frames)
      << ",\n  \"pop_score_morph\": " << pop_morph << ",\n  \"pop_score_hard_switch\": " << pop_hard << "\n}\n";
    std::cout << "planet-world: master " << res << " in " << ms << " ms, pop morph " << pop_morph << " vs hard " << pop_hard
              << ", wrote " << dir.string() << '\n';
  } catch (const std::exception& e) {
    std::cerr << "planet-world: " << e.what() << '\n';
    return 1;
  }
  return 0;
}
