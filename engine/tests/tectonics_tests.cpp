#include "planet/tectonics.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <numbers>
#include <source_location>
#include <stdexcept>
#include <string_view>

namespace {
using namespace planet::tectonics;
int failures = 0;

void check(bool condition, std::string_view description,
           const std::source_location location = std::source_location::current()) {
  if (!condition) {
    std::cerr << location.file_name() << ':' << location.line() << ": " << description << '\n';
    ++failures;
  }
}

double dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec3 cross(const Vec3& a, const Vec3& b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
Vec3 normalize(const Vec3& v) {
  const double n = std::sqrt(dot(v, v));
  return {v[0] / n, v[1] / n, v[2] / n};
}

void validation() {
  check(!validate(Recipe{}), "default recipe is valid");
  Recipe r;
  r.cells = 10;
  check(validate(r).has_value(), "too few cells rejected");
  r = Recipe{};
  r.plates = 1;
  check(validate(r).has_value(), "one plate rejected");
  r = Recipe{};
  r.dt_myr = 0.0;
  check(validate(r).has_value(), "zero timestep rejected");
  r = Recipe{};
  r.continental_fraction = std::nan("");
  check(validate(r).has_value(), "NaN continental fraction rejected");
  r = Recipe{};
  r.cells = 2000;
  const Grid g(1000);
  bool threw = false;
  try { (void)initialize(r, g); } catch (const std::invalid_argument&) { threw = true; }
  check(threw, "grid/recipe size mismatch throws");
}

void rotation() {
  const Vec3 x{1.0, 0.0, 0.0}, z{0.0, 0.0, 1.0};
  const Vec3 y = rotate(x, z, std::numbers::pi / 2);
  check(std::abs(y[0]) < 1e-12 && std::abs(y[1] - 1.0) < 1e-12 && std::abs(y[2]) < 1e-12, "quarter turn about z maps x to y");
  const Vec3 v{0.3, -0.5, 0.812403840463596};
  const Vec3 w = rotate(v, Vec3{0.0, 0.6, 0.8}, 1.234);
  check(std::abs(dot(w, w) - dot(v, v)) < 1e-12, "rotation preserves length");
}

void grid_nearest_matches_brute_force() {
  const Grid g(5000);
  check(g.size() == 5000, "grid size");
  for (unsigned i = 0; i < g.size(); ++i) {
    const auto& p = g.point(i);
    if (std::abs(dot(p, p) - 1.0) > 1e-12) { check(false, "grid point not unit length"); break; }
  }
  // Deterministic pseudo-random probe directions.
  std::uint64_t s = 12345;
  auto rnd = [&] { s = s * 6364136223846793005ull + 1442695040888963407ull; return static_cast<double>(s >> 11) * 0x1.0p-53; };
  unsigned mismatches = 0;
  for (int k = 0; k < 3000; ++k) {
    const double z = 2.0 * rnd() - 1.0, a = 2.0 * std::numbers::pi * rnd();
    const double r = std::sqrt(1.0 - z * z);
    const Vec3 d{r * std::cos(a), r * std::sin(a), z};
    const unsigned fast = g.nearest(d);
    double best = -2.0;
    for (unsigned j = 0; j < g.size(); ++j) best = std::max(best, dot(d, g.point(j)));
    if (dot(d, g.point(fast)) < best - 1e-15) ++mismatches;
  }
  check(mismatches == 0, "bucket nearest equals brute-force nearest");
  // Neighbours are distinct, exclude self, and lie within about two grid spacings.
  for (unsigned i = 0; i < g.size(); i += 97) {
    const auto& n = g.neighbors(i);
    for (unsigned k = 0; k < 6; ++k) {
      check(n[k] != i, "neighbour is not self");
      check(std::acos(std::clamp(dot(g.point(i), g.point(n[k])), -1.0, 1.0)) < 2.0 * g.spacing_rad(), "neighbour is close");
    }
  }
}

Recipe small() {
  Recipe r;
  r.cells = 20000;
  r.plates = 12;
  r.duration_myr = 400.0;
  return r;
}

void determinism() {
  const Recipe r = small();
  const Grid g(r.cells);
  const World a = run(r, g), b = run(r, g);
  check(fingerprint(a) == fingerprint(b), "same seed gives identical world");
  Recipe other = r;
  other.seed = r.seed + 1;
  check(fingerprint(run(other, g)) != fingerprint(a), "different seed gives a different world");
}

void plausible_history() {
  const Recipe r = small();
  const Grid g(r.cells);
  const World w = run(r, g);
  check(std::abs(w.time_myr - r.duration_myr) < 1e-9, "history reaches its duration");
  check(w.stats.steps == 80, "one step per dt");
  unsigned live = 0;
  for (const auto& p : w.plates) live += p.alive;
  check(live >= 2, "at least two live plates remain");
  bool plates_ok = true;
  for (const auto& c : w.cells) plates_ok = plates_ok && c.plate < w.plates.size() && w.plates[c.plate].alive;
  check(plates_ok, "every cell belongs to a live plate");
  check(w.stats.continental_fraction > 0.12 && w.stats.continental_fraction < 0.55, "continental share stays plausible");

  double min_age = 1e9, max_e = -1e9, min_e = 1e9;
  unsigned ridge = 0, ocean = 0, ridge_young = 0, ocean_young = 0;
  for (const auto& c : w.cells) {
    max_e = std::max(max_e, c.elevation_m);
    min_e = std::min(min_e, c.elevation_m);
    if (c.crust != Crust::oceanic) continue;
    min_age = std::min(min_age, c.age_myr);
    ++ocean;
    ocean_young += c.age_myr < 20.0;
    if (c.boundary == Boundary::divergent) { ++ridge; ridge_young += c.age_myr < 20.0; }
  }
  check(min_age <= r.dt_myr, "spreading ridges are making new crust");
  check(ridge > 0 && ocean > 0 &&
            static_cast<double>(ridge_young) / ridge > 3.0 * static_cast<double>(ocean_young) / ocean,
        "crust under 20 Myr is concentrated at divergent boundaries");
  check(max_e > 1000.0, "collisions or arcs raise mountains above 1 km");
  check(min_e < -6000.0, "old ocean or trenches go below 6 km depth");
  check(w.stats.rifts > 0, "at least one plate rifted");
}

void age_depth_relation() {
  // A freshly initialised world has no orogeny, so open-ocean depth is the age-depth curve.
  const Recipe r = small();
  const Grid g(r.cells);
  const World w = initialize(r, g);
  for (const auto& c : w.cells) {
    if (c.crust != Crust::oceanic || c.trench) continue;
    const double t = c.age_myr;
    const double d = t < 70.0 ? 2500.0 + 350.0 * std::sqrt(t) : 6400.0 - 3200.0 * std::exp(-t / 62.8);
    if (std::abs(-c.elevation_m - d) > 1e-6) { check(false, "ocean depth follows Parsons & Sclater"); return; }
  }
}

void surface_sampling() {
  // The baked surface must be deterministic, keep the continental share, and be continuous:
  // no stair-steps or cliffs at cell edges when sampled far below the grid spacing.
  const Recipe r = small();
  const Grid g(r.cells);
  const World w = run(r, g);
  const SurfaceField f = bake_surface(w, g);
  const SurfaceField f2 = bake_surface(w, g);
  check(f.land == f2.land && f.land_m == f2.land_m && f.sea_m == f2.sea_m, "surface bake is deterministic");

  std::uint64_t s = 99;
  auto uni = [&] { s = s * 6364136223846793005ull + 1442695040888963407ull; return double(s >> 11) * 0x1.0p-53; };
  int land = 0;
  const int probes = 4000;
  // Largest jump between neighbouring samples along short walks, at two step sizes. On a
  // continuous surface the jump shrinks with the step; a stair-step or seam would not.
  auto worst_jump = [&](const Vec3& p, double step) {
    const Vec3 t = normalize(cross(p, std::abs(p[2]) < 0.9 ? Vec3{0, 0, 1} : Vec3{1, 0, 0}));
    double prev = sample_surface(f, g, p, 5), worst = 0.0;
    for (int k = 1; k <= 64; ++k) {
      const double d = step * k;
      const double v = sample_surface(f, g, normalize(Vec3{p[0] + t[0] * d, p[1] + t[1] * d, p[2] + t[2] * d}), 5);
      worst = std::max(worst, std::abs(v - prev));
      prev = v;
    }
    return worst;
  };
  double coarse = 0.0, fine = 0.0;
  for (int i = 0; i < probes; ++i) {
    const double z = 2.0 * uni() - 1.0, a = 2.0 * std::numbers::pi * uni(), rr = std::sqrt(1.0 - z * z);
    const Vec3 p{rr * std::cos(a), rr * std::sin(a), z};
    if (sample_surface(f, g, p, 5) > 0.0) ++land;
    if (i < 400) {
      coarse = std::max(coarse, worst_jump(p, g.spacing_rad() / 64.0));
      fine = std::max(fine, worst_jump(p, g.spacing_rad() / 1024.0));
    }
  }
  check(sample_surface(f, g, Vec3{0, 0, 1}, 5) == sample_surface(f2, g, Vec3{0, 0, 1}, 5), "sampling is deterministic");
  const double share = double(land) / probes;
  check(std::abs(share - w.stats.continental_fraction) < 0.1, "sampled land share tracks continental crust");
  check(coarse < 1000.0, "no kilometre cliffs between samples 1/64 of a cell apart");
  check(fine < coarse / 6.0, "jumps shrink with step size: the surface has no stair-steps or seams");
  std::cout << "  surface: land share " << share << " vs crust " << w.stats.continental_fraction
            << ", worst jump " << coarse << " m at 1/64 cell, " << fine << " m at 1/1024 cell\n";
}
}  // namespace

int main() {
  validation();
  rotation();
  grid_nearest_matches_brute_force();
  determinism();
  plausible_history();
  age_depth_relation();
  surface_sampling();
  if (failures) std::cerr << failures << " tectonics check(s) failed\n";
  else std::cout << "tectonics: all checks passed\n";
  return failures ? 1 : 0;
}
