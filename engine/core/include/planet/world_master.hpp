#pragma once
// World Engine W1: the layered planet master and the shared detail-tile pyramid.
//
// A planet is stored as separate layers on one cube-sphere vertex grid: bedrock, loose cover,
// ice, liquid level, and the crust record. Water and cover sit on top of the bedrock and are
// never baked into it. Detail tiles at every level share one addressing scheme, so all layers
// of a patch refine together, and each level is the level above plus one band of detail.
#include "planet/detail_shape.hpp"
#include "planet/tectonics.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace planet::world {
using tectonics::Vec3;

inline constexpr const char* master_format = "legion-world-master.v3";

// ---- Cube addressing ---------------------------------------------------------------------
// Lattice coordinates are integers in [-lattice_q, lattice_q] on each face. A point on a face
// edge or corner has the same integer key on every face that touches it, so it maps to the
// bit-identical direction and the bit-identical sample: there are no seams by construction.
inline constexpr std::int64_t lattice_q = std::int64_t{1} << 24;
using Key = std::array<std::int64_t, 3>;
[[nodiscard]] Key face_key(int face, std::int64_t u, std::int64_t v);
// Equal-angle warp (tan), which keeps texels close to the same size across a face.
[[nodiscard]] Vec3 key_direction(const Key& key);
struct FacePoint {
  int face = 0;
  double s = 0.0, t = 0.0;  // Equal-angle face coordinates in [-1, 1].
};
// Ties between faces (points on an edge) always resolve to the same face.
[[nodiscard]] FacePoint locate_face(const Vec3& unit);

// ---- Layered master ----------------------------------------------------------------------
enum class LiquidKind : std::uint8_t { none = 0, water = 1 };
enum class CoverKind : std::uint8_t { bare = 0, sediment = 1, sand = 2 };

struct MasterRecipe {
  unsigned res = 256;               // Vertex intervals per face edge. 1024 is about 10 km on Earth.
  double sea_level_m = 0.0;
  double min_lake_depth_m = 5.0;    // Shallower closed basins stay dry hollows.
  std::size_t min_lake_vertices = 4; // Smaller lakes are below the master's resolution.
  double lake_catchment_ratio = 12.0; // Catchment area needed per unit of lake area (W2: climate).
  unsigned level_extrapolation = 5; // Vertices beyond the shore that carry a water body's level.
};

struct Master {
  std::string format = master_format;
  unsigned res = 0;
  double radius_m = 0.0;
  double sea_level_m = 0.0;
  unsigned base_octaves = 0;  // Detail octaves already inside the stored surface.
  std::uint64_t seed = 0;
  ShapeParams shape;             // Detail-shape noise seed and base frequency.
  double cell_spacing_rad = 0.0; // Spacing of the history's cells; sets how many octaves a level shows.
  // One value per face vertex, face-major: face * (res+1)^2 + j * (res+1) + i.
  std::vector<float> bedrock_m;      // Solid rock, seafloor included.
  std::vector<float> edit_m;         // Later stages' changes to the analytic surface (W2 erosion).
  // Smooth inputs of the detail shape. They are safe to interpolate: the sharp coastline is
  // made per vertex from them, never interpolated itself.
  std::vector<float> land_frac, land_relief_m, sea_relief_m;
  std::vector<float> cover_m;        // Loose cover thickness on top of the bedrock.
  std::vector<float> ice_m;          // Ice thickness on top of the cover (W2 fills this).
  std::vector<float> liquid_level_m; // Surface level of the nearest water body.
  std::vector<float> wet;            // 1 inside a water body, fading to 0 a few vertices past its shore.
  std::vector<float> crust_age_myr;
  std::vector<float> continental;    // 0 oceanic .. 1 continental crust.
  std::vector<float> orogeny_m;
  std::vector<std::uint8_t> liquid_kind, cover_kind;

  [[nodiscard]] std::size_t face_vertices() const { return std::size_t{res + 1} * (res + 1); }
  [[nodiscard]] std::size_t index(int face, unsigned i, unsigned j) const {
    return static_cast<std::size_t>(face) * face_vertices() + std::size_t{j} * (res + 1) + i;
  }
};

[[nodiscard]] Master bake_master(const tectonics::World& world, const tectonics::Grid& grid,
                                 const tectonics::SurfaceField& field, const MasterRecipe& recipe = {});

