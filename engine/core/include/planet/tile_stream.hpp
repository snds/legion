#pragma once
// World Engine tile streaming simulator: which detail tiles a camera needs each frame, which
// ones a per-frame generation budget can supply, and what the viewer sees meanwhile (the
// nearest resident ancestor of every missing tile). It drives the camera-traversal and
// streaming performance tests; generation cost itself is measured on the GPU separately
// (PlanetCompiler.DetailGpuCheck: about 4 microseconds per tile on Apple Metal).
//
// Selection: a quadtree from the six cube faces, refined while continuous_level at a tile's
// nearest point is above the tile's level, with horizon and view-cone culling. Every
// ancestor of a selected tile is also needed, so a coarser fallback always exists.
// Streaming: coarse levels first, then nearest; tiles the camera will need after a short
// look-ahead are prefetched with any budget left; least recently used tiles are evicted
// over a capacity; levels 0 to 2 (126 tiles) stay pinned so nothing is ever a hole.
#include "planet/world_master.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace planet::world {

struct StreamCamera {
  Vec3 position_m{};  // Planet-centred.
  Vec3 forward{};     // Unit view direction.
};

// Highest ground (or water surface) per tile, from the master, for horizon and distance
// tests. Stored to bounds_level; finer tiles use their ancestor's bound.
struct HeightBounds {
  int levels = 0;
  unsigned res = 0;
  std::vector<std::vector<float>> max_m;  // [level][(face * 2^level + y) * 2^level + x]
  [[nodiscard]] float bound(const TileKey& key) const;
  [[nodiscard]] static HeightBounds from_master(const Master& master, int bounds_level = 6, float detail_margin_m = 300.0f);
};

struct StreamParams {
  LodParams lod;                       // Viewport, field of view, target vertex spacing.
  double radius_m = 6.371e6;
  double max_terrain_m = 9000.0;       // Highest ground for horizon tests when there are no bounds.
  double deepest_m = 11000.0;          // Deepest seafloor below the radius (nearest-distance shell).
  const HeightBounds* bounds = nullptr;  // Per-tile highest ground; tighter horizons and distances.
  double aspect = 16.0 / 9.0;          // Viewport width over height (frustum culling).
  bool omni_prefetch = true;           // Prefetch all around the camera too, for fast turns.
  int omni_coarsen = 1;                // Levels coarser than needed for the all-around prefetch.
  bool warm_start = true;              // The first view arrives fully loaded (travel hides it).
  std::size_t capacity_tiles = 24576;  // Resident tiles before eviction (about 107 MB of 33x33 float heights).
  unsigned tiles_per_frame = 256;      // Generation budget per frame.
  int lookahead_frames = 30;           // Prefetch target: the camera extrapolated this many frames on.
  int prefetch_interval = 4;           // Frames between re-selections of the prefetch sets.
  int pinned_levels = 3;               // Levels 0..pinned_levels-1 are always resident.
  bool coarse_first = true;            // false = nearest first only (planted defect).
  bool prefetch = true;                // false = no look-ahead (planted defect).
};

struct FrameStats {
  std::size_t needed = 0, leaves = 0, generated = 0, prefetched = 0, resident = 0, evicted = 0;
  int max_shortfall = 0;              // Levels between a needed leaf and what is shown for it.
  double mean_shortfall = 0.0;        // Over leaves; leaves are about equal in screen size.
  double at_target = 0.0;             // Share of height tiles (leaves) shown at their target level. Ground mesh only: no textures, vegetation, clouds or lighting.
  std::size_t holes = 0;              // Leaves with no resident ancestor at all (must be 0).
  double select_ms = 0.0;             // CPU time of this frame's tile selection.
  double frame_ms = 0.0;              // CPU time of selection, prefetch selection and scheduling.
};

struct StreamSummary {
  std::vector<FrameStats> frames;
  std::size_t generated_total = 0, regenerated = 0, peak_resident = 0, peak_generated = 0, holes = 0;
  double shortfall_p50 = 0, shortfall_p95 = 0, shortfall_p99 = 0, shortfall_max = 0;  // Per-frame mean shortfall.
  int worst_leaf_shortfall = 0;
  double at_target_mean = 0, select_ms_mean = 0, select_ms_p99 = 0, frame_ms_p99 = 0;
  [[nodiscard]] std::string json() const;
};

// Runs a camera path (one entry per frame) through selection and streaming.
// A scripted jump (warp, map travel, respawn) known before it happens: from announce_frame
// until arrive_frame, the destination's view and all-around ring stream ahead of ordinary
// prefetch, so the camera lands on terrain already at its target level.
struct JumpHint {
  std::size_t announce_frame = 0, arrive_frame = 0;
  StreamCamera destination;
};
[[nodiscard]] StreamSummary simulate_stream(const std::vector<StreamCamera>& path, const StreamParams& params,
                                            const std::vector<JumpHint>& hints = {});

// The tiles a camera needs: leaves (drawn) and all their ancestors.
struct Selection {
  std::vector<TileKey> leaves, ancestors;
};
[[nodiscard]] Selection select_tiles(const StreamCamera& camera, const StreamParams& params);

// Adversarial camera paths at 60 frames per second, over the point (lat, lon) in degrees.
enum class PathKind { descent, low_flight, rapid_turns, teleport, ground_walk };
[[nodiscard]] std::vector<StreamCamera> make_path(PathKind kind, double radius_m, double lat_deg = 20.0, double lon_deg = 30.0);
[[nodiscard]] const char* path_name(PathKind kind);

}  // namespace planet::world
