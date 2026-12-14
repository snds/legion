#pragma once
// World Engine regional erosion: a mountain region shaped by rivers, glaciers and slope
// collapse over geological time, so close-range relief has a real drainage network (branching
// valleys, glacier-cut troughs with flat floors, massifs of harder rock) instead of noise.
//
// Processes, on a square grid whose edges are base level:
// - uplift (spatially varied) raises the rock;
// - rivers: stream-power incision E = K A^m S, solved implicitly (Braun & Willett 2013) along
//   a drainage tree. Each step's receivers are chosen at random among downslope neighbours,
//   weighted by slope (Fairfield & Leymarie 1991), so channels follow no grid direction, and
//   drainage area follows the same receivers (one path per step; over many steps the random
//   choice spreads flow as a multiple-flow rule would, and it parallelises exactly);
// - closed depressions fill with sediment, sloping gently towards their outlet; in the
//   glacial phase they stay lakes instead (water over the bedrock, reported separately), and
//   ice stops deepening a basin about 300 m below its spill level;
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
#include <functional>
#include <string_view>
#include <vector>

namespace planet::erosion {

struct Params {
  int size = 512;                     // Cells per side.
  double spacing_m = 53.0;            // Cell size.
  double origin_x_m = 0.0, origin_y_m = 0.0;  // Where cell (0,0) sits in the belt frame (set by refine_region).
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
  double erodibility = 1.4e-5;        // K, with area in m^2 (m^(1-2m)/yr).
  double area_exponent = 0.45;        // m (n = 1).
  double critical_slope_deg = 38.0;
  double diffusivity_m2_per_yr = 0.15;
  double lithology = 1.0;             // Strength of rock variation (0 = uniform rock).
  double joints = 0.0;                // Fracture-scale hard rock ribs (ridged noise, 120-300 m, strengthen only).
  double rock_unit_m = 3000.0;        // Voronoi rock-unit size; 0 = none.
  double initial_relief_m = 20.0;     // Starting surface: low fBm.
  int fluvial_steps = 300;
  double fluvial_dt_yr = 2e4;
  // Glaciers (glacial_steps = 0: none).
  double ela_m = 2200.0;              // Equilibrium-line altitude above base level.
  int glacial_steps = 30;
  double trunk_ice_m = 0.0;           // >0: only ice thicker than this (smooth from half of it) erodes.
  double glacial_dt_yr = 1e4;
  double glacial_erodibility = 1e-4;  // Erosion per metre of sliding.
  int ice_coarsen = 4;                // Ice grid = size / ice_coarsen.
  double fill_slope = 0.0;            // >0: filled floors fall at least this gradient (m/m); sediment
                                      // floors are never dead flat (real troughs fall ~0.3-1%).
  double floor_drop_m = 0.5;          // Glacial-phase sediment fill (glacial_lakes off): drop per cell.
  // River-phase sediment and lake surfaces: drop per cell towards the outlet. A few float32
  // steps at 4 km (0.5 mm), so a GPU's fill never comes out flat.
  double fill_drop_m = 2e-3;
  // Glacial phase: closed basins stay lakes (a water layer over the bedrock, its surface the
  // rivers' local base level) instead of filling flat with sediment.
  bool glacial_lakes = true;
  double overdeepening_m = 300.0;     // Glacial erosion fades to nothing this far below the spill level.
  // Testing switch: spread the slope limit over 8 neighbours instead of 16.
  int slope_neighbours = 16;
  // GPU-shaped kernels (the CPU mirror of the GPU bake): every step is a per-cell pass, run
  // to a fixed point or by pointer jumping, with no sorting, queues or sequential tree walks.
  // Basin fill = Planchon-Darboux iteration warm-started from the cells already draining;
  // drainage = single receiver (the stochastic one), area summed by pointer doubling in
  // integer cell counts; river incision = the implicit solve as affine maps composed by
  // pointer jumping (Jain et al. 2024); slope limit = iteration to the same fixed point.
  bool gpu_shaped = false;
  // Nesting (refine_region fills these): start from this surface instead of low noise (the
  // noise is added on top), use this uplift field, and add this many cells of drainage area
  // flowing in from outside at each cell. Empty: not used.
  std::vector<double> initial_height_m, uplift_field_m_per_yr, inflow_cells, initial_ice_m;
};

// Passes the GPU-shaped kernels needed (per step: the largest; totals over the run).
struct KernelCounts {
  int fill_max = 0, area_rounds_max = 0, incision_rounds_max = 0, slope_max = 0;
  long long fill_total = 0, fill_jump_total = 0, area_rounds_total = 0, incision_rounds_total = 0, slope_total = 0;
};

struct Result {
  int size = 0;
  double spacing_m = 0.0;
  double origin_x_m = 0.0, origin_y_m = 0.0;
  std::vector<double> height_m;    // Row-major, size * size.
  std::vector<double> drainage_m2; // Upslope area at the last step.
  std::vector<double> ice_m;       // Ice thickness at the end of the glacial phase.
  std::vector<double> lake_m;      // Lake depth over the final bedrock (glacial_lakes).
  std::vector<double> uplift_m_per_yr;
  double fluvial_seconds = 0.0, glacial_seconds = 0.0;
  KernelCounts kernels;  // gpu_shaped runs only.
};

[[nodiscard]] Result erode_region(const Params& params);

// The same, reporting each stage's field as it is made, for checking a GPU port stage by stage.
// step -1: the fixed fields (uplift_rate m/yr, erodibility and strength factors). Then per
// step: start, uplifted, fill, receiver (cell index), rdist (m), lake (0/1), filled, area
// (m^2), incised, then in the glacial phase ice_start (coarse ice thickness before the step,
// (size/ice_coarsen)^2), slide (m/yr), ice (m) and glaciated, then diffused, limited.
using StageHook = std::function<void(int step, std::string_view stage, const std::vector<double>& values)>;
[[nodiscard]] Result erode_region(const Params& params, const StageHook& hook);

// Two-scale bake. Real main valleys drain whole ranges, hundreds of kilometres long, so a
// single region never grows them. First erode the whole belt coarsely (erode_region on a
// coarse grid), then refine one square of it: the region starts from the belt surface
// (Catmull-Rom upsampled, plus fine noise), keeps the belt's uplift, holds its edges at the
// belt's heights, and receives the belt's drainage where belt rivers flow in across its edges;
// if the belt was glaciated, the region's ice starts from the belt's and flows in across its edges.
// x0, y0, cells: the square, in coarse cells; factor: fine cells per coarse cell. fine holds
// the erosion settings for the region (size and spacing are set from the arguments).
[[nodiscard]] Result refine_region(const Result& belt, int x0, int y0, int cells, int factor, Params fine);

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
