#include "planet/global.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <numbers>
#include <set>
#include <source_location>
#include <stdexcept>
#include <string>
namespace {
  int failures = 0;
  constexpr double pi = std::numbers::pi_v<double>;
  void check(bool good, std::string_view why, const std::source_location loc = std::source_location::current()) {
    if (!good) {
      std::cerr<<loc.file_name()<<':'<<loc.line()<<": "<<why<<'\n';
      ++failures;
    }
  }

  void near(double actual, double expected, double rel = 2e-11, const std::source_location loc = std::source_location::current()) {
    if (!std::isfinite(actual) || std::abs(actual-expected)>rel*std::max(1.0, std::abs(expected))) {
      std::cerr<<loc.file_name()<<':'<<loc.line()<<": actual "<<actual<<" expected "<<expected<<'\n';
      ++failures;
    }
  }

  using V = planet::Vector3;
  double dot(V a, V b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
  }

  V cross(V a, V b) {
    return {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
  }

  V diff(V a, V b) {
    return {a[0]-b[0], a[1]-b[1], a[2]-b[2]};
  }

  double length(V a) {
    return std::sqrt(dot(a, a));
  }

  V normalized(V a) {
    double n = length(a);
    return {a[0]/n, a[1]/n, a[2]/n};
  }

  template<class F>void invalid(F f) {
    try {
      f();
      check(false,"invalid request accepted");
    }
    catch (const std::invalid_argument&) {}
  }

  void mesh_cases() {
    for (unsigned level = 0;level <= 2;++level) {
      auto m = planet::make_global_mesh(level, 1000);
      unsigned f = 20u<<(2*level);
      check(m.faces.size() == f,"face count");
      check(m.vertices_unit.size() == f/2+2,"vertex count");
      check(m.edges.size() == f*3/2,"edge count");
      check(m.vertices_unit.size()+m.faces.size() == m.edges.size()+2,"Euler characteristic2");
      std::set<std::array<unsigned, 3>>seen;
      double area = 0;
      for (unsigned i = 0;i<m.faces.size();++i) {
        auto face = m.faces[i], sorted = face;
        std::sort(sorted.begin(), sorted.end());
        check(seen.insert(sorted).second,"unique triangular face");
        auto a = m.vertices_unit[face[0]], b = m.vertices_unit[face[1]], c = m.vertices_unit[face[2]];
        check(dot(a,cross(b,c))>0,"outward winding");
        near(length(a), 1);
        near(length(m.cell_centroid_unit[i]), 1);
        // Independent Girard spherical excess from tangent-plane interior angles.
        auto angle = [](V p, V q, V r) {
          return std::acos(std::clamp(dot(normalized(cross(p, q)), normalized(cross(p, r))), -1.0, 1.0));
        };
        double expected = 1e6*(angle(a, b, c)+angle(b, c, a)+angle(c, a, b)-pi);
        near(m.cell_area_m2[i], expected, 2e-12);
        area+=m.cell_area_m2[i];
      }
      near(area, 4*pi*1e6);
      std::vector<unsigned>incidence(m.faces.size());
      std::vector<double>div(m.faces.size());
      for (auto&e:m.edges) {
        check(e.left_cell != e.right_cell,"two different adjacent cells");
        ++incidence[e.left_cell];
        ++incidence[e.right_cell];
        auto a = m.vertices_unit[e.a], b = m.vertices_unit[e.b];
        double q = planet::integrated_edge_flux(a, b, {
          0.13, -0.07, 0.21
        },
        1000);
        double qr = planet::integrated_edge_flux(b, a, {
          0.13, -0.07, 0.21
        },
        1000);
        near(q, -qr);
        div[e.left_cell]+=q;
        div[e.right_cell]-=q;
        near(e.arc_length_m, 1000*std::acos(std::clamp(dot(a, b), -1.0, 1.0)));
      }
      for (unsigned i = 0;i<m.faces.size();++i) {
        check(incidence[i] == 3,"three shared edges per triangle");
        check(std::abs(div[i])<1e-9,"exact commonEuler discrete divergence");
      }
    }
    near(planet::integrated_edge_flux( {
      1, 0, 0
    },
    {
      0, 1, 0
    },
    {
      0, 0.03, 0
    },
    1000), 30000);
    near(planet::integrated_edge_flux( {
      0, 1, 0
    },
    {
      1, 0, 0
    },
    {
      0, 0.03, 0
    },
    1000), -30000);
    invalid([] {
      (void)planet::make_global_mesh(3, 1000);
    });
    invalid([] {
      (void)planet::integrated_edge_flux( {
        1, 0, 0
      },
      {
        0, 1, 0
      },
      {
        0, 1, 0
      },
      std::numeric_limits<double>::infinity());
    });
  }

  void audit(const planet::GlobalHistory&h) {
    const auto&last = h.snapshots.back();
    double sphere = 4*pi*h.recipe.radius_m*h.recipe.radius_m;
    for (const auto&s:h.snapshots) {
      near(s.ledger.present_area_m2, sphere);
      near(s.ledger.present_volume_m3, s.ledger.initial_volume_m3+s.ledger.created_volume_m3-s.ledger.removed_volume_m3);
      near(s.ledger.present_birth_moment_m3_myr, s.ledger.initial_birth_moment_m3_myr+s.ledger.created_birth_moment_m3_myr-s.ledger.removed_birth_moment_m3_myr);
      check(std::abs(s.ledger.area_residual_m2)<1e-10*sphere,"area ledger closure");
      check(s.diagnostics.max_cfl <= h.recipe.cfl_limit*(1+1e-12),"CFL donor fraction bounded");
      check(s.diagnostics.max_transport_area_residual_m2<1e-12*sphere,"transport conserves area before repair");
      check(s.diagnostics.max_transport_volume_residual_m3<1e-12*s.ledger.initial_volume_m3,"transport conserves volume before repair");
      for (auto&c:s.cells) {
        check(c.plate_id<4 && c.dominant_packet_id<h.packets.size(),"valid persistent reference");
        check(c.continental_fraction >= -1e-12 && c.continental_fraction <= 1+1e-12,"bounded continental fraction");
        check(c.tracer_fraction >= -1e-12 && c.tracer_fraction <= 1+1e-12,"tracer remains bounded");
        check(c.mean_age_myr >= -1e-12,"material has no future formation age");
        check(c.thickness_m>0 && c.thickness_m <= h.recipe.max_thickness_m,"finite bounded thickness");
        near(c.volume_m3, c.thickness_m*h.mesh.cell_area_m2[c.id]);
      }
    }
    for (unsigned i = 0;i<h.final_allocations.size();++i) {
      long double area = 0, volume = 0, birth = 0, tracer = 0;
      std::array<double, 4>plates {};
      for (unsigned k = 0;k<h.packets.size();++k) {
        auto&p = h.final_allocations[i][k];
        check(p.area_m2 >= 0 && p.volume_m3 >= 0,"positive allocation");
        area+=p.area_m2;
        volume+=p.volume_m3;
        birth+=p.birth_moment_m3_myr;
        tracer+=p.area_m2*h.packets[k].tracer_value;
        plates[h.packets[k].birth_plate_id]+=p.area_m2;
        if (p.volume_m3>0) {
          double date = p.birth_moment_m3_myr/p.volume_m3;
          check(date >= h.packets[k].birth_start_myr-1e-8 && date <= h.packets[k].birth_end_myr+1e-8,"local birth moment retains source range");
        }
      }
      near(static_cast<double>(area), h.mesh.cell_area_m2[i]);
      near(static_cast<double>(volume), last.cells[i].volume_m3);
      near(last.cells[i].mean_age_myr, last.time_myr-static_cast<double>(birth/volume));
      near(last.cells[i].tracer_fraction, static_cast<double>(tracer/area));
      check(last.cells[i].plate_id == static_cast<unsigned>(std::max_element(plates.begin(),plates.end())-plates.begin()),"domain derives from transported tag");
    }
    double createdA = 0, removedA = 0, deform = 0, unresolved = 0, createdV = 0, removedV = 0, createdB = 0, removedB = 0;
    for (auto&e:h.events) {
      if (e.kind == "oceanic_creation") {
        createdA+=e.area_delta_m2;
        createdV+=e.volume_delta_m3;
        createdB+=e.birth_moment_delta_m3_myr;
        check(e.support && e.support->oriented_relative_flux_m2_per_myr>0,"source needs supported opening");
        check(e.packet_id.has_value(),"creation names cohort");
      }
      else if (e.kind == "oceanic_removal") {
        removedA-=e.area_delta_m2;
        removedV-=e.volume_delta_m3;
        removedB-=e.birth_moment_delta_m3_myr;
        check(e.support && e.support->oriented_relative_flux_m2_per_myr<0,"removal needs convergence");
        if (e.support)check(h.recipe.pair_polarity[e.support->plate_a][e.support->plate_b] == static_cast<int>(e.plate_id),"authored subduction polarity");
      }
      else if (e.kind == "continental_extension" || e.kind == "continental_compression")deform+=e.area_delta_m2;
      else if (e.kind.starts_with("unresolved_")) {
        unresolved+=e.area_delta_m2;
        check(!e.support,"unresolved is not supported geology");
      }
      if (e.kind == "continental_breakup") {
        auto preceding = std::find_if(h.events.begin(), h.events.end(), [&](const auto& candidate) {
          return candidate.kind == "continental_extension" && candidate.cell_id == e.cell_id && candidate.plate_id == e.plate_id && candidate.start_time_myr == e.start_time_myr && candidate.end_time_myr == e.end_time_myr && candidate.area_delta_m2>h.mesh.cell_area_m2[e.cell_id]*h.recipe.roundoff_relative_tolerance;
        });
        check(preceding != h.events.end(),"breakup marker requires material-sized local extension");
      }
      if (e.kind != "oceanic_creation" && e.kind != "oceanic_removal") {
        near(e.volume_delta_m3, 0);
        near(e.birth_moment_delta_m3_myr, 0);
      }
    }
    near(createdA, last.ledger.created_area_m2);
    near(removedA, last.ledger.removed_area_m2);
    near(deform, last.ledger.deformation_area_delta_m2);
    near(unresolved, last.ledger.unresolved_area_delta_m2);
    near(createdV, last.ledger.created_volume_m3);
    near(removedV, last.ledger.removed_volume_m3);
    near(createdB, last.ledger.created_birth_moment_m3_myr);
    near(removedB, last.ledger.removed_birth_moment_m3_myr);
  }

  void evolution_cases() {
    planet::GlobalRecipe r;
    r.name = "static";
    auto still = planet::compile_global(r);
    audit(still);
    check(still.events.empty(),"static has no geological events");
    check(still.packets.size() == still.mesh.faces.size(),"static creates no cohorts");
    for (unsigned i = 0;i<still.snapshots.front().cells.size();++i) {
      auto&a = still.snapshots.front().cells[i];
      auto&b = still.snapshots.back().cells[i];
      near(a.volume_m3, b.volume_m3);
      near(a.thickness_m, b.thickness_m);
      near(a.tracer_fraction, b.tracer_fraction);
      near(b.mean_age_myr, a.mean_age_myr+20);
      check(a.plate_id == b.plate_id,"static ownership stable");
    }
    r.name = "rigid";
    auto rigid = planet::compile_global(r);
    audit(rigid);
    check(rigid.events.empty(),"commonEuler has no geological events");
    near(rigid.snapshots.back().ledger.unresolved_area_abs_m2, 0);
    near(rigid.snapshots.back().ledger.created_area_m2, 0);
    near(rigid.snapshots.back().ledger.removed_area_m2, 0);
    r.name = "mixed";
    auto mixed = planet::compile_global(r);
    audit(mixed);
    std::set<std::string>kinds;
    for (auto&e:mixed.events)kinds.insert(e.kind);
    for (auto s: {
      "oceanic_creation","oceanic_removal","continental_extension","continental_compression","continental_breakup"
    })check(kinds.contains(s),
    "authored mixed fixture exercises boundary mechanism");
    unsigned changed = 0;
    for (unsigned i = 0;i<mixed.mesh.faces.size();++i)changed+=mixed.snapshots.front().cells[i].plate_id != mixed.snapshots.back().cells[i].plate_id;
    check(changed>0,"transport visibly changes coarse plate domains");
    // Prefix replay audits the exact intermediate local mixture, without freezing future IDs.
    r.steps = 10;
    auto prefix = planet::compile_global(r);
    for (unsigned i = 0;i<prefix.mesh.faces.size();++i) {
      near(prefix.snapshots.back().cells[i].volume_m3, mixed.snapshots[10].cells[i].volume_m3);
      near(prefix.snapshots.back().cells[i].mean_age_myr, mixed.snapshots[10].cells[i].mean_age_myr);
      check(prefix.snapshots.back().cells[i].plate_id == mixed.snapshots[10].cells[i].plate_id,"prefix domain agrees");
    }
  }

  void own_pole_test() {
    planet::GlobalRecipe r;
    r.steps = 2;
    r.dt_myr = 0.5;
    r.plate_overrides = planet::global_plates(r);
    for (auto&p:r.plate_overrides)p.initial_material = "continental";
    for (auto&row:r.pair_polarity)row.fill(-1);
    auto h = planet::compile_global(r);
    audit(h);
    unsigned n = static_cast<unsigned>(h.mesh.faces.size());
    // Independent finite-volume volume update for every initial identity. Volume of
    // continental material is unaffected by the separate area closure stage.
    for (unsigned k = 0;k<n;++k) {
      std::vector<double>v(n);
      v[k] = h.packets[k].reference_volume_m3;
      auto omega = h.plates[h.packets[k].birth_plate_id].omega_rad_per_myr;
      for (unsigned step = 0;step<r.steps;++step) {
        auto next = v;
        for (auto&e:h.mesh.edges) {
          double q = r.radius_m*r.radius_m*dot(omega, diff(h.mesh.vertices_unit[e.b], h.mesh.vertices_unit[e.a]));
          unsigned from = q>0?e.left_cell:e.right_cell, to = q>0?e.right_cell:e.left_cell;
          double amount = v[from]*std::abs(q)*r.dt_myr/h.mesh.cell_area_m2[from];
          next[from]-=amount;
          next[to]+=amount;
        }
        v = std::move(next);
      }
      for (unsigned cell = 0;cell<n;++cell) {
        near(h.final_allocations[cell][k].volume_m3, v[cell], 2e-12);
        near(h.final_allocations[cell][k].birth_moment_m3_myr, v[cell]*h.packets[k].birth_time_myr, 2e-12);
      }
    }
  }

  void unresolved_cases() {
    planet::GlobalRecipe r;
    r.steps = 3;
    r.plate_overrides = planet::global_plates(r);
    for (auto& p : r.plate_overrides) p.initial_material = "oceanic";
    for (auto& row : r.pair_polarity) row.fill(-1);
    auto h = planet::compile_global(r);
    audit(h);
    check(h.snapshots.back().ledger.unresolved_area_abs_m2 > 0,
          "unsupported recycling stays visible as unresolved compression");
    near(h.snapshots.back().ledger.removed_volume_m3, 0);
    check(std::any_of(h.events.begin(), h.events.end(), [](const auto& e) {
      return e.kind == "unresolved_compression";
    }), "unresolved compression has explicit event records");

    r = planet::GlobalRecipe{};
    r.steps = 1;
    r.boundary_rate_tolerance_m_per_myr = 1e-3;
    r.plate_overrides = planet::global_plates(r);
    for (auto& p : r.plate_overrides)
      for (double& rate : p.omega_rad_per_myr) rate *= 1e-9;
    auto slow = planet::compile_global(r);
    audit(slow);
    check(slow.snapshots.back().ledger.unresolved_area_abs_m2 > 0,
          "sub-threshold boundary support does not silently authorize geology");
    check(std::all_of(slow.events.begin(), slow.events.end(), [](const auto& e) {
      return e.kind.starts_with("unresolved_");
    }), "unsupported slow deformation is separately classified");
    near(slow.snapshots.back().ledger.created_volume_m3, 0);
    near(slow.snapshots.back().ledger.removed_volume_m3, 0);
  }

  void tracer_convergence() {
    double previous = 1;
    for (unsigned level = 0;level <= 2;++level) {
      planet::GlobalRecipe r;
      r.name = "rigid";
      r.subdivisions = level;
      r.steps = 4u<<level;
      r.dt_myr = 1.0/static_cast<double>(1u<<level);
      auto h = planet::compile_global(r);
      auto omega = h.plates[0].omega_rad_per_myr;
      V axis = normalized(omega);
      V rotated = planet::rotate_about_axis(r.tracer_axis_unit, axis, length(omega)*r.dt_myr*r.steps);
      double error = 0, maxerror = 0, mass0 = 0, mass1 = 0, total = 0;
      for (unsigned i = 0;i<h.mesh.faces.size();++i) {
        double exact = r.tracer_offset+r.tracer_amplitude*dot(rotated, h.mesh.cell_mean_unit[i]), observed = h.snapshots.back().cells[i].tracer_fraction, area = h.mesh.cell_area_m2[i];
        error+=area*std::abs(exact-observed);
        maxerror = std::max(maxerror, std::abs(exact-observed));
        total+=area;
        mass0+=area*h.snapshots.front().cells[i].tracer_fraction;
        mass1+=area*observed;
        check(observed >= 0.25-1e-12 && observed <= 0.75+1e-12,"rigid tracer maximum principle");
      }
      error/=total;
      near(mass0, mass1);
      check(error<previous,"refined mesh and time reduce analytic tracer shape error");
      check(error<0.015,"rigid tracer error is measured and bounded");
      previous = error;
      std::cout<<"Tracer L"<<level<<" area-weighted L1="<<error<<" Linf="<<maxerror<<'\n';
    }
  }

  void contract_cases() {
    planet::GlobalRecipe r;
    auto id = planet::global_recipe_fingerprint(r);
    auto h = planet::compile_global(r);
    check(planet::global_history_json(h) == planet::global_history_json(planet::compile_global(r)),"complete output repeatability");
    auto changed = r;
    changed.seed = "1848";
    check(planet::global_recipe_fingerprint(changed) != id,"seed changes full identity");
    changed = r;
    changed.pair_polarity[2][3] = changed.pair_polarity[3][2] = 2;
    check(planet::global_recipe_fingerprint(changed) != id,"polarity participates in identity");
    changed = r;
    changed.tracer_amplitude = 0.2;
    check(planet::global_recipe_fingerprint(changed) != id,"tracer inputs participate in identity");
    for (double planet::GlobalRecipe::*f: {
      &planet::GlobalRecipe::dt_myr, &planet::GlobalRecipe::radius_m, &planet::GlobalRecipe::oceanic_thickness_m, &planet::GlobalRecipe::continental_thickness_m, &planet::GlobalRecipe::oceanic_density_kg_m3, &planet::GlobalRecipe::continental_density_kg_m3, &planet::GlobalRecipe::breakup_stretch, &planet::GlobalRecipe::max_thickness_m, &planet::GlobalRecipe::cfl_limit, &planet::GlobalRecipe::roundoff_relative_tolerance, &planet::GlobalRecipe::boundary_rate_tolerance_m_per_myr, &planet::GlobalRecipe::tracer_offset, &planet::GlobalRecipe::tracer_amplitude, &planet::GlobalRecipe::source_tracer_value
    }) {
      auto bad = r;
      bad.*f = std::numeric_limits<double>::quiet_NaN();
      invalid([&] {
        (void)planet::compile_global(bad);
      });
    }
    auto bad = r;
    bad.steps = 0;
    invalid([&] {
      (void)planet::compile_global(bad);
    });
    bad = r;
    bad.subdivisions = 3;
    invalid([&] {
      (void)planet::compile_global(bad);
    });
    bad = r;
    bad.subdivisions = 2;
    bad.steps = 21;
    invalid([&] {
      (void)planet::compile_global(bad);
    });
    bad = r;
    bad.seed = "bad\nseed";
    invalid([&] {
      (void)planet::compile_global(bad);
    });
    bad = r;
    bad.max_substeps = 1;
    invalid([&] {
      (void)planet::compile_global(bad);
    });
    bad = r;
    bad.pair_polarity[0][1] = 0;
    invalid([&] {
      (void)planet::compile_global(bad);
    });
    r.subdivisions = 2;
    r.steps = 20;
    r.seed = std::string(256,'x');
    auto large = planet::compile_global(r);
    audit(large);
    auto largejson = planet::global_history_json(large);
    check(largejson.size()+1 <= 16*1024*1024,"largest global dimensions fit stdout cap");
    std::cout<<"Largest global fixture output="<<largejson.size()+1<<" bytes\n";
  }
}
int main() {
  mesh_cases();
  evolution_cases();
  own_pole_test();
  unresolved_cases();
  tracer_convergence();
  contract_cases();
  if (failures)return 1;
  std::cout<<"Global topology, own-pole transport, coupled history, age, tracer convergence and contract passed.\n";
}
