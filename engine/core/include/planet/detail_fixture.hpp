#pragma once
// A fixed set of detail tiles, inputs and reference heights for checking a GPU port of
// shape_height_gpu (core/shaders). planet-detail-fixture writes it for
// scripts/check-detail-shader.py; the Unreal host runs it on the editor's GPU.
#include "planet/detail_shape.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace planet::world {

struct DetailFixture {
  std::vector<GpuTileFrame> frames;
  std::vector<std::uint32_t> levels, planted;  // planted: level-20 tiles forced onto the direct path.
  std::vector<double> spacing_m;                // Vertex spacing at each tile's level.
  std::vector<float> inputs;                    // 4 per vertex: offsets from the tile-centre inputs.
  std::vector<double> reference;                // Double reference height per vertex.
  std::vector<float> cpu_float;                 // C++ float mirror, above h_ref.
  [[nodiscard]] std::size_t vertices_per_tile() const;
};

// Bakes a small master (12,000 cells, 300 Myr, 64 per face) and samples per_level tiles at
// levels 0, 4, 8, 12, 15, 16, 18 and 20, plus per_level planted level-20 tiles.
[[nodiscard]] DetailFixture make_detail_fixture(int per_level = 6);

struct DetailLevelError {
  double height_m = 0, slope = 0, vs_cpu_float_m = 0;
};
struct DetailCheck {
  std::map<int, DetailLevelError> levels;
  double planted_slope = 0;
  bool ok = false;
  [[nodiscard]] std::string json() const;
};
// Holds GPU heights (above each tile's h_ref, in fixture vertex order) to the reference with
// the limits of scripts/check-detail-shader.py; mirror_tolerance_m applies from level 16 on
// (0.1 mm under strict IEEE compilers; pass a negative value to skip it on fast-math GPUs).
[[nodiscard]] DetailCheck check_detail_fixture(const DetailFixture& fixture, const std::vector<float>& gpu,
                                               double mirror_tolerance_m = 1e-4);

}  // namespace planet::world
