#pragma once
// World Engine regional erosion: a mountain region shaped by rivers, glaciers and slope
// collapse over geological time, so close-range relief has a real drainage network (branching
// valleys, glacier-cut troughs with flat floors, massifs of harder rock) instead of noise.
//
// Processes, on a square grid whose edges are base level:
// - uplift (spatially varied) raises the rock;
// - rivers: stream-power incision E = K A^m S, solved implicitly (Braun & Willett 2013) along
//   a drainage tree. Each step's receivers are chosen at random among downslope neighbours,
//   weighted by slope (Fairfield & Leymarie 1991), so channels follow no grid direction;
//   drainage area is routed to all downslope neighbours (Freeman 1991);
// - closed depressions fill with sediment, sloping gently towards their outlet;
// - hillslopes: linear diffusion, then no slope steeper than a critical angle, spread over 16
//   neighbours (8 neighbours draw octagonal cones and star-shaped pinch points);
// - rock units: hard and soft blocks (Voronoi cells, km across) plus finer noise vary the
//   erodibility and the critical slope, so harder blocks stand up as massifs;
// - glaciers: shallow-ice flow (Glen's law, n = 3, plus sliding) on a coarser grid, mass
//   balance from an equilibrium-line altitude, erosion proportional to sliding speed
//   (Humphrey & Raymond 1994). Glaciers widen and flatten the main valleys into troughs.
// Finer than the grid, add_gullies adds slope-steered gullies and rock ribs procedurally.
//
// All randomness is hashed from (seed, cell, step), and every ordering breaks ties by cell
// index, so a run is identical on every platform and thread count.
#include <cstdint>
#include <vector>

namespace planet::erosion {

struct Params {
  int size = 512;                     // Cells per side.
  double spacing_m = 53.0;            // Cell size.
  std::uint32_t seed = 1;
  // Rivers and hillslopes.
  double uplift_m_per_yr = 8e-4;
  double uplift_variation = 0.8;      // +-40% at 15 km.
  // A main range: uplift peaks along a gently winding axis through the centre (at this angle,
  // degrees from east) and falls to belt_floor of its peak over belt_width_m either side, so
  // a main divide forms and trunk valleys collect the side valleys. 0 = uniform uplift.
  double belt_width_m = 0.0;
  double belt_angle_deg = 30.0;
  double belt_floor = 0.25;
  double erodibility = 1.2e-5;        // K, with area in m^2 (m^(1-2m)/yr).
  double area_exponent = 0.45;        // m (n = 1).
  double critical_slope_deg = 38.0;
  double diffusivity_m2_per_yr = 0.15;
  double lithology = 1.0;             // Strength of rock variation (0 = uniform rock).
  double rock_unit_m = 3000.0;        // Voronoi rock-unit size; 0 = none.
  double initial_relief_m = 20.0;     // Starting surface: low fBm.
  int fluvial_steps = 300;
  double fluvial_dt_yr = 2e4;
  // Glaciers (glacial_steps = 0: none).
  double ela_m = 2200.0;              // Equilibrium-line altitude above base level.
  int glacial_steps = 30;
  double glacial_dt_yr = 1e4;
  double glacial_erodibility = 1e-4;  // Erosion per metre of sliding.
  int ice_coarsen = 4;                // Ice grid = size / ice_coarsen.
  double floor_drop_m = 0.5;          // Sediment fill: drop per cell towards the outlet.
  // Testing switch: spread the slope limit over 8 neighbours instead of 16.
  int slope_neighbours = 16;
};

struct Result {
  int size = 0;
  double spacing_m = 0.0;
  std::vector<double> height_m;    // Row-major, size * size.
  std::vector<double> drainage_m2; // Upslope area at the last step.
  std::vector<double> ice_m;       // Ice thickness at the end of the glacial phase.
  double fluvial_seconds = 0.0, glacial_seconds = 0.0;
};

[[nodiscard]] Result erode_region(const Params& params);

// Limit every slope to tan(critical) * strength[i] (per cell, 1 = nominal), lowest cells first.
// neighbours: 8 or 16.
void limit_slopes(std::vector<double>& height_m, int size, double spacing_m, double critical_slope,
                  const std::vector<double>& strength, int neighbours = 16);

// Slope-steered gullies finer than the grid: octaves from widest_m down to four cells, each
// running down the local slope (smoothed over a quarter of widest_m) plus a third of the
// coarser gullies' own slope, faded by falloff per octave and to nothing on flat ground.
void add_gullies(std::vector<double>& height_m, int size, double spacing_m, double widest_m = 800.0,
                 double depth_scale = 1.2, double falloff = 0.75, std::uint32_t seed = 1);

// Relief measures over a centred window (window <= 0: whole grid), for comparison with real
// terrain at the same spacing.
struct ReliefStats {
  double relief_m = 0, slope_mean_deg = 0, slope_p90_deg = 0;
  double flat_share = 0;   // Slopes under 8 degrees.
  double steep_share = 0;  // Slopes over 40 degrees.
  double hypsometric_integral = 0;
};
[[nodiscard]] ReliefStats relief_stats(const std::vector<double>& height_m, int size, double spacing_m, int window = 0);

}  // namespace planet::erosion
