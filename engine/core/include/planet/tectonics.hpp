#pragma once

// World Engine W0: a global, time-stepped plate-tectonic history on a sphere.
//
// Method (published sources only; no third-party application code or data):
//  - Plates are rigid caps that rotate about Euler poles, and the crust is
//    resampled each step onto a fixed spherical Fibonacci grid
//    (Cortial et al., "Procedural Tectonic Planets", Eurographics 2019).
//  - Where plates overlap, the denser crust subducts. Continental crust is
//    buoyant and never subducts; between oceanic crusts, the older (colder,
//    denser) one sinks. Continent-continent overlap becomes collision uplift.
//  - Where plates separate, new oceanic crust forms with age 0 (spreading ridge).
//  - Ocean depth follows the plate-cooling age-depth relation
//    (Parsons & Sclater 1977): d = 2500 + 350 sqrt(t) m for t < 70 Myr,
//    then 6400 - 3200 exp(-t / 62.8) m.
//  - Large plates rift into two diverging plates, and all poles reorganise
//    periodically (Wilson-cycle behaviour).
//
// This is a spike: a coarse, deterministic history whose outputs (plate id,
// crust type and age, orogeny age, elevation) feed later baking stages. It is
// not a force-balanced geodynamic model.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace planet::tectonics {

inline constexpr std::string_view model_version = "plates-resample.v0";
inline constexpr unsigned max_plates = 64;

using Vec3 = std::array<double, 3>;

struct Recipe {
  std::uint64_t seed = 1847;
  unsigned cells = 40'000;
  unsigned plates = 14;
  double continental_fraction = 0.35;   // Continental crust share (Earth: ~40% incl. shelves).
  unsigned continent_seeds = 5;          // Initial landmasses before drift breaks them up.
  double dt_myr = 5.0;
  double duration_myr = 1'000.0;
  double radius_m = 6'371'000.0;
  double mean_plate_speed_cm_per_yr = 4.0;   // Earth's plates: roughly 1 to 10 cm/yr.
  double reorganization_interval_myr = 100.0;
  double rift_area_fraction = 0.12;          // Plates larger than this share of the sphere may rift.
  double rift_interval_myr = 80.0;           // Mean wait between rifts of an oversized plate.
  double foundering_age_myr = 180.0;         // Ocean floor older than this can start subducting.
  double initiation_interval_myr = 60.0;     // Mean wait between subduction initiations.
  double collision_uplift_m_per_myr = 120.0;
  double arc_uplift_m_per_myr = 40.0;
  double orogeny_decay_myr = 180.0;          // e-folding time of mountain relief (erosion proxy).
  double max_orogeny_m = 8'000.0;
};

[[nodiscard]] std::optional<std::string> validate(const Recipe& recipe);

enum class Crust : std::uint8_t { oceanic = 0, continental = 1 };
enum class Boundary : std::uint8_t { none = 0, divergent = 1, convergent = 2, transform = 3 };

struct Cell {
  std::uint16_t plate = 0;
  Crust crust = Crust::oceanic;
  Boundary boundary = Boundary::none;
  bool trench = false;          // Down-going side of a subduction zone.
  double age_myr = 0.0;         // Crust age.
  double orogeny_m = 0.0;       // Accumulated, decaying uplift from collisions and arcs.
  double orogeny_time_myr = -1; // Simulation time of the last uplift; -1 if never.
  double elevation_m = 0.0;     // Relative to sea level.
};

struct Plate {
  Vec3 omega_rad_per_myr{0.0, 0.0, 0.0};  // Angular velocity vector: Euler pole times rate.
  bool alive = true;
};

