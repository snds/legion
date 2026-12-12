#include "planet/core.hpp"

#include <iostream>
#include <limits>
#include <source_location>
#include <string>
#include <string_view>

namespace {

int failures = 0;

void check(bool condition, std::string_view description,
           const std::source_location location = std::source_location::current()) {
  if (!condition) {
    std::cerr << location.file_name() << ':' << location.line() << ": " << description << '\n';
    ++failures;
  }
}

void check_error(const planet::Configuration& configuration, planet::ConfigurationError expected) {
  check(planet::validate(configuration) == expected, planet::message(expected));
}

}  // namespace

int main() {
  check(planet::version() == EXPECTED_CORE_VERSION, "linked core version matches CMake project version");
  check(!planet::validate({}), "default configuration is valid");

  // Fixed FNV-1a vectors catch changes in offset, prime, byte conversion or order.
  check(planet::seed_fingerprint("") == UINT64_C(0xcbf29ce484222325), "empty fingerprint vector");
  check(planet::seed_fingerprint("a") == UINT64_C(0xaf63dc4c8601ec8c), "single-byte fingerprint vector");
  check(planet::seed_fingerprint("hello") == UINT64_C(0xa430d84680aabd0b), "multi-byte fingerprint vector");
  const char high_byte[] = {static_cast<char>(0xff)};
  check(planet::seed_fingerprint(std::string_view(high_byte, 1)) == UINT64_C(0xaf64724c8602eb6e),
        "non-ASCII bytes are unsigned on every compiler");
  check(planet::seed_fingerprint("planet") == planet::seed_fingerprint(std::string("planet")),
        "fingerprint does not depend on string storage");

  planet::Configuration configuration;
  configuration.seed.clear();
  check_error(configuration, planet::ConfigurationError::empty_seed);
  configuration.seed.assign(256, 'x');
  check(!planet::validate(configuration), "256-byte seed is permitted");
  configuration.seed.push_back('x');
  check_error(configuration, planet::ConfigurationError::seed_too_long);
  configuration.seed = std::string("a\0b", 3);
  check_error(configuration, planet::ConfigurationError::seed_contains_nul);
  configuration.seed = "valid";
  for (const double radius : {0.0, -1.0, std::numeric_limits<double>::infinity(),
                             -std::numeric_limits<double>::infinity(),
                             std::numeric_limits<double>::quiet_NaN()}) {
    configuration.radius_metres = radius;
    check_error(configuration, planet::ConfigurationError::invalid_radius);
  }
  configuration.radius_metres = 1.0;
  check(!planet::validate(configuration), "positive finite radius is permitted");
  if (failures != 0) return 1;
  std::cout << "Core API, linked version, fingerprint vectors and validation passed.\n";
  return 0;
}
