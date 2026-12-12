#pragma once
#include "planet/history.hpp"
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace planet {
inline constexpr std::string_view global_schema_version = "planet.global.v1";
inline constexpr std::string_view global_model_version = "spherical-fv.v1";
inline constexpr std::size_t max_global_json_bytes = 16 * 1024 * 1024 - 1;
struct GlobalPlate {
  unsigned id{};
  std::string name;
  Vector3 seed_unit{};
  Vector3 omega_rad_per_myr{};
  std::string initial_material;
  double initial_age_myr{};
};
struct GlobalRecipe {
  std::string name = "mixed";
  std::string seed = "1847";
  unsigned subdivisions = 1;
  unsigned steps = 20;
  double dt_myr = 1.0;
  double radius_m = 6'371'000.0;
  double oceanic_thickness_m = 7'000.0;
  double continental_thickness_m = 35'000.0;
  double oceanic_density_kg_m3 = 2'900.0;
  double continental_density_kg_m3 = 2'800.0;
  double breakup_stretch = 1.25;
  double max_thickness_m = 10'000'000.0;
  double cfl_limit = 0.25;
  double roundoff_relative_tolerance = 1e-12;
  double boundary_rate_tolerance_m_per_myr = 1e-6;
  unsigned max_substeps = 2048;
  Vector3 tracer_axis_unit{1.0, 0.0, 0.0};
  double tracer_offset = 0.5;
  double tracer_amplitude = 0.25;
  double source_tracer_value = 0.5;
  // Optional API override, exactly four authored plates. Empty uses named preset.
  std::vector<GlobalPlate> plate_overrides;
  // Symmetric losing-plate IDs, -1 means no oceanic removal authorized.
  std::array<std::array<int,4>,4> pair_polarity{{{{-1,-1,2,3}},{{-1,-1,2,3}},{{2,2,-1,3}},{{3,3,3,-1}}}};
};
struct GlobalEdge {
  unsigned id{}, a{}, b{}, left_cell{}, right_cell{};
  double arc_length_m{};
};
struct GlobalMesh {
  std::vector<Vector3> vertices_unit;
  std::vector<std::array<unsigned,3>> faces;
  std::vector<double> cell_area_m2;
  std::vector<Vector3> cell_centroid_unit;
  std::vector<Vector3> cell_mean_unit;
  std::vector<GlobalEdge> edges;
};
[[nodiscard]] std::optional<std::string> validate(const GlobalRecipe& recipe);
[[nodiscard]] GlobalMesh make_global_mesh(unsigned subdivisions, double radius_m);
[[nodiscard]] double integrated_edge_flux(Vector3 a, Vector3 b, Vector3 omega_rad_per_myr, double radius_m);
[[nodiscard]] std::vector<GlobalPlate> global_plates(const GlobalRecipe& recipe);
[[nodiscard]] std::string global_recipe_json(const GlobalRecipe& recipe);
[[nodiscard]] std::string global_recipe_fingerprint(const GlobalRecipe& recipe);
struct GlobalPacket {
  unsigned id{}, birth_plate_id{};
  std::string material;
  double birth_start_myr{}, birth_end_myr{}, birth_time_myr{}, density_kg_m3{};
  double reference_area_m2{}, reference_volume_m3{}, tracer_value{};
};
struct GlobalAllocation { double area_m2{}, volume_m3{}, birth_moment_m3_myr{}; };
struct GlobalCell {
  unsigned id{}, plate_id{}, dominant_packet_id{};
  double continental_fraction{}, thickness_m{}, mean_age_myr{}, volume_m3{}, mixed_fraction{}, tracer_fraction{};
};
struct GlobalBoundary {
  unsigned edge_id{}, left_plate_id{}, right_plate_id{};
  double normal_rate_m_per_myr{}, shear_rate_m_per_myr{};
  std::string type;
};
struct GlobalPacketTotal {
  unsigned packet_id{};
  double area_m2{}, volume_m3{}, birth_moment_m3_myr{};
  Vector3 centroid_unit{};
};
struct GlobalLedger : MaterialLedger {
  double unresolved_area_delta_m2{}, unresolved_area_abs_m2{}, roundoff_area_delta_m2{}, roundoff_area_abs_m2{};
  double initial_birth_moment_m3_myr{}, created_birth_moment_m3_myr{}, removed_birth_moment_m3_myr{};
  double present_birth_moment_m3_myr{}, birth_moment_residual_m3_myr{};
};
struct GlobalDiagnostics {
  unsigned substeps{}, mixed_cell_count{};
  double max_cfl{}, mixed_area_fraction{}, pre_repair_deficit_m2{}, pre_repair_excess_m2{};
  double unresolved_area_delta_m2{}, unresolved_area_abs_m2{}, roundoff_area_delta_m2{}, roundoff_area_abs_m2{};
  double max_cell_pre_repair_area_fraction{};
  double transport_area_before_m2{}, transport_area_after_m2{}, transport_volume_before_m3{}, transport_volume_after_m3{};
  double transport_birth_moment_before_m3_myr{}, transport_birth_moment_after_m3_myr{};
  double max_transport_area_residual_m2{}, max_transport_volume_residual_m3{}, max_transport_birth_moment_residual_m3_myr{};
};
struct GlobalSupport {
  unsigned edge_id{}, plate_a{}, plate_b{};
  double fraction_contrast{}, relative_flux_m2_per_myr{}, oriented_relative_flux_m2_per_myr{};
};
struct GlobalEvent {
  std::string kind;
  double start_time_myr{}, end_time_myr{};
  unsigned cell_id{}, plate_id{};
  int other_plate_id = -1;
  std::optional<unsigned> packet_id;
  std::optional<GlobalSupport> support;
  double area_delta_m2{}, volume_delta_m3{}, birth_moment_delta_m3_myr{};
};
struct GlobalSnapshot {
  unsigned index{};
  double time_myr{}, elapsed_seconds{};
  std::vector<GlobalCell> cells;
  std::vector<GlobalBoundary> boundaries;
  std::vector<GlobalPacketTotal> packet_totals;
  GlobalLedger ledger;
  GlobalDiagnostics diagnostics;
};
struct GlobalHistory {
  GlobalRecipe recipe;
  std::string recipe_id;
  GlobalMesh mesh;
  std::vector<GlobalPlate> plates;
  std::vector<GlobalPacket> packets;
  std::vector<GlobalSnapshot> snapshots;
  std::vector<GlobalEvent> events;
  // Dense in memory, sparse in JSON, indexed [cell][packet]. No tiny-packet pruning.
  std::vector<std::vector<GlobalAllocation>> final_allocations;
};
[[nodiscard]] GlobalHistory compile_global(const GlobalRecipe& recipe);
[[nodiscard]] std::string global_history_json(const GlobalHistory& history);
} // namespace planet