struct LayerSample {
  double bedrock_m = 0, edit_m = 0, cover_m = 0, ice_m = 0, liquid_level_m = 0, wet = 0;
  double crust_age_myr = 0, continental = 0, orogeny_m = 0;
  double land_frac = 0, land_relief_m = 0, sea_relief_m = 0;
  [[nodiscard]] double surface_m() const { return bedrock_m + cover_m + ice_m; }
  // Water level as drawn. Past a water body's shore the level sinks with the wet fade, so
  // where fine detail dips below the level, the water edge follows the terrain's own
  // contours and ends smoothly, never at the outline of the master's vertex grid.
  [[nodiscard]] double water_level_m() const { return liquid_level_m - (1.0 - wet) * 150.0; }
};
enum class Filter { catmull_rom, nearest };  // nearest exists only as a planted defect for tests.
[[nodiscard]] LayerSample sample_master(const Master& master, const Vec3& unit, Filter filter = Filter::catmull_rom);

// v3 files (v2 plus the detail inputs and shape parameters) store each layer at a fixed step (bedrock 1 m, water level 0.1 m, cover 0.5 m,
// crust age 1 Myr, orogeny 10 m, masks 1/255), predicted from neighbouring vertices and deflated. The bake already snaps to these
// steps, so a write and read returns exactly the baked master. v1 files still read.
void quantize_layers(Master& master);
void write_master(const Master& master, const std::filesystem::path& path);
[[nodiscard]] Master read_master(const std::filesystem::path& path);

// ---- Shared tile pyramid -----------------------------------------------------------------
inline constexpr unsigned tile_quads = 32;  // Quads per tile edge at every level and layer.
inline constexpr int max_level = 20;        // About 7 cm between vertices on Earth.

struct TileKey {
  int face = 0, level = 0;
  std::int64_t x = 0, y = 0;
};
[[nodiscard]] Key tile_vertex_key(const TileKey& tile, unsigned i, unsigned j);
// Vertex spacing of a level in radians.
[[nodiscard]] double level_spacing_rad(int level);
// Octaves of analytic detail that a vertex spacing can show without aliasing.
[[nodiscard]] unsigned level_octaves(double cell_spacing_rad, double spacing_rad);

// Generates detail for any level from the master alone: the detail shape applied to the
// master's smooth inputs, at that level's octaves. Shapes are never interpolated from the
// master's vertex grid, so sharp features such as the shoreline never show the grid.
// Octaves telescope, so each level is the one above it plus one band of finer detail.
class Detail {
 public:
  explicit Detail(const Master& master);
  [[nodiscard]] double surface_m(const Vec3& unit, int level) const;
  [[nodiscard]] ShapeInputs inputs(const Vec3& unit) const;
  [[nodiscard]] unsigned octaves(int level) const { return octaves_.at(static_cast<std::size_t>(std::clamp(level, 0, max_level))); }
  [[nodiscard]] const Master& master() const { return master_; }
  // Experiment: add mountain landforms (mountain_height) where the master records orogeny.
  // Off by default until the GPU kernels carry them.
  bool mountains = false;
  double mountain_gain = 2.0;  // Local relief per metre of orogeny.

 private:
  const Master& master_;
  std::array<unsigned, max_level + 1> octaves_{};
};

struct TileLayers {
  TileKey key;
  std::vector<float> surface_m, liquid_level_m, wet, cover_m;  // (tile_quads+1)^2 vertices each.
};
[[nodiscard]] TileLayers build_tile(const Detail& detail, const TileKey& key);

// The master's detail inputs packed for the GPU (see sample_inputs_gpu in detail_shape.hpp).
[[nodiscard]] std::vector<Float4> gpu_master_inputs(const Master& master);

// ---- Level selection and blending --------------------------------------------------------
struct LodParams {
  double viewport_px = 1024.0;
  double vertical_fov_rad = 1.0471975511965976;  // 60 degrees.
  double vertex_px = 2.0;                        // Target on-screen vertex spacing.
  bool morph = true;                             // false = hard level switches (planted defect).
};
// Continuous level for a ground point at distance_m: the integer part picks the tile level,
// the fraction blends towards the next level, so geometry glides and never pops.
[[nodiscard]] double continuous_level(const Master& master, double distance_m, const LodParams& lod);

// Reference evaluator for what a renderer draws at one direction: the level-L mesh (bilinear
// over its vertices) blended with level L+1 by the fractional level. Caches vertex heights.
class MeshSampler {
 public:
  explicit MeshSampler(const Detail& detail) : detail_(detail) {}
  [[nodiscard]] double mesh_m(const Vec3& unit, int level);
  [[nodiscard]] double rendered_m(const Vec3& unit, double level, const LodParams& lod);
  void clear() { cache_.clear(); }

 private:
  struct KeyHash {
    std::size_t operator()(const std::array<std::int64_t, 4>& k) const noexcept;
  };
  const Detail& detail_;
  std::unordered_map<std::array<std::int64_t, 4>, double, KeyHash> cache_;
};

}  // namespace planet::world
