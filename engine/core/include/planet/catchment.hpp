#pragma once

#include "planet/global.hpp"
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace planet {
inline constexpr std::string_view catchment_schema_version = "planet.catchment.v1";
inline constexpr std::string_view catchment_model_version = "conditioned-drainage.v1";
inline constexpr double seconds_per_year = 31'557'600.0;
inline constexpr std::size_t max_catchment_json_bytes = 16 * 1024 * 1024 - 1;

struct CatchmentInflow { unsigned node_id{}; double water_m3_s{}, solid_m3_s{}; };
struct CatchmentRecipe {
  std::string case_name = "mountain-coast";
  unsigned epoch_index = 20;
  int source_cell = -1; // -1 selects maximum continental fraction, then lowest ID.
  unsigned resolution = 32, steps = 20;
  double width_m = 32000, dt_years = 250;
  double rain_m_per_year = 0.8, erosion_m_per_year = 0.15;
  double runoff_fraction = 1, discharge_reference_m3_s = 1;
  double discharge_exponent = 0.5, slope_exponent = 1, transport_coefficient = 0.02;
  double initial_sediment_m = 1, bedrock_inventory_m = 1000;
  double relief_m = 1000, transverse_relief_m = 6000, coastal_depth_m = 20;
  double plane_slope = 0.02;
  double lake_center_u = 0.5, lake_center_v = 0.5, lake_radius_fraction = 0.20;
  double lake_floor_m = 100, lake_bowl_rise_m = 50, initial_lake_water_m3 = 0;
  double coastal_retention_fraction = 0.75;
  double max_ground_change_m = 5, receiver_drop_fraction = 0.2;
  double routing_tolerance_m = 1e-8, ledger_relative_tolerance = 2e-12;
  unsigned max_internal_steps = 4096;
  std::uint64_t max_node_work = 20'000'000;
  std::vector<CatchmentInflow> inflows;
};
// Select case-specific fully specified coefficients before applying user overrides.
[[nodiscard]] CatchmentRecipe catchment_preset(std::string_view case_name);
[[nodiscard]] std::optional<std::string> validate(const CatchmentRecipe&);
struct CatchmentFrame {
  Vector3 origin_planet_m{}, east_unit{}, north_unit{}, up_unit{};
  double planar_radial_offset_bound_m{};
};
struct CatchmentGrid {
  unsigned resolution{};
  std::vector<std::array<double, 2>> positions_xy_m;
  std::vector<std::array<unsigned, 3>> triangles;
  std::vector<double> node_area_m2, base_z_m;
  std::vector<std::string> boundary_type;
  std::vector<bool> authored_lake_mask;
  std::vector<std::vector<unsigned>> neighbors;
  std::vector<bool> protected_rim;
  double sea_level_m = 0;
};
struct CatchmentLake {
  unsigned id = 0;
  double level_m{}, stored_water_m3{}, capacity_to_spill_m3{}, spill_z_m{};
  int spill_receiver_id = -1;
  bool is_closed{};
};
struct CatchmentWaterLedger {
  double initial_storage_m3{}, precipitation_m3{}, boundary_inflow_m3{}, infiltration_export_m3{};
  double ocean_export_m3{}, present_storage_m3{}, residual_m3{};
};
struct CatchmentSolidLedger {
  double initial_bedrock_m3{}, initial_sediment_m3{}, boundary_inflow_m3{}, export_m3{};
  double present_bedrock_m3{}, present_sediment_m3{}, residual_m3{};
  double bedrock_eroded_m3{}, sediment_reentrained_m3{}, deposited_m3{};
};
struct CatchmentDiagnostics {
  unsigned internal_steps{}, routing_changed_nodes{}, stability_limited_steps{};
  double max_routing_raise_m{}, routing_fill_equivalent_m3{}, max_ground_change_m{};
  double lake_spill_m3{}, lake_displacement_spill_m3{}, max_water_residual_m3{}, max_solid_residual_m3{};
  double water_roundoff_m3{}, solid_roundoff_m3{};
};
struct CatchmentSnapshot {
  unsigned index{};
  double elapsed_seconds{}, time_years{};
  std::vector<double> bedrock_z_m, sediment_solid_m3, ground_z_m, routing_z_m;
  std::vector<unsigned> routing_rank;
  std::vector<int> receiver_id, lake_id;
  std::vector<double> drainage_area_m2, discharge_m3_s, sediment_flux_m3_s, water_depth_m;
  std::optional<CatchmentLake> lake;
  CatchmentWaterLedger water_ledger;
  CatchmentSolidLedger solid_ledger;
  CatchmentDiagnostics diagnostics;
};
struct CatchmentEvent {
  std::string kind;
  double start_elapsed_seconds{}, end_elapsed_seconds{};
  int node_id = -1;
  double water_m3{}, solid_m3{};
};
struct CatchmentHistory {
  CatchmentRecipe recipe;
  std::string recipe_id, global_recipe_id, global_recipe;
  GlobalCell global_cell;
  double global_time_myr{}, global_elapsed_seconds{};
  CatchmentFrame frame;
  CatchmentGrid grid;
  std::vector<CatchmentSnapshot> snapshots;
  std::vector<CatchmentEvent> events;
};
struct CatchmentSurfaceQuery {
  unsigned triangle_id{};
  std::array<unsigned, 3> node_ids{};
  std::array<double, 3> barycentric{};
  Vector3 point_local_m{}, normal_local_unit{}, point_planet_m{};
};
[[nodiscard]] CatchmentHistory compile_catchment(const GlobalHistory&, const CatchmentRecipe&);
[[nodiscard]] CatchmentSurfaceQuery query_catchment_surface(const CatchmentHistory&, unsigned snapshot,
                                                           double east_m, double north_m);
[[nodiscard]] std::string catchment_recipe_json(const CatchmentHistory&);
[[nodiscard]] std::string catchment_history_json(const CatchmentHistory&);
// Discrete lumped reservoir helpers, also used by independent API fixtures.
[[nodiscard]] double lake_capacity(const std::vector<double>& areas, const std::vector<double>& bed, double level);
[[nodiscard]] double lake_level(const std::vector<double>& areas, const std::vector<double>& bed, double volume);
} // namespace planet
