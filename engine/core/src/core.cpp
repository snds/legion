#include "planet/core.hpp"

#include <cmath>

namespace planet {

std::string_view version() noexcept {
  return PLANET_CORE_VERSION;
}

std::optional<ConfigurationError> validate(const Configuration& configuration) noexcept {
  if (configuration.seed.empty()) return ConfigurationError::empty_seed;
  if (configuration.seed.size() > 256) return ConfigurationError::seed_too_long;
  if (configuration.seed.find('\0') != std::string::npos)
    return ConfigurationError::seed_contains_nul;
  if (!std::isfinite(configuration.radius_metres) || configuration.radius_metres <= 0.0)
    return ConfigurationError::invalid_radius;
  return std::nullopt;
}

std::string_view message(ConfigurationError error) noexcept {
  switch (error) {
    case ConfigurationError::empty_seed: return "seed must not be empty";
    case ConfigurationError::seed_too_long: return "seed must contain at most 256 bytes";
    case ConfigurationError::seed_contains_nul: return "seed must not contain a NUL byte";
    case ConfigurationError::invalid_radius: return "radius must be finite and greater than zero metres";
  }
  return "unknown configuration error";
}

std::uint64_t seed_fingerprint(std::string_view seed) noexcept {
  std::uint64_t value = UINT64_C(14695981039346656037);
  for (const char byte : seed) {
    value ^= static_cast<unsigned char>(byte);
    value *= UINT64_C(1099511628211);
  }
  return value;
}

}  // namespace planet
