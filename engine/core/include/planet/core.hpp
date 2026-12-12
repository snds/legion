#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace planet {

// Toolchain scaffold only: this type is not a complete physical planet recipe.
struct Configuration {
  std::string seed = "1847";
  double radius_metres = 6'371'000.0;
};

enum class ConfigurationError {
  empty_seed,
  seed_too_long,
  seed_contains_nul,
  invalid_radius,
};

[[nodiscard]] std::string_view version() noexcept;
[[nodiscard]] std::optional<ConfigurationError>
validate(const Configuration& configuration) noexcept;
[[nodiscard]] std::string_view message(ConfigurationError error) noexcept;

// FNV-1a over the exact seed bytes. Stable across endianness; not cryptographic.
// This is an identifier for smoke testing, not a terrain generator or unique ID.
[[nodiscard]] std::uint64_t seed_fingerprint(std::string_view seed) noexcept;

}  // namespace planet
