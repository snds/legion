#include "planet/tectonics.hpp"

#include <algorithm>
#include <cmath>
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
}  // namespace

int main() {
  validation();
  rotation();
  grid_nearest_matches_brute_force();
  determinism();
  plausible_history();
  age_depth_relation();
  if (failures) std::cerr << failures << " tectonics check(s) failed\n";
  else std::cout << "tectonics: all checks passed\n";
  return failures ? 1 : 0;
}
