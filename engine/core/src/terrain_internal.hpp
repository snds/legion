#pragma once
#include <string>
#include <vector>
namespace planet::detail {
// Shared bounded partition validation; no source heights or exact overlays.
std::vector<unsigned> terrain_partition_indices(unsigned resolution, const std::vector<std::string>& keys);
}
