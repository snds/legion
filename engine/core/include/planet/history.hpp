#pragma once

#include "planet/core.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace planet {

inline constexpr std::string_view history_schema_version = "planet.history.v1";
inline constexpr std::string_view strip_model_version = "material-strips.v1";
inline constexpr double seconds_per_myr = 31'557'600'000'000.0; // Julian year, 365.25 days.
inline constexpr std::size_t max_history_json_bytes = 8 * 1024 * 1024;

enum class Scenario { spreading, subduction, collision, transform, rift };
[[nodiscard]] std::string_view name(Scenario scenario) noexcept;
[[nodiscard]] std::optional<Scenario> scenario_from_name(std::string_view name) noexcept;

// Prescribed, open spherical material strips. This is not a global plate model.
// Positive speed means opening, convergence, or positive-axis shear by scenario.
struct StripRecipe {
  Scenario scenario = Scenario::spreading;
  std::string seed = "1847";
  unsigned steps = 20;
  unsigned cells = 16;
  double dt_myr = 0.5;
  double radius_m = 6'371'000.0;
  double half_latitude_rad = 0.04;
  double initial_width_rad = 0.15;
  double boundary_speed_cm_per_yr = 5.0;
  double oceanic_thickness_m = 7'000.0;
  double continental_thickness_m = 35'000.0;
  double oceanic_density_kg_m3 = 2'900.0;
  double continental_density_kg_m3 = 2'800.0;
  double initial_oceanic_age_myr = 50.0;
  double initial_continental_age_myr = 1'000.0;
  double breakup_stretch = 1.4;
  double collision_min_width_fraction = 0.25;
};

[[nodiscard]] std::optional<std::string> validate(const StripRecipe& recipe);
[[nodiscard]] std::string recipe_json(const StripRecipe& recipe);
// Includes every recipe field, schema/model/library versions; noncryptographic.
[[nodiscard]] std::string recipe_fingerprint(const StripRecipe& recipe);

using Vector3 = std::array<double, 3>;
// Right-hand axis-angle rotation in planet-centred Cartesian coordinates.
// Input axis must be unit length; angle is radians. Throws on invalid arguments.
[[nodiscard]] Vector3 rotate_about_axis(Vector3 position, Vector3 axis, double angle_rad);
// Exact integral on a sphere over latitude [-half_latitude,+half_latitude].
[[nodiscard]] double spherical_strip_area(double radius_m, double half_latitude_rad,
                                         double longitude_width_rad);

struct MaterialParcel {
  unsigned id{};
  std::string material;
  double birth_time_myr{}; // Area-weighted mean, for a finite creation interval.
  double birth_start_myr{};
  double birth_end_myr{};
  double density_kg_m3{};
  double reference_area_m2{};
  double reference_volume_m3{};
};

struct ParcelState {
  unsigned id{};
  double longitude_start_rad{}; // Local, unwrapped; orientation is in recipe metadata.
  double longitude_end_rad{};
  double area_m2{};
  double thickness_m{};
  double volume_m3{};
  Vector3 centroid_unit{}; // Equatorial midpoint direction, not a volume centroid.
};

struct MaterialLedger {
  double initial_area_m2{};
  double created_area_m2{};
  double removed_area_m2{};
  double deformation_area_delta_m2{};
  double present_area_m2{};
  double area_residual_m2{};
  double initial_volume_m3{};
  double created_volume_m3{};
  double removed_volume_m3{};
  double present_volume_m3{};
  double volume_residual_m3{};
};

struct Snapshot {
  unsigned index{};
  double time_myr{};
  double elapsed_seconds{};
  double relative_displacement_m{};
  double signed_normal_displacement_m{}; // Positive opening; negative convergence.
  double signed_shear_displacement_m{};  // Positive right-hand rotation about +z.
  double normal_rate_m_per_myr{};
  double shear_rate_m_per_myr{};
  std::string phase;
  std::vector<ParcelState> parcels;
  MaterialLedger ledger;
};

struct MaterialEvent {
  std::string kind;
  double start_time_myr{};
  double end_time_myr{};
  std::optional<unsigned> parcel_id;
  double area_delta_m2{};
  double volume_delta_m3{};
};

struct StripHistory {
  StripRecipe recipe;
  std::string recipe_id;
  double frame_longitude_rad{};
  std::vector<MaterialParcel> parcels;
  std::vector<Snapshot> snapshots;
  std::vector<MaterialEvent> events;
};

// Uses analytic constant-rate kinematics, with exact prescribed event-time splits.
// Invalid inputs throw std::invalid_argument before allocating history storage.
[[nodiscard]] StripHistory compile(const StripRecipe& recipe);
// Bounded serialization; throws std::length_error above max_history_json_bytes.
[[nodiscard]] std::string history_json(const StripHistory& history);

} // namespace planet
