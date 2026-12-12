#pragma once

#include "planet/catchment.hpp"
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace planet {
inline constexpr std::string_view terrain_schema_version = "planet-terrain-v1";
inline constexpr std::string_view terrain_topology_version = "regional-quadtree-stitch-v1";
inline constexpr std::size_t max_terrain_source_bytes = 512 * 1024;
inline constexpr std::size_t max_terrain_json_bytes = 8 * 1024 * 1024;
inline constexpr double terrain_query_tolerance = 1e-10; // Grid-space barycentric ownership.

struct TerrainSource {
  std::string region_recipe_id;
  unsigned snapshot_index{};
  double time_years{};
  unsigned resolution = 16;
  double width_m = 32000;
  std::vector<double> ground_z_m;
  bool operator==(const TerrainSource&) const = default;
};
struct TerrainRequest {
  std::string selection = "mixed";
  double max_error_m = 10, pin_east_m{}, pin_north_m{}, pin_radius_m{};
  std::vector<std::string> leaf_keys;
  bool operator==(const TerrainRequest&) const = default;
};
struct TerrainHierarchyTile {
  std::string key, parent_key;
  unsigned level{}, x{}, y{}, span{}, step{};
  std::array<unsigned, 25> node_ids{};
  std::array<double, 25> parent_residual_m{};
  std::array<double, 16> mask_error_m{};
  double max_error_m{};
  bool operator==(const TerrainHierarchyTile&) const = default;
};
struct TerrainLeaf {
  std::string key;
  unsigned level{}, x{}, y{}, span{}, step{}, edge_mask{};
  std::size_t first_triangle{}, triangle_count{};
  double error_m{};
  bool operator==(const TerrainLeaf&) const = default;
};
struct TerrainVertex {
  unsigned node_id{};
  std::array<unsigned, 2> grid{};
  std::array<double, 3> position_m{};
  bool operator==(const TerrainVertex&) const = default;
};
struct TerrainMesh {
  TerrainSource source;
  TerrainRequest request;
  std::string source_id, revision_id;
  unsigned max_level{};
  double error_margin_m{}, max_error_m{};
  std::vector<TerrainHierarchyTile> hierarchy;
  std::vector<TerrainVertex> vertices;
  std::vector<std::array<unsigned, 3>> triangles;
  std::vector<unsigned> triangle_tiles;
  std::vector<TerrainLeaf> leaves;
  bool operator==(const TerrainMesh&) const = default;
};
struct TerrainSurfaceQuery {
  std::string source_id, revision_id, leaf_key;
  unsigned triangle_id{};
  std::array<unsigned, 3> node_ids{};
  std::array<double, 3> barycentric{}, position_m{}, normal_unit{};
  double source_height_m{}, source_error_m{}; // Error is absolute vertical difference.
};

// All entry points throw std::invalid_argument for invalid inputs. Build and
// serialization are transactional. No public mutable struct is a validation token.
[[nodiscard]] TerrainSource extract_terrain_source(const CatchmentHistory&, unsigned snapshot);
[[nodiscard]] TerrainSource parse_terrain_source(std::string_view text);
[[nodiscard]] std::string terrain_source_text(const TerrainSource&);
[[nodiscard]] TerrainMesh build_terrain(const TerrainSource&, const TerrainRequest& = {});
// Reconstructs and compares the complete mesh before emitting JSON, detecting any
// externally mutated source, request, error bound, identity or topology field.
[[nodiscard]] std::string terrain_mesh_json(const TerrainMesh&);
[[nodiscard]] TerrainSurfaceQuery query_terrain_source(const TerrainSource&, double east_m, double north_m);
[[nodiscard]] TerrainSurfaceQuery query_terrain_surface(const TerrainMesh&, double east_m, double north_m);

// Independent geometry fixture primitive. XY are grid coordinates, Z metres.
// Both surfaces must be CCW, nondegenerate triangulations of the same rectangle;
// vertices may be shared. It rejects holes/overlap/invalid indices and returns the
// raw overlay maximum (without production error_margin_m). Bounds: 4225 vertices,
// 8192 triangles per surface, at most 4,000,000 emitted/source triangle pairs,
// grid coordinate magnitudes <= 64, |Z| <= 20000.
[[nodiscard]] double terrain_overlay_error(
  const std::vector<std::array<double, 3>>& grid_vertices,
  const std::vector<std::array<unsigned, 3>>& emitted_triangles,
  const std::vector<std::array<unsigned, 3>>& source_triangles);
} // namespace planet
