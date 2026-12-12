#include "planet/history.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <numbers>
#include <sstream>
#include <stdexcept>

namespace planet {
namespace {
constexpr double pi = std::numbers::pi_v<double>;
constexpr Vector3 polar_axis{0.0, 0.0, 1.0};

std::ostringstream json_stream() {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::setprecision(std::numeric_limits<double>::max_digits10);
  return out;
}
std::string quote(std::string_view text) {
  std::string result = "\"";
  constexpr char digits[] = "0123456789abcdef";
  for (unsigned char ch : text) {
    if (ch == '"' || ch == '\\') { result += '\\'; result += static_cast<char>(ch); }
    else if (ch < 0x20 || ch >= 0x7f) {
      result += "\\u00"; result += digits[ch >> 4]; result += digits[ch & 15];
    } else result += static_cast<char>(ch);
  }
  return result + '"';
}
bool within(double x, double low, double high) {
  return std::isfinite(x) && x >= low && x <= high;
}
double angular_speed(const StripRecipe& r) {
  // 1 cm/year * 1e6 years/Myr * .01 m/cm = 10000 m/Myr.
  return r.boundary_speed_cm_per_yr * 10'000.0 / r.radius_m;
}
double frame_longitude(const StripRecipe& r) {
  // Seed selects only a rigid orientation, not stochastic geological detail.
  return static_cast<double>(seed_fingerprint(r.seed) % 1'000'000) * (2.0 * pi / 1'000'000.0);
}
struct InitialInterval { double start; double end; int side; };
std::vector<InitialInterval> initial_intervals(const StripRecipe& r) {
  std::vector<InitialInterval> intervals;
  intervals.reserve(r.cells);
  if (r.scenario == Scenario::subduction) {
    for (unsigned i = 0; i < r.cells; ++i)
      intervals.push_back({r.initial_width_rad * (static_cast<double>(i) / r.cells - 1.0),
                           r.initial_width_rad * (static_cast<double>(i + 1) / r.cells - 1.0), 1});
  } else {
    // Split at the boundary even for odd cell counts. No cell straddles the ridge.
    const unsigned left_count = r.cells / 2;
    const unsigned right_count = r.cells - left_count;
    for (unsigned i = 0; i < left_count; ++i)
      intervals.push_back({0.5 * r.initial_width_rad * (static_cast<double>(i) / left_count - 1.0),
                           0.5 * r.initial_width_rad * (static_cast<double>(i + 1) / left_count - 1.0), -1});
    for (unsigned i = 0; i < right_count; ++i)
      intervals.push_back({0.5 * r.initial_width_rad * static_cast<double>(i) / right_count,
                           0.5 * r.initial_width_rad * static_cast<double>(i + 1) / right_count, 1});
  }
  return intervals;
}
void write_ledger(std::ostream& out, const MaterialLedger& l) {
  out << "{\"initial_area_m2\":" << l.initial_area_m2
      << ",\"created_area_m2\":" << l.created_area_m2
      << ",\"removed_area_m2\":" << l.removed_area_m2
      << ",\"deformation_area_delta_m2\":" << l.deformation_area_delta_m2
      << ",\"present_area_m2\":" << l.present_area_m2
      << ",\"area_residual_m2\":" << l.area_residual_m2
      << ",\"initial_volume_m3\":" << l.initial_volume_m3
      << ",\"created_volume_m3\":" << l.created_volume_m3
      << ",\"removed_volume_m3\":" << l.removed_volume_m3
      << ",\"present_volume_m3\":" << l.present_volume_m3
      << ",\"volume_residual_m3\":" << l.volume_residual_m3 << '}';
}
} // namespace

std::string_view name(Scenario scenario) noexcept {
  switch (scenario) {
    case Scenario::spreading: return "spreading";
    case Scenario::subduction: return "subduction";
    case Scenario::collision: return "collision";
    case Scenario::transform: return "transform";
    case Scenario::rift: return "rift";
  }
  return "invalid";
}
std::optional<Scenario> scenario_from_name(std::string_view value) noexcept {
  for (Scenario s : {Scenario::spreading, Scenario::subduction, Scenario::collision,
                     Scenario::transform, Scenario::rift})
    if (name(s) == value) return s;
  return std::nullopt;
}
std::optional<std::string> validate(const StripRecipe& r) {
  if (!scenario_from_name(name(r.scenario))) return "invalid scenario";
  if (auto error = validate(Configuration{r.seed, r.radius_m})) return std::string(message(*error));
  for (unsigned char c : r.seed)
    if (c < 0x20 || c > 0x7e) return "compile seed must contain printable ASCII bytes";
  if (r.steps < 1 || r.steps > 128) return "steps must be in [1,128]";
  if (r.cells < 2 || r.cells > 64) return "cells must be in [2,64]";
  if (!within(r.dt_myr, 0.001, 5.0)) return "dt-myr must be finite and in [0.001,5]";
  if (r.dt_myr * r.steps > 100.0) return "duration must not exceed 100 Myr";
  if (!within(r.radius_m, 1'000.0, 100'000'000.0)) return "radius_m must be in [1000,100000000]";
  if (!within(r.half_latitude_rad, 0.001, pi / 3.0)) return "half_latitude_rad must be in [0.001,pi/3]";
  if (!within(r.initial_width_rad, 0.01, 1.0)) return "initial_width_rad must be in [0.01,1]";
  if (!within(r.boundary_speed_cm_per_yr, 0.0, 20.0)) return "boundary_speed_cm_per_yr must be in [0,20] with scenario-prescribed sign";
  for (double h : {r.oceanic_thickness_m, r.continental_thickness_m})
    if (!within(h, 100.0, 100'000.0)) return "crust thickness must be in [100,100000] metres";
  for (double density : {r.oceanic_density_kg_m3, r.continental_density_kg_m3})
    if (!within(density, 1'000.0, 5'000.0)) return "material density must be in [1000,5000] kg/m3";
  for (double age : {r.initial_oceanic_age_myr, r.initial_continental_age_myr})
    if (!within(age, 0.0, 4'500.0)) return "initial material age must be in [0,4500] Myr";
  if (!within(r.breakup_stretch, 1.01, 4.0)) return "breakup_stretch must be in [1.01,4]";
  if (!within(r.collision_min_width_fraction, 0.1, 1.0)) return "collision_min_width_fraction must be in [0.1,1]";
  if ((r.scenario == Scenario::spreading || r.scenario == Scenario::rift) &&
      r.initial_width_rad + angular_speed(r) * r.steps * r.dt_myr > pi)
    return "opening would exceed the non-wrapping strip domain (pi radians)";
  return std::nullopt;
}
std::string recipe_json(const StripRecipe& r) {
  if (auto error = validate(r)) throw std::invalid_argument(*error);
  auto out = json_stream();
  out << "{\"schema_version\":" << quote(history_schema_version)
      << ",\"model_version\":" << quote(strip_model_version)
      << ",\"core_version\":" << quote(version())
      << ",\"scenario\":" << quote(name(r.scenario)) << ",\"seed\":" << quote(r.seed)
      << ",\"steps\":" << r.steps << ",\"cells\":" << r.cells << ",\"dt_myr\":" << r.dt_myr
      << ",\"radius_m\":" << r.radius_m << ",\"half_latitude_rad\":" << r.half_latitude_rad
      << ",\"initial_width_rad\":" << r.initial_width_rad
      << ",\"boundary_speed_cm_per_yr\":" << r.boundary_speed_cm_per_yr
      << ",\"oceanic_thickness_m\":" << r.oceanic_thickness_m
      << ",\"continental_thickness_m\":" << r.continental_thickness_m
      << ",\"oceanic_density_kg_m3\":" << r.oceanic_density_kg_m3
      << ",\"continental_density_kg_m3\":" << r.continental_density_kg_m3
      << ",\"initial_oceanic_age_myr\":" << r.initial_oceanic_age_myr
      << ",\"initial_continental_age_myr\":" << r.initial_continental_age_myr
      << ",\"breakup_stretch\":" << r.breakup_stretch
      << ",\"collision_min_width_fraction\":" << r.collision_min_width_fraction
      << ",\"euler_axis_unit\":[0,0,1],\"frame_longitude_rad\":" << frame_longitude(r)
      << ",\"seconds_per_myr\":" << seconds_per_myr << '}';
  return out.str();
}
std::string recipe_fingerprint(const StripRecipe& r) {
  std::ostringstream out;
  out << "fnv1a64-" << std::hex << std::setfill('0') << std::setw(16)
      << seed_fingerprint(recipe_json(r));
  return out.str();
}
Vector3 rotate_about_axis(Vector3 p, Vector3 axis, double angle) {
  double axis_norm2 = 0.0;
  for (unsigned i = 0; i < 3; ++i) {
    if (!std::isfinite(p[i]) || !std::isfinite(axis[i]))
      throw std::invalid_argument("rotation coordinates must be finite");
    axis_norm2 += axis[i] * axis[i];
  }
  if (!std::isfinite(angle) || std::abs(axis_norm2 - 1.0) > 1e-12)
    throw std::invalid_argument("rotation requires a finite angle and unit axis");
  const double c = std::cos(angle), s = std::sin(angle);
  const double dot = p[0] * axis[0] + p[1] * axis[1] + p[2] * axis[2];
  const Vector3 cross{axis[1] * p[2] - axis[2] * p[1],
                      axis[2] * p[0] - axis[0] * p[2],
                      axis[0] * p[1] - axis[1] * p[0]};
  Vector3 rotated{};
  for (unsigned i = 0; i < 3; ++i) {
    rotated[i] = c * p[i] + s * cross[i] + (1.0 - c) * dot * axis[i];
    if (!std::isfinite(rotated[i])) throw std::invalid_argument("rotation arithmetic overflow");
  }
  return rotated;
}
double spherical_strip_area(double radius, double phi, double width) {
  if (!std::isfinite(radius) || radius <= 0.0 || !within(phi, 0.0, pi / 2.0) ||
      !within(width, 0.0, 2.0 * pi)) throw std::invalid_argument("invalid spherical strip geometry");
  const double area = 2.0 * radius * radius * std::sin(phi) * width;
  if (!std::isfinite(area)) throw std::invalid_argument("spherical strip area overflow");
  return area;
}

StripHistory compile(const StripRecipe& r) {
  if (auto error = validate(r)) throw std::invalid_argument(*error);
  StripHistory history{r, recipe_fingerprint(r), frame_longitude(r), {}, {}, {}};
  const auto intervals = initial_intervals(r);
  const double omega = angular_speed(r);
  const double area_per_rad = spherical_strip_area(r.radius_m, r.half_latitude_rad, 1.0);
  const bool ocean = r.scenario == Scenario::spreading || r.scenario == Scenario::subduction;
  const double initial_h = ocean ? r.oceanic_thickness_m : r.continental_thickness_m;
  const double initial_age = ocean ? r.initial_oceanic_age_myr : r.initial_continental_age_myr;
  const double density = ocean ? r.oceanic_density_kg_m3 : r.continental_density_kg_m3;
  const double initial_area = area_per_rad * r.initial_width_rad;
  const double initial_volume = initial_area * initial_h;
  const double infinity = std::numeric_limits<double>::infinity();
  const double breakup_time = omega > 0.0 ? r.initial_width_rad * (r.breakup_stretch - 1.0) / omega : infinity;
  const double shortening_limit_time = omega > 0.0 ? r.initial_width_rad * (1.0 - r.collision_min_width_fraction) / omega : infinity;
  const double exhaustion_time = omega > 0.0 ? r.initial_width_rad / omega : infinity;
  const double end_time = r.steps * r.dt_myr;
  for (unsigned i = 0; i < intervals.size(); ++i) {
    const double area = area_per_rad * (intervals[i].end - intervals[i].start);
    history.parcels.push_back({i, ocean ? "oceanic" : "continental", -initial_age,
                               -initial_age, -initial_age, density, area, area * initial_h});
  }
  // Transition times are solved before stepping; crossing a transition never clamps an overshot state.
  if (r.scenario == Scenario::rift && breakup_time <= end_time)
    history.events.push_back({"prescribed_breakup", breakup_time, breakup_time, {}, 0.0, 0.0});
  if (r.scenario == Scenario::collision && shortening_limit_time <= end_time)
    history.events.push_back({"prescribed_shortening_limit", shortening_limit_time, shortening_limit_time, {}, 0.0, 0.0});
  if (r.scenario == Scenario::subduction && exhaustion_time <= end_time)
    history.events.push_back({"oceanic_inventory_exhausted", exhaustion_time, exhaustion_time, {}, 0.0, 0.0});

  // Each creation cohort has two sides, and exact start/end dates. Its mean age is not
  // misrepresented as an instantaneous birth of all material at an output timestep.
  struct Cohort { unsigned id; double begin; double end; int side; };
  std::vector<Cohort> cohorts;
  for (unsigned step = 0; step <= r.steps; ++step) {
    const double time = step * r.dt_myr;
    const double previous = step == 0 ? 0.0 : (step - 1) * r.dt_myr;
    if (step > 0 && omega > 0.0 && (r.scenario == Scenario::spreading || r.scenario == Scenario::rift)) {
      const double source_start = r.scenario == Scenario::rift ? breakup_time : 0.0;
      const double begin = std::max(previous, source_start);
      if (time > begin) {
        const double area = area_per_rad * 0.5 * omega * (time - begin);
        for (int side : {-1, 1}) {
          const unsigned id = static_cast<unsigned>(history.parcels.size());
          history.parcels.push_back({id, "oceanic", 0.5 * (begin + time), begin, time,
                                    r.oceanic_density_kg_m3, area, area * r.oceanic_thickness_m});
          cohorts.push_back({id, begin, time, side});
          history.events.push_back({"oceanic_creation", begin, time, id, area, area * r.oceanic_thickness_m});
        }
      }
    }
    if (step > 0 && r.scenario == Scenario::subduction && omega > 0.0) {
      for (unsigned id = 0; id < intervals.size(); ++id) {
        const double consume_start = -intervals[id].end / omega;
        const double consume_end = -intervals[id].start / omega;
        const double begin = std::max(previous, consume_start);
        const double end = std::min(time, consume_end);
        if (end > begin) {
          const double area = area_per_rad * omega * (end - begin);
          history.events.push_back({"oceanic_removal", begin, end, id, -area, -area * initial_h});
        }
      }
    }
    Snapshot snapshot;
    snapshot.index = step;
    snapshot.time_myr = time;
    snapshot.elapsed_seconds = time * seconds_per_myr;
    snapshot.relative_displacement_m = omega * time * r.radius_m;
    snapshot.phase = std::string(name(r.scenario));
    double deform_scale = 1.0;
    double shift_time = time;
    if (r.scenario == Scenario::collision) {
      const double deform_time = time < shortening_limit_time ? time : shortening_limit_time;
      deform_scale = time < shortening_limit_time ? 1.0 - omega * deform_time / r.initial_width_rad : r.collision_min_width_fraction;
      snapshot.relative_displacement_m = omega * deform_time * r.radius_m;
      if (time >= shortening_limit_time) snapshot.phase = "shortening_limit";
    } else if (r.scenario == Scenario::rift) {
      if (time < breakup_time) { deform_scale = 1.0 + omega * time / r.initial_width_rad; shift_time = 0.0; }
      else { deform_scale = r.breakup_stretch; shift_time = time - breakup_time; snapshot.phase = "post_breakup_spreading"; }
    } else if (r.scenario == Scenario::subduction && time >= exhaustion_time) {
      snapshot.phase = "inventory_exhausted";
      snapshot.relative_displacement_m = r.initial_width_rad * r.radius_m;
    }
    const double rate = omega * r.radius_m;
    if (r.scenario == Scenario::transform) {
      snapshot.signed_shear_displacement_m = snapshot.relative_displacement_m;
      snapshot.shear_rate_m_per_myr = rate;
    } else {
      const double sign = (r.scenario == Scenario::collision || r.scenario == Scenario::subduction) ? -1.0 : 1.0;
      snapshot.signed_normal_displacement_m = sign * snapshot.relative_displacement_m;
      snapshot.normal_rate_m_per_myr = sign * rate;
      if ((r.scenario == Scenario::collision && time >= shortening_limit_time) ||
          (r.scenario == Scenario::subduction && time >= exhaustion_time))
        snapshot.normal_rate_m_per_myr = 0.0;
    }
    const auto append_state = [&](unsigned id, double begin, double end, double volume, double h) {
      const double area = area_per_rad * (end - begin);
      const double midpoint = 0.5 * (begin + end);
      const Vector3 direction = rotate_about_axis({1.0, 0.0, 0.0}, polar_axis, midpoint + history.frame_longitude_rad);
      snapshot.parcels.push_back({id, begin, end, area, h, volume, direction});
    };
    for (unsigned id = 0; id < intervals.size(); ++id) {
      const auto& interval = intervals[id];
      const auto& parcel = history.parcels[id];
      double begin = interval.start, end = interval.end;
      double volume = parcel.reference_volume_m3;
      double h = initial_h;
      if (r.scenario == Scenario::subduction) {
        const double consume_end = omega > 0.0 ? -interval.start / omega : infinity;
        const double consume_start = omega > 0.0 ? -interval.end / omega : infinity;
        if (time >= consume_end) continue;
        begin += omega * time;
        end = time <= consume_start ? end + omega * time : 0.0;
        volume = area_per_rad * (end - begin) * h;
      } else if (r.scenario == Scenario::collision || r.scenario == Scenario::rift) {
        begin *= deform_scale; end *= deform_scale; h /= deform_scale;
        if (r.scenario == Scenario::rift) {
          const double shift = interval.side * 0.5 * omega * shift_time;
          begin += shift; end += shift;
        }
      } else {
        const double shift = omega * time * (r.scenario == Scenario::spreading ? interval.side * 0.5 : 1.0);
        begin += shift; end += shift;
      }
      append_state(id, begin, end, volume, h);
    }
    for (const auto& cohort : cohorts) {
      const double near = 0.5 * omega * (time - cohort.end);
      const double far = 0.5 * omega * (time - cohort.begin);
      const double begin = cohort.side < 0 ? -far : near;
      const double end = cohort.side < 0 ? -near : far;
      append_state(cohort.id, begin, end, history.parcels[cohort.id].reference_volume_m3, r.oceanic_thickness_m);
    }
    auto& l = snapshot.ledger;
    l.initial_area_m2 = initial_area;
    l.initial_volume_m3 = initial_volume;
    if (r.scenario == Scenario::spreading) l.created_area_m2 = area_per_rad * omega * time;
    if (r.scenario == Scenario::rift && time >= breakup_time)
      l.created_area_m2 = area_per_rad * omega * (time - breakup_time);
    if (r.scenario == Scenario::subduction)
      l.removed_area_m2 = time < exhaustion_time ? area_per_rad * omega * time : initial_area;
    if (r.scenario == Scenario::collision || r.scenario == Scenario::rift)
      l.deformation_area_delta_m2 = initial_area * (deform_scale - 1.0);
    l.created_volume_m3 = l.created_area_m2 * r.oceanic_thickness_m;
    l.removed_volume_m3 = l.removed_area_m2 * initial_h;
    for (const auto& state : snapshot.parcels) { l.present_area_m2 += state.area_m2; l.present_volume_m3 += state.volume_m3; }
    l.area_residual_m2 = l.present_area_m2 - (l.initial_area_m2 + l.created_area_m2 - l.removed_area_m2 + l.deformation_area_delta_m2);
    l.volume_residual_m3 = l.present_volume_m3 - (l.initial_volume_m3 + l.created_volume_m3 - l.removed_volume_m3);
    if (step > 0 && (r.scenario == Scenario::collision || r.scenario == Scenario::rift)) {
      const double limit = r.scenario == Scenario::rift ? breakup_time : shortening_limit_time;
      const double end = std::min(time, limit);
      if (end > previous && omega > 0.0) {
        const double sign = r.scenario == Scenario::rift ? 1.0 : -1.0;
        history.events.push_back({"continental_deformation", previous, end, {}, sign * area_per_rad * omega * (end - previous), 0.0});
      }
    }
    history.snapshots.push_back(std::move(snapshot));
  }
  std::stable_sort(history.events.begin(), history.events.end(), [](const auto& a, const auto& b) {
    if (a.end_time_myr != b.end_time_myr) return a.end_time_myr < b.end_time_myr;
    return a.start_time_myr < b.start_time_myr;
  });
  return history;
}

std::string history_json(const StripHistory& h) {
  auto out = json_stream();
  out << "{\"schema_version\":" << quote(history_schema_version)
      << ",\"model_version\":" << quote(strip_model_version)
      << ",\"recipe_id\":" << quote(h.recipe_id) << ",\"recipe\":" << recipe_json(h.recipe)
      << ",\"scope\":\"Controlled open spherical material strips; prescribed kinematics and external crust reservoir. No global topology, force balance, thermal model, terrain or visual fidelity.\""
      << ",\"units\":{\"length\":\"metre\",\"area\":\"m2\",\"volume\":\"m3\",\"density\":\"kg/m3\",\"time\":\"Myr\",\"elapsed_seconds\":\"physical elapsed Julian seconds\",\"angle\":\"radian\"}"
      << ",\"parcels\":[";
  bool first = true;
  for (const auto& p : h.parcels) {
    if (!first) out << ',';
    first = false;
    out << "{\"id\":" << p.id << ",\"material\":" << quote(p.material)
        << ",\"birth_time_myr\":" << p.birth_time_myr << ",\"birth_start_myr\":" << p.birth_start_myr
        << ",\"birth_end_myr\":" << p.birth_end_myr << ",\"density_kg_m3\":" << p.density_kg_m3
        << ",\"reference_area_m2\":" << p.reference_area_m2 << ",\"reference_volume_m3\":" << p.reference_volume_m3 << '}';
  }
  out << "],\"snapshots\":["; first = true;
  for (const auto& s : h.snapshots) {
    if (!first) out << ',';
    first = false;
    out << "{\"index\":" << s.index << ",\"time_myr\":" << s.time_myr
        << ",\"elapsed_seconds\":" << s.elapsed_seconds
        << ",\"relative_displacement_m\":" << s.relative_displacement_m
        << ",\"signed_normal_displacement_m\":" << s.signed_normal_displacement_m
        << ",\"signed_shear_displacement_m\":" << s.signed_shear_displacement_m
        << ",\"normal_rate_m_per_myr\":" << s.normal_rate_m_per_myr
        << ",\"shear_rate_m_per_myr\":" << s.shear_rate_m_per_myr
        << ",\"phase\":" << quote(s.phase) << ",\"ledger\":";
    write_ledger(out, s.ledger);
    out << ",\"parcels\":[";
    bool first_state = true;
    for (const auto& p : s.parcels) {
      if (!first_state) out << ',';
      first_state = false;
      out << "{\"id\":" << p.id << ",\"longitude_start_rad\":" << p.longitude_start_rad
          << ",\"longitude_end_rad\":" << p.longitude_end_rad << ",\"area_m2\":" << p.area_m2
          << ",\"thickness_m\":" << p.thickness_m << ",\"volume_m3\":" << p.volume_m3
          << ",\"centroid_unit\":[" << p.centroid_unit[0] << ',' << p.centroid_unit[1] << ',' << p.centroid_unit[2] << "]}";
    }
    out << "]}";
    if (out.tellp() > static_cast<std::streamoff>(max_history_json_bytes)) throw std::length_error("history exceeds 8 MiB output limit");
  }
  out << "],\"events\":["; first = true;
  for (const auto& event : h.events) {
    if (!first) out << ',';
    first = false;
    out << "{\"kind\":" << quote(event.kind) << ",\"start_time_myr\":" << event.start_time_myr
        << ",\"end_time_myr\":" << event.end_time_myr << ",\"parcel_id\":";
    if (event.parcel_id) out << *event.parcel_id; else out << "null";
    out << ",\"area_delta_m2\":" << event.area_delta_m2 << ",\"volume_delta_m3\":" << event.volume_delta_m3 << '}';
  }
  out << "]}";
  auto json = out.str();
  if (json.size() > max_history_json_bytes) throw std::length_error("history exceeds 8 MiB output limit");
  return json;
}
} // namespace planet