// Spherical Fibonacci grid with a latitude/longitude bucket index.
class Grid {
public:
  explicit Grid(unsigned count);
  [[nodiscard]] unsigned size() const noexcept { return static_cast<unsigned>(points_.size()); }
  [[nodiscard]] const Vec3& point(unsigned i) const { return points_.at(i); }
  // Index of the grid point nearest to a unit direction.
  [[nodiscard]] unsigned nearest(const Vec3& unit) const;
  // Up to six nearest other points, sorted nearest first.
  [[nodiscard]] const std::array<std::uint32_t, 6>& neighbors(unsigned i) const { return neighbors_.at(i); }
  [[nodiscard]] double spacing_rad() const noexcept { return spacing_; }

private:
  template <class Visit> void visit_near(const Vec3& unit, int ring, Visit&& visit) const;
  std::vector<Vec3> points_;
  std::vector<std::array<std::uint32_t, 6>> neighbors_;
  double spacing_ = 0.0;
  unsigned rows_ = 0;
  std::vector<unsigned> row_cols_;
  std::vector<unsigned> row_offset_;
  std::vector<std::vector<std::uint32_t>> buckets_;
  double row_height_ = 0.0;
};

struct Stats {
  unsigned steps = 0;
  unsigned rifts = 0;
  unsigned sutures = 0;
  unsigned terranes = 0;
  unsigned initiations = 0;
  unsigned reorganizations = 0;
  unsigned gap_cells_last_step = 0;
  unsigned subducted_cells_last_step = 0;
  unsigned live_plates = 0;
  double continental_fraction = 0.0;
};

struct World {
  Recipe recipe;
  double time_myr = 0.0;
  std::vector<Cell> cells;
  std::vector<Plate> plates;
  Stats stats;
  std::uint64_t rng_state = 0;
  std::vector<double> contact;  // Decaying continent-contact counts per plate pair (row-major).
};

[[nodiscard]] Vec3 rotate(const Vec3& v, const Vec3& unit_axis, double angle_rad) noexcept;

// Throws std::invalid_argument when validate(recipe) fails.
[[nodiscard]] World initialize(const Recipe& recipe, const Grid& grid);
void step(World& world, const Grid& grid);
// initialize, then step until duration_myr.
[[nodiscard]] World run(const Recipe& recipe, const Grid& grid);

// Recomputes boundary classes and elevation from the current crust state.
void derive_surface(World& world, const Grid& grid);

// Continuous elevation at any unit direction: barycentric interpolation over the grid's
// local triangle fan, so contours (including the coastline) are smooth lines rather than
// the stair-stepped outline of nearest-cell lookup. The sim grid is never shown directly.
[[nodiscard]] double sample_elevation(const World& world, const Grid& grid, const Vec3& unit);

// Bake-ready continuous surface. The coastline is the 0.5 contour of a smoothed land
// fraction plus seeded, domain-warped fractal detail sized to the grid spacing, so
// coasts read as natural curves at any zoom instead of the grid's outline. Elevation
// is blended separately on each side of the coast, so shelves and slopes stay smooth.
struct SurfaceField {
  std::vector<double> land;      // Smoothed continental fraction per cell, 0..1.
  std::vector<double> land_m;    // Land-side elevation per cell (filled under the sea).
  std::vector<double> sea_m;     // Sea-side elevation per cell (filled under the land).
  std::uint64_t seed = 0;
  double spacing_rad = 0.0;
};
[[nodiscard]] SurfaceField bake_surface(const World& world, const Grid& grid);
// Elevation in metres at a unit direction. `octaves` adds fractal coast and relief detail
// below the grid spacing (0 = smooth field only).
// Octaves telescope: each extra octave adds a finer band and leaves coarser ones unchanged.
[[nodiscard]] double sample_surface(const SurfaceField& field, const Grid& grid, const Vec3& unit, unsigned octaves = 5);
// Any per-cell value, interpolated with the same triangle weights as the surface.
[[nodiscard]] double sample_cells(const std::vector<double>& values, const Grid& grid, const Vec3& unit);

// FNV-1a over plate, crust and quantised elevation, for determinism checks.
[[nodiscard]] std::uint64_t fingerprint(const World& world);

}  // namespace planet::tectonics
