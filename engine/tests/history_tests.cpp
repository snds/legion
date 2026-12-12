#include "planet/history.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <numbers>
#include <source_location>
#include <stdexcept>
#include <string>

namespace {
int failures = 0;
constexpr double pi = std::numbers::pi_v<double>;
void check(bool condition, std::string_view description,
           const std::source_location location = std::source_location::current()) {
  if (!condition) {
    std::cerr << location.file_name() << ':' << location.line() << ": " << description << '\n';
    ++failures;
  }
}
void near(double actual, double expected, double relative = 2e-12,
          const std::source_location location = std::source_location::current()) {
  const double tolerance = relative * std::max(1.0, std::abs(expected));
  if (!std::isfinite(actual) || std::abs(actual - expected) > tolerance) {
    std::cerr << location.file_name() << ':' << location.line() << ": expected " << expected
              << ", actual " << actual << ", tolerance " << tolerance << '\n';
    ++failures;
  }
}
void invalid(const std::function<void()>& action) {
  try { action(); check(false, "invalid argument was accepted"); }
  catch (const std::invalid_argument&) {}
}
const planet::MaterialEvent* find_event(const planet::StripHistory& h, std::string_view name) {
  auto found = std::find_if(h.events.begin(), h.events.end(), [&](const auto& e) { return e.kind == name; });
  return found == h.events.end() ? nullptr : &*found;
}
void validate_history(const planet::StripHistory& h) {
  const double radius = h.recipe.radius_m;
  for (const auto& snapshot : h.snapshots) {
    near(snapshot.elapsed_seconds, snapshot.time_myr * 31'557'600'000'000.0);
    double area_sum = 0.0, volume_sum = 0.0;
    for (const auto& state : snapshot.parcels) {
      check(state.id < h.parcels.size(), "snapshot references a real parcel");
      const auto& parcel = h.parcels[state.id];
      check(parcel.birth_end_myr <= snapshot.time_myr, "all material exists before it is displayed");
      check(parcel.birth_start_myr <= parcel.birth_time_myr && parcel.birth_time_myr <= parcel.birth_end_myr,
            "mean birth date is inside formation interval");
      check(state.area_m2 > 0.0 && state.thickness_m > 0.0, "only positive surviving material is present");
      // Independent spherical surface integral and material volume, not production helper calls.
      const double width = state.longitude_end_rad - state.longitude_start_rad;
      const double area = radius * radius * width *
                          (std::sin(h.recipe.half_latitude_rad) - std::sin(-h.recipe.half_latitude_rad));
      near(state.area_m2, area);
      near(state.volume_m3, area * state.thickness_m);
      const auto xyz = state.centroid_unit;
      near(xyz[0] * xyz[0] + xyz[1] * xyz[1] + xyz[2] * xyz[2], 1.0);
      const double longitude = (state.longitude_start_rad + state.longitude_end_rad) / 2.0 + h.frame_longitude_rad;
      near(xyz[0], std::cos(longitude)); near(xyz[1], std::sin(longitude)); near(xyz[2], 0.0);
      area_sum += area; volume_sum += area * state.thickness_m;
    }
    const auto& l = snapshot.ledger;
    near(l.present_area_m2, area_sum); near(l.present_volume_m3, volume_sum);
    near(area_sum, l.initial_area_m2 + l.created_area_m2 - l.removed_area_m2 + l.deformation_area_delta_m2);
    near(volume_sum, l.initial_volume_m3 + l.created_volume_m3 - l.removed_volume_m3);
    check(std::abs(l.area_residual_m2) <= 2e-12 * l.initial_area_m2, "area closure residual bounded");
    check(std::abs(l.volume_residual_m3) <= 2e-12 * l.initial_volume_m3, "volume closure residual bounded");
  }
  double source_area = 0.0, sink_area = 0.0, deformation_area = 0.0;
  double source_volume = 0.0, sink_volume = 0.0;
  double previous_end = -1.0;
  for (const auto& e : h.events) {
    check(e.end_time_myr >= e.start_time_myr && e.end_time_myr >= previous_end, "events ordered with valid intervals");
    previous_end = e.end_time_myr;
    if (e.kind == "oceanic_creation") { source_area += e.area_delta_m2; source_volume += e.volume_delta_m3; }
    if (e.kind == "oceanic_removal") { sink_area -= e.area_delta_m2; sink_volume -= e.volume_delta_m3; }
    if (e.kind == "continental_deformation") { deformation_area += e.area_delta_m2; near(e.volume_delta_m3, 0.0); }
  }
  const auto& l = h.snapshots.back().ledger;
  near(l.created_area_m2, source_area); near(l.removed_area_m2, sink_area);
  near(l.deformation_area_delta_m2, deformation_area);
  near(l.created_volume_m3, source_volume); near(l.removed_volume_m3, sink_volume);
}
void math_cases() {
  const auto rotated = planet::rotate_about_axis({1, 0, 0}, {0, 0, 1}, pi / 2.0);
  near(rotated[0], 0); near(rotated[1], 1); near(rotated[2], 0);
  const auto negative = planet::rotate_about_axis({1, 0, 0}, {0, 0, 1}, -pi / 2.0);
  near(negative[1], -1); // Reject the plausible-looking reversed cross product.
  const auto pole = planet::rotate_about_axis({0, 0, 2}, {0, 0, 1}, 1.23);
  near(pole[0], 0); near(pole[1], 0); near(pole[2], 2);
  const auto arbitrary = planet::rotate_about_axis({1, 0, 0}, {1 / std::sqrt(3.0), 1 / std::sqrt(3.0), 1 / std::sqrt(3.0)}, 2.0 * pi / 3.0);
  near(arbitrary[0], 0); near(arbitrary[1], 1); near(arbitrary[2], 0);
  const auto identity = planet::rotate_about_axis({2, 3, 4}, {0, 1, 0}, 0.0);
  near(identity[0], 2); near(identity[1], 3); near(identity[2], 4);
  const auto first = planet::rotate_about_axis({2, -3, 4}, {0, 0, 1}, 0.3);
  const auto second = planet::rotate_about_axis(first, {0, 0, 1}, 0.7);
  const auto combined = planet::rotate_about_axis({2, -3, 4}, {0, 0, 1}, 1.0);
  for (unsigned i = 0; i < 3; ++i) near(second[i], combined[i]);
  near(planet::spherical_strip_area(1000, pi / 6, 0.2), 200'000);
  near(planet::spherical_strip_area(1000, pi / 6, 0.01), 10'000);
  near(planet::spherical_strip_area(1000, pi / 2, 2.0 * pi), 4'000'000 * pi);
  near(planet::spherical_strip_area(1000, pi / 6, 0), 0);
  invalid([] { (void)planet::rotate_about_axis({1, 0, 0}, {0, 0, 2}, 1.0); });
  invalid([] { (void)planet::rotate_about_axis({1, 0, 0}, {0, 0, 1}, std::numeric_limits<double>::quiet_NaN()); });
  invalid([] {
    const double large = std::numeric_limits<double>::max();
    const double axis = 1.0 / std::sqrt(3.0);
    (void)planet::rotate_about_axis({large, large, large}, {axis, axis, axis}, 2.0);
  });
  invalid([] { (void)planet::spherical_strip_area(1000, -0.1, 0.2); });
  invalid([] { (void)planet::spherical_strip_area(1000, 0.1, -0.2); });
}
void mechanism_cases() {
  for (auto scenario : {planet::Scenario::spreading, planet::Scenario::subduction, planet::Scenario::collision,
                        planet::Scenario::transform, planet::Scenario::rift}) {
    planet::StripRecipe recipe; recipe.scenario = scenario;
    const auto h = planet::compile(recipe);
    validate_history(h);
    const auto& begin = h.snapshots.front(); const auto& end = h.snapshots.back();
    const double time = recipe.steps * recipe.dt_myr;
    const double displacement = recipe.boundary_speed_cm_per_yr * 10'000 * time;
    const double added_area = 2.0 * recipe.radius_m * std::sin(recipe.half_latitude_rad) * displacement;
    if (scenario == planet::Scenario::spreading) {
      near(end.ledger.created_area_m2, added_area);
      near(end.ledger.created_volume_m3, added_area * recipe.oceanic_thickness_m);
      near(end.signed_normal_displacement_m, displacement);
      check(end.parcels[0].longitude_start_rad < begin.parcels[0].longitude_start_rad, "west flank moves west");
      check(end.parcels[recipe.cells - 1].longitude_start_rad > begin.parcels[recipe.cells - 1].longitude_start_rad, "east flank moves east");
      check(h.parcels.size() == recipe.cells + 2 * recipe.steps, "continuous sources have two cohorts each step");
      near(h.parcels[recipe.cells].birth_start_myr, 0); near(h.parcels[recipe.cells].birth_end_myr, 0.5);
      near(h.parcels[recipe.cells].birth_time_myr, 0.25);
    } else if (scenario == planet::Scenario::subduction) {
      near(end.ledger.removed_area_m2, added_area);
      near(end.signed_normal_displacement_m, -displacement);
      check(end.parcels.size() < begin.parcels.size(), "subduction consumes oceanic parcels");
      check(end.parcels[0].longitude_start_rad > begin.parcels[0].longitude_start_rad, "ocean moves toward stationary trench");
      check(std::any_of(end.parcels.begin(), end.parcels.end(), [&](const auto& p) {
        return p.volume_m3 < h.parcels[p.id].reference_volume_m3 * 0.99;
      }), "subduction retains a partially consumed parcel");
    } else if (scenario == planet::Scenario::collision) {
      near(end.ledger.present_area_m2, begin.ledger.present_area_m2 - added_area);
      near(end.ledger.present_volume_m3, begin.ledger.present_volume_m3);
      near(end.signed_normal_displacement_m, -displacement);
      check(end.parcels.front().thickness_m > begin.parcels.front().thickness_m, "shortening thickens");
    } else if (scenario == planet::Scenario::transform) {
      near(end.ledger.present_area_m2, begin.ledger.present_area_m2);
      near(end.ledger.present_volume_m3, begin.ledger.present_volume_m3);
      near(end.signed_shear_displacement_m, displacement); near(end.signed_normal_displacement_m, 0);
      near(end.parcels[0].longitude_start_rad - begin.parcels[0].longitude_start_rad, displacement / recipe.radius_m);
      check(h.events.empty(), "rigid shear exchanges no material");
    } else {
      const double breakup = recipe.initial_width_rad * recipe.radius_m * (recipe.breakup_stretch - 1.0) /
                             (recipe.boundary_speed_cm_per_yr * 10'000.0);
      const auto* event = find_event(h, "prescribed_breakup");
      check(event != nullptr, "rift reaches authored breakup threshold");
      if (event) near(event->end_time_myr, breakup);
      near(end.ledger.deformation_area_delta_m2, begin.ledger.present_area_m2 * (recipe.breakup_stretch - 1.0));
      near(end.parcels[0].thickness_m, recipe.continental_thickness_m / recipe.breakup_stretch);
      near(end.parcels[0].volume_m3, begin.parcels[0].volume_m3);
      near(h.parcels[recipe.cells].birth_start_myr, breakup);
      check(end.ledger.created_volume_m3 > 0, "oceanic material only added after breakup");
    }
    auto zero = recipe; zero.boundary_speed_cm_per_yr = 0;
    const auto still = planet::compile(zero); validate_history(still);
    near(still.snapshots.back().ledger.present_area_m2, still.snapshots.front().ledger.present_area_m2);
    near(still.snapshots.back().ledger.present_volume_m3, still.snapshots.front().ledger.present_volume_m3);
    check(still.events.empty(), "zero motion creates no events");
    for (unsigned i = 0; i < recipe.cells; ++i) {
      near(still.snapshots.back().parcels[i].longitude_start_rad, still.snapshots.front().parcels[i].longitude_start_rad);
      near(still.snapshots.back().parcels[i].thickness_m, still.snapshots.front().parcels[i].thickness_m);
    }
    auto finer = recipe; finer.steps *= 2; finer.dt_myr /= 2;
    auto refined = recipe; refined.cells *= 2;
    const auto hf = planet::compile(finer); const auto hr = planet::compile(refined);
    validate_history(hf); validate_history(hr);
    near(hf.snapshots.back().ledger.present_area_m2, end.ledger.present_area_m2);
    near(hf.snapshots.back().ledger.present_volume_m3, end.ledger.present_volume_m3);
    near(hr.snapshots.back().ledger.present_area_m2, end.ledger.present_area_m2);
    near(hr.snapshots.back().ledger.present_volume_m3, end.ledger.present_volume_m3);
    // Weighted material age is independent of discretization for the exact linear source.
    auto age_moment = [](const auto& history) {
      double moment = 0.0;
      for (const auto& p : history.snapshots.back().parcels)
        moment += p.volume_m3 * (history.snapshots.back().time_myr - history.parcels[p.id].birth_time_myr);
      return moment;
    };
    near(age_moment(hf), age_moment(h)); near(age_moment(hr), age_moment(h));
  }
  planet::StripRecipe long_run; long_run.scenario = planet::Scenario::subduction; long_run.steps = 20; long_run.dt_myr = 5;
  const auto sub = planet::compile(long_run); validate_history(sub);
  check(sub.snapshots.back().parcels.empty(), "exhaustion ends exactly at zero inventory");
  const auto* exhausted = find_event(sub, "oceanic_inventory_exhausted");
  check(exhausted != nullptr, "exhaustion is an explicit event");
  if (exhausted) near(exhausted->end_time_myr, long_run.radius_m * long_run.initial_width_rad / 50'000);
  near(sub.snapshots.back().normal_rate_m_per_myr, 0);
  near(sub.snapshots.back().ledger.removed_volume_m3, sub.snapshots.front().ledger.initial_volume_m3);
  long_run.scenario = planet::Scenario::collision;
  const auto col = planet::compile(long_run); validate_history(col);
  check(find_event(col, "prescribed_shortening_limit") != nullptr, "shortening limit is explicit");
  near(col.snapshots.back().normal_rate_m_per_myr, 0);
  near(col.snapshots.back().parcels[0].thickness_m, long_run.continental_thickness_m / long_run.collision_min_width_fraction);
  // An exact halving/doubling test independent of the default Earth fixture.
  planet::StripRecipe half; half.scenario = planet::Scenario::collision; half.steps = 1; half.dt_myr = 1;
  half.radius_m = 100'000; half.initial_width_rad = 0.2; half.boundary_speed_cm_per_yr = 1;
  auto halved = planet::compile(half); near(halved.snapshots.back().parcels[0].thickness_m, 70'000);
  half.scenario = planet::Scenario::rift; half.breakup_stretch = 3;
  half.boundary_speed_cm_per_yr = 2;
  auto doubled = planet::compile(half); near(doubled.snapshots.back().parcels[0].thickness_m, 17'500);
}
void contract_cases() {
  planet::StripRecipe r;
  check(!planet::validate(r), "default recipe valid");
  const auto baseline = planet::recipe_fingerprint(r);
  const auto stable_json = planet::history_json(planet::compile(r));
  check(stable_json == planet::history_json(planet::compile(r)), "complete history byte reproducibility");
  const auto changed = [&](const std::function<void(planet::StripRecipe&)>& change) {
    auto other = r; change(other);
    check(planet::recipe_fingerprint(other) != baseline, "full recipe change alters identity");
  };
  changed([](auto& x) { x.seed = "1848"; }); changed([](auto& x) { x.scenario = planet::Scenario::rift; });
  changed([](auto& x) { ++x.steps; }); changed([](auto& x) { ++x.cells; });
  for (double planet::StripRecipe::* field : {&planet::StripRecipe::dt_myr, &planet::StripRecipe::radius_m,
       &planet::StripRecipe::half_latitude_rad, &planet::StripRecipe::initial_width_rad,
       &planet::StripRecipe::boundary_speed_cm_per_yr, &planet::StripRecipe::oceanic_thickness_m,
       &planet::StripRecipe::continental_thickness_m, &planet::StripRecipe::oceanic_density_kg_m3,
       &planet::StripRecipe::continental_density_kg_m3, &planet::StripRecipe::initial_oceanic_age_myr,
       &planet::StripRecipe::initial_continental_age_myr, &planet::StripRecipe::breakup_stretch,
       &planet::StripRecipe::collision_min_width_fraction}) {
    changed([&](auto& x) { x.*field *= 1.001; });
    for (double value : {std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
      auto bad = r; bad.*field = value;
      check(planet::validate(bad).has_value(), "each floating recipe field rejects nonfinite input");
      invalid([&] { (void)planet::compile(bad); });
    }
  }
  const auto reject = [&](const std::function<void(planet::StripRecipe&)>& change) {
    auto bad = r; change(bad); check(planet::validate(bad).has_value(), "invalid recipe rejected");
    invalid([&] { (void)planet::compile(bad); });
  };
  reject([](auto& x) { x.steps = 0; }); reject([](auto& x) { x.steps = 129; });
  reject([](auto& x) { x.cells = 1; }); reject([](auto& x) { x.cells = 65; });
  reject([](auto& x) { x.dt_myr = 0; }); reject([](auto& x) { x.dt_myr = 5.01; });
  reject([](auto& x) { x.steps = 128; x.dt_myr = 1; });
  reject([](auto& x) { x.boundary_speed_cm_per_yr = -1; });
  reject([](auto& x) { x.seed.clear(); }); reject([](auto& x) { x.seed = "a\nb"; });
  reject([](auto& x) { x.radius_m = 1000; x.steps = 100; x.dt_myr = 1; });
  reject([](auto& x) { x.scenario = static_cast<planet::Scenario>(99); });
  auto escaped = r; escaped.seed = "quote\" slash\\";
  check(planet::history_json(planet::compile(escaped)).find("quote\\\" slash\\\\") != std::string::npos, "seed JSON escaped");
  auto large = r; large.steps = 128; large.cells = 64; large.dt_myr = 0.5;
  const auto large_history = planet::compile(large); validate_history(large_history);
  const auto large_json = planet::history_json(large_history);
  check(large_json.size() < planet::max_history_json_bytes, "maximum parcel/output dimensions fit 8 MiB cap");
  std::cout << "Maximum spreading history: " << large_json.size() << " bytes.\n";
  auto odd = r; odd.cells = 3; validate_history(planet::compile(odd));
}
} // namespace
int main() {
  math_cases(); mechanism_cases(); contract_cases();
  if (failures) return 1;
  std::cout << "History math, mechanisms, exact event splits, conservation, refinement and validation passed.\n";
}
