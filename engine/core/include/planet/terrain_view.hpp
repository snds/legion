#pragma once

#include "planet/terrain.hpp"
#include <memory>
#include <optional>
#include <utility>

namespace planet {
inline constexpr std::string_view terrain_view_schema_version = "planet-terrain-view-v1";
inline constexpr std::string_view terrain_view_version = "regional-view-v1";
inline constexpr std::size_t max_terrain_view_bytes = 64 * 1024;

struct TerrainView {
  std::array<double,3> position_m{0,0,50000}, right{1,0,0}, up{0,1,0}, forward{0,0,-1};
  unsigned viewport_width=1920, viewport_height=1080;
  double focal_x_px=1000, focal_y_px=1000, principal_x_px=960, principal_y_px=540, near_m=0.1;
  bool operator==(const TerrainView&) const = default;
};
struct TerrainViewPolicy {
  double target_error_px=1.5, merge_ratio=0.7, pin_radius_m{};
  std::string previous_source_id;
  std::vector<std::string> previous_leaf_keys;
  bool operator==(const TerrainViewPolicy&) const = default;
};
struct TerrainViewRequest {
  std::string source_id;
  TerrainView view;
  TerrainViewPolicy policy;
  bool operator==(const TerrainViewRequest&) const = default;
};
struct TerrainViewCatalogTile {
  std::string key;
  std::array<double,3> source_min_m{}, source_max_m{}, upload_error_m{}, quantization_pad_m{}, upload_bound_m{}, expanded_min_m{}, expanded_max_m{};
  bool operator==(const TerrainViewCatalogTile&) const = default;
};
struct TerrainViewBound {
  std::string key;
  double approximation_error_m{}, depth_pad_m{}, depth_min_m{}, depth_max_m{};
  std::array<double,3> projection_factors_px{};
  double projection_pad_px{};
  std::optional<double> bound_px;
  std::string reason;
  bool within_budget{}, resolution_limited{};
  bool operator==(const TerrainViewBound&) const = default;
};
struct TerrainViewEvaluation {
  std::vector<std::string> leaf_keys;
  std::vector<TerrainViewBound> leaves;
  std::optional<double> bound_px;
  std::string worst_leaf;
  bool within_budget{}, resolution_limited{}, pin_satisfied{};
  bool operator==(const TerrainViewEvaluation&) const = default;
};
struct TerrainViewDecision {
  std::string plan_id, geometry_revision_id;
  TerrainViewEvaluation selection;
  bool operator==(const TerrainViewDecision&) const = default;
};
struct TerrainViewPlan {
  std::string source_id, plan_id;
  TerrainViewRequest request;
  std::vector<TerrainViewCatalogTile> catalog;
  TerrainViewEvaluation selection;
  TerrainMesh terrain;
  bool operator==(const TerrainViewPlan&) const = default;
};

// Construction validates/copies the immutable source and computes exact overlays.
// Copies of this handle share a private const allocation. No default/invalid handle
// and no mutable catalog fields are exposed. The getters are inspection-only.
// Access through a moved-from handle throws invalid_argument.
class TerrainViewCatalog {
public:
  struct Data;
  [[nodiscard]] const TerrainSource& source() const;
  [[nodiscard]] const std::string& source_id() const;
  [[nodiscard]] const std::vector<TerrainViewCatalogTile>& tiles() const;
  [[nodiscard]] const std::vector<TerrainHierarchyTile>& hierarchy() const;
  [[nodiscard]] unsigned max_level() const;
private:
  std::shared_ptr<const Data> data_;
  explicit TerrainViewCatalog(std::shared_ptr<const Data> data):data_(std::move(data)){}
  friend TerrainViewCatalog prepare_terrain_view_catalog(const TerrainSource&);
};

// Heavy operation: call outside the native game thread.
[[nodiscard]] TerrainViewCatalog prepare_terrain_view_catalog(const TerrainSource&);
// Cheap operations validate view/history/partitions; they never rebuild overlays,
// serialize source heights, or construct triangle buffers (<=341 catalog tiles).
[[nodiscard]] TerrainViewDecision select_terrain_view(const TerrainViewCatalog&, const TerrainViewRequest&);
[[nodiscard]] TerrainViewEvaluation evaluate_terrain_view(const TerrainViewCatalog&, const TerrainViewRequest&, const std::vector<std::string>& committed_leaf_keys);
[[nodiscard]] std::string terrain_view_request_text(const TerrainViewCatalog&, const TerrainViewRequest&);
[[nodiscard]] TerrainViewRequest parse_terrain_view_request(const TerrainViewCatalog&, std::string_view);
[[nodiscard]] std::string terrain_view_evaluation_json(const TerrainViewCatalog&, const TerrainViewRequest&, const TerrainViewEvaluation&);
// Full build/serialization are heavy. Serialization reconstructs all public fields
// and rejects mutation, including nested source, mesh, request and diagnostics.
[[nodiscard]] TerrainViewPlan build_terrain_view(const TerrainViewCatalog&, const TerrainViewRequest&);
[[nodiscard]] TerrainViewPlan build_terrain_view(const TerrainSource&, const TerrainViewRequest&);
[[nodiscard]] std::string terrain_view_plan_json(const TerrainViewPlan&);
// Returns null at/before near; invalid/nonfinite inputs throw invalid_argument.
[[nodiscard]] std::optional<std::array<double,2>> project_terrain_point(const TerrainView&, const std::array<double,3>& point_m);
} // namespace planet
