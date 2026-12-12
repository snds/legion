#include "planet/global.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <numbers>
#include <sstream>
#include <stdexcept>
#include <tuple>
namespace planet {
  namespace {
    constexpr double pi  =  std::numbers::pi_v<double>;
    Vector3 add(Vector3 a, Vector3 b) {
      return {a[0]+b[0], a[1]+b[1], a[2]+b[2]};
    }
    Vector3 sub(Vector3 a, Vector3 b) {
      return {a[0]-b[0], a[1]-b[1], a[2]-b[2]};
    }
    Vector3 scale(Vector3 a, double s) {
      return {a[0]*s, a[1]*s, a[2]*s};
    }
    double dot(Vector3 a, Vector3 b) {
      return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
    }
    Vector3 cross(Vector3 a, Vector3 b) {
      return {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
    }
    double norm(Vector3 a) {
      return std::sqrt(dot(a, a));
    }
    Vector3 unit(Vector3 a) {
      double n = norm(a);
      if (!std::isfinite(n) || n <= 0)throw std::invalid_argument("invalid vector normalization");
      return scale(a, 1/n);
    }
    bool finite(Vector3 a) {
      return std::isfinite(a[0]) && std::isfinite(a[1]) && std::isfinite(a[2]);
    }
    bool range(double x, double a, double b) {
      return std::isfinite(x) && x >= a && x <= b;
    }
    std::ostringstream stream() {
      std::ostringstream o;
      o.imbue(std::locale::classic());
      o<<std::setprecision(17);
      return o;
    }
    std::string quote(std::string_view s) {
      std::string o = "\"";
      constexpr char hex[] = "0123456789abcdef";
      for (unsigned char c:s) {
        if (c == '"' || c == '\\') {
          o+='\\';
          o+=static_cast<char>(c);
        }
        else if (c<32 || c>126) {
          o+="\\u00";
          o+=hex[c>>4];
          o+=hex[c&15];
        }
        else o+=static_cast<char>(c);
      }
      return o+'"';
    }
    void vec(std::ostream&o, Vector3 v) {
      o<<'['<<v[0]<<','<<v[1]<<','<<v[2]<<']';
    }
    unsigned face_count(unsigned level) {
      return 20u<<(2u*level);
    }
    double solid_angle(Vector3 a, Vector3 b, Vector3 c) {
      return 2*std::atan2(dot(a, cross(b, c)), 1+dot(a, b)+dot(b, c)+dot(c, a));
    }
    using Inventory = std::vector<std::vector<GlobalAllocation>>;
    struct Totals {
      double area {},
      volume {},
      birth {};
    };
    Totals totals(const Inventory&s) {
      long double a = 0, v = 0, b = 0;
      for (const auto&cell:s)for (const auto&p:cell) {
        a+=p.area_m2;
        v+=p.volume_m3;
        b+=p.birth_moment_m3_myr;
      }
      return {static_cast<double>(a), static_cast<double>(v), static_cast<double>(b)};
    }
    double cell_area(const std::vector<GlobalAllocation>&cell) {
      long double a = 0;
      for (auto&p:cell)a+=p.area_m2;
      return static_cast<double>(a);
    }
    std::array<double, 4> plate_areas(const std::vector<GlobalAllocation>&cell, const std::vector<GlobalPacket>&packets) {
      std::array<double, 4>a {};
      for (unsigned k = 0;k<cell.size();++k)a[packets[k].birth_plate_id]+=cell[k].area_m2;
      return a;
    }
    unsigned largest(const std::array<double, 4>&a) {
      return static_cast<unsigned>(std::max_element(a.begin(), a.end())-a.begin());
    }
    void write_plates(std::ostream&o, const std::vector<GlobalPlate>&plates, bool full) {
      o<<'[';
      bool first = true;
      for (auto&p:plates) {
        if (!first)o<<',';
        first = false;
        o<<"{\"id\":"<<p.id<<",\"name\":"<<quote(p.name)<<",\"omega_rad_per_myr\":";
        vec(o, p.omega_rad_per_myr);
        o<<",\"initial_material\":"<<quote(p.initial_material);
        if (full) {
          o<<",\"seed_unit\":";
          vec(o, p.seed_unit);
          o<<",\"initial_age_myr\":"<<p.initial_age_myr;
        }
        o<<'}';
      }
      o<<']';
    }
  }

  std::vector<GlobalPlate> global_plates(const GlobalRecipe&r) {
    if (!r.plate_overrides.empty())return r.plate_overrides;
    const double angle = static_cast<double>(seed_fingerprint(r.seed)%1'000'000)*(2*pi/1'000'000.0);
    std::vector<GlobalPlate>p {
      {
        0,"Aster",unit( {
          1, 1, 1
        }),
        {
          0, 0, 0.025
        },
        "continental",1000
      },
      {
        1,"Boreal",unit( {
          1, -1, -1
        }),
        {
          0, -0.024, 0
        },
        "continental",1200
      },
      {
        2,"Cinder",unit( {
          -1, 1, -1
        }),
        {
          0.020, 0, -0.016
        },
        "oceanic",80
      },
      {
        3,"Dawn",unit( {
          -1, -1, 1
        }),
        {
          -0.024, 0.009, 0
        },
        "oceanic",120
      }
    };
    for (auto&x:p) {
      if (r.name == "static")x.omega_rad_per_myr =  {
        0, 0, 0
      };
      else if (r.name == "rigid")x.omega_rad_per_myr = scale(unit( {
        0.3, 0.7, 1
      }),
      0.03);
      x.seed_unit = rotate_about_axis(x.seed_unit, {
        0, 0, 1
      },
      angle);
      x.omega_rad_per_myr = rotate_about_axis(x.omega_rad_per_myr, {
        0, 0, 1
      },
      angle);
    }
    return p;
  }

  std::optional<std::string> validate(const GlobalRecipe&r) {
    if (r.name != "mixed" && r.name != "static" && r.name != "rigid")return "global recipe must be mixed, static or rigid";
    if (auto e = validate(Configuration {
      r.seed, r.radius_m
    }))return std::string(message(*e));
    for (unsigned char c:r.seed)if (c<32 || c>126)return "global seed must contain printable ASCII bytes";
    if (r.subdivisions>2)return "subdivisions must be in [0,2]";
    if (r.steps<1 || r.steps>32)return "global steps must be in [1,32]";
    if (!range(r.dt_myr,0.001,1))return "global dt-myr must be finite and in [0.001,1]";
    if (face_count(r.subdivisions)*(r.steps+1)>7000)return "global cell/snapshot work exceeds 7000";
    if (!range(r.radius_m,1000,1e8))return "global radius_m must be in [1000,100000000]";
    for (double h: {
      r.oceanic_thickness_m, r.continental_thickness_m
    })if (!range(h,
    100,100000))return "global initial thickness must be in [100,100000] metres";
    for (double d: {
      r.oceanic_density_kg_m3, r.continental_density_kg_m3
    })if (!range(d,
    1000,5000))return "global density must be in [1000,5000] kg/m3";
    if (!range(r.breakup_stretch,1.01,4))return "global breakup_stretch must be in [1.01,4]";
    if (!range(r.max_thickness_m,100000,1e7))return "global maximum thickness must be in [100000,10000000]";
    if (!range(r.cfl_limit,0.01,0.25))return "global CFL limit must be in [0.01,0.25]";
    if (r.max_substeps<1 || r.max_substeps>2048)return "global max_substeps must be in [1,2048]";
    if (!range(r.roundoff_relative_tolerance,1e-14,1e-12))return "global roundoff tolerance must be in [1e-14,1e-12]";
    if (!range(r.boundary_rate_tolerance_m_per_myr,1e-9,1e-3))return "global boundary rate tolerance out of range";
    if (!finite(r.tracer_axis_unit) || std::abs(norm(r.tracer_axis_unit)-1)>1e-12)return "global tracer axis must be unit length";
    if (!range(r.tracer_offset,0,1) || !range(r.tracer_amplitude,0,0.5) || r.tracer_offset-r.tracer_amplitude<0 || r.tracer_offset+r.tracer_amplitude>1 || !range(r.source_tracer_value,0,1))return "global tracer range must lie in [0,1]";
    auto p = global_plates(r);
    if (p.size() != 4)return "exactly four global plates required";
    for (unsigned i = 0;i<4;++i) {
      auto&x = p[i];
      if (x.id != i || x.name.empty() || x.name.size()>64 || !finite(x.seed_unit) || std::abs(norm(x.seed_unit)-1)>1e-12 || !finite(x.omega_rad_per_myr) || norm(x.omega_rad_per_myr)>1 || !range(x.initial_age_myr,0,4500) || (x.initial_material != "continental" && x.initial_material != "oceanic"))return "invalid authored global plate";
      for (unsigned j = 0;j<4;++j) {
        int loser = r.pair_polarity[i][j];
        if (loser != r.pair_polarity[j][i] || (i == j && loser != -1) || (loser != -1 && loser != static_cast<int>(i) && loser != static_cast<int>(j)))return "subduction polarity must be symmetric and name a participating plate";
        if (loser >= 0 && p[loser].initial_material != "oceanic")return "subduction polarity must select an oceanic plate";
      }
    }
    return std::nullopt;
  }

  GlobalMesh make_global_mesh(unsigned subdivisions, double radius) {
    if (subdivisions>2 || !range(radius,1000,1e8))throw std::invalid_argument("invalid global mesh request");
    GlobalMesh m;
    const double t = (1+std::sqrt(5.0))/2;
    for (Vector3 v:std::vector<Vector3> {
      {
        -1, t, 0
      },
      {
        1, t, 0
      },
      {
        -1, -t, 0
      },
      {
        1, -t, 0
      },
      {
        0, -1, t
      },
      {
        0, 1, t
      },
      {
        0, -1, -t
      },
      {
        0, 1, -t
      },
      {
        t, 0, -1
      },
      {
        t, 0, 1
      },
      {
        -t, 0, -1
      },
      {
        -t, 0, 1
      }
    })m.vertices_unit.push_back(unit(v));
    m.faces =  {
      {
        {
          0, 11, 5
        }
      },
      {
        {
          0, 5, 1
        }
      },
      {
        {
          0, 1, 7
        }
      },
      {
        {
          0, 7, 10
        }
      },
      {
        {
          0, 10, 11
        }
      },
      {
        {
          1, 5, 9
        }
      },
      {
        {
          5, 11, 4
        }
      },
      {
        {
          11, 10, 2
        }
      },
      {
        {
          10, 7, 6
        }
      },
      {
        {
          7, 1, 8
        }
      },
      {
        {
          3, 9, 4
        }
      },
      {
        {
          3, 4, 2
        }
      },
      {
        {
          3, 2, 6
        }
      },
      {
        {
          3, 6, 8
        }
      },
      {
        {
          3, 8, 9
        }
      },
      {
        {
          4, 9, 5
        }
      },
      {
        {
          2, 4, 11
        }
      },
      {
        {
          6, 2, 10
        }
      },
      {
        {
          8, 6, 7
        }
      },
      {
        {
          9, 8, 1
        }
      }
    };
    for (unsigned level = 0;level<subdivisions;++level) {
      std::map<std::pair<unsigned, unsigned>, unsigned>midpoints;
      std::vector<std::array<unsigned, 3>>next;
      auto midpoint = [&](unsigned a, unsigned b) {
        auto key = std::minmax(a, b);
        auto found = midpoints.find(key);
        if (found != midpoints.end())return found->second;
        unsigned id = static_cast<unsigned>(m.vertices_unit.size());
        m.vertices_unit.push_back(unit(add(m.vertices_unit[a], m.vertices_unit[b])));
        midpoints.emplace(key, id);
        return id;
      };
      for (auto f:m.faces) {
        auto a = midpoint(f[0], f[1]), b = midpoint(f[1], f[2]), c = midpoint(f[2], f[0]);
        next.push_back( {
          f[0], a, c
        });
        next.push_back( {
          f[1], b, a
        });
        next.push_back( {
          f[2], c, b
        });
        next.push_back( {
          a, b, c
        });
      }
      m.faces = std::move(next);
    }
    std::map<std::pair<unsigned, unsigned>, unsigned>edges;
    for (unsigned i = 0;i<m.faces.size();++i) {
      auto&f = m.faces[i];
      if (dot(m.vertices_unit[f[0]], cross(m.vertices_unit[f[1]], m.vertices_unit[f[2]]))<0)std::swap(f[1], f[2]);
      auto a = m.vertices_unit[f[0]], b = m.vertices_unit[f[1]], c = m.vertices_unit[f[2]];
      double omega = solid_angle(a, b, c);
      m.cell_area_m2.push_back(radius*radius*omega);
      m.cell_centroid_unit.push_back(unit(add(add(a, b), c)));
      Vector3 integral {};
      for (unsigned j = 0;j<3;++j) {
        unsigned u = f[j], v = f[(j+1)%3];
        auto va = m.vertices_unit[u], vb = m.vertices_unit[v];
        double theta = std::atan2(norm(cross(va, vb)), dot(va, vb));
        integral = add(integral, scale(unit(cross(va, vb)), theta));
        auto key = std::minmax(u, v);
        auto found = edges.find(key);
        if (found == edges.end()) {
          unsigned id = static_cast<unsigned>(m.edges.size());
          edges.emplace(key, id);
          m.edges.push_back( {
            id, u, v, i, std::numeric_limits<unsigned>::max(), radius*theta
          });
        }
        else {
          auto&e = m.edges[found->second];
          if (e.a != v || e.b != u || e.right_cell != std::numeric_limits<unsigned>::max())throw std::runtime_error("nonconforming global mesh");
          e.right_cell = i;
        }
      }
      m.cell_mean_unit.push_back(scale(integral, 1/(2*omega)));
    }
    for (auto&e:m.edges)if (e.right_cell == std::numeric_limits<unsigned>::max())throw std::runtime_error("open global mesh");
    return m;
  }

  double integrated_edge_flux(Vector3 a, Vector3 b, Vector3 omega, double radius) {
    if (!finite(a) || !finite(b) || !finite(omega) || !std::isfinite(radius) || radius <= 0)throw std::invalid_argument("nonfinite edge flux input");
    double q = radius*radius*dot(omega, sub(b, a));
    if (!std::isfinite(q))throw std::invalid_argument("edge flux overflow");
    return q;
  }

  std::string global_recipe_json(const GlobalRecipe&r) {
    if (auto e = validate(r))throw std::invalid_argument(*e);
    auto o = stream();
    o
        << "{\"schema_version\":"
        << quote(global_schema_version)
        << ",\"model_version\":"
        << quote(global_model_version)
        << ",\"core_version\":"
        << quote(version())
        << ",\"name\":"
        << quote(r.name)
        << ",\"seed\":"
        << quote(r.seed)
        << ",\"subdivisions\":"
        << r.subdivisions
        << ",\"steps\":"
        << r.steps
        << ",\"dt_myr\":"
        << r.dt_myr
        << ",\"radius_m\":"
        << r.radius_m;
#define RNUM(x) o<<",\"" #x "\":"<<r.x
    RNUM(oceanic_thickness_m);
    RNUM(continental_thickness_m);
    RNUM(oceanic_density_kg_m3);
    RNUM(continental_density_kg_m3);
    RNUM(breakup_stretch);
    RNUM(max_thickness_m);
    RNUM(cfl_limit);
    RNUM(roundoff_relative_tolerance);
    RNUM(boundary_rate_tolerance_m_per_myr);
    RNUM(max_substeps);
    RNUM(tracer_offset);
    RNUM(tracer_amplitude);
    RNUM(source_tracer_value);
#undef RNUM
    o<<",\"tracer_axis_unit\":";
    vec(o, r.tracer_axis_unit);
    o
        << ",\"seconds_per_myr\":"
        << seconds_per_myr
        << ",\"mesh_rule\":\"oriented-normalized-midpoint-icosphere-v1\",\"transport_rule\":\"per-birth-plate-donor-cell-v1\",\"closure_rule\":\"supported-pair-then-explicit-unresolved-v1\",\"source_cohort_rule\":\"birth-plate-and-output-interval-with-local-volume-time-moment\",\"plates\":";
    write_plates(o, global_plates(r), true);
    o<<",\"pair_polarity\":[";
    for (unsigned i = 0;i<4;++i) {
      if (i)o<<',';
      o<<'[';
      for (unsigned j = 0;j<4;++j) {
        if (j)o<<',';
        o<<r.pair_polarity[i][j];
      }
      o<<']';
    }
    o<<"]}";
    return o.str();
  }

  std::string global_recipe_fingerprint(const GlobalRecipe&r) {
    std::ostringstream o;
    o<<"fnv1a64-"<<std::hex<<std::setfill('0')<<std::setw(16)<<seed_fingerprint(global_recipe_json(r));
    return o.str();
  }

  GlobalHistory compile_global(const GlobalRecipe&r) {
    if (auto e = validate(r))throw std::invalid_argument(*e);
    GlobalHistory h;
    h.recipe = r;
    h.recipe_id = global_recipe_fingerprint(r);
    h.mesh = make_global_mesh(r.subdivisions, r.radius_m);
    h.plates = global_plates(r);
    const auto&mesh = h.mesh;
    unsigned nc = static_cast<unsigned>(mesh.faces.size());
    // Transport stage: each immutable birth plate keeps its own exact edge flux.
    std::vector<std::array<double, 4>>flux(mesh.edges.size());
    std::vector<std::array<double, 4>>outgoing(nc);
    for (auto&e:mesh.edges)for (unsigned k = 0;k<4;++k) {
      double q = integrated_edge_flux(mesh.vertices_unit[e.a], mesh.vertices_unit[e.b], h.plates[k].omega_rad_per_myr, r.radius_m);
      flux[e.id][k] = q;
      if (q>0)outgoing[e.left_cell][k]+=q;
      else outgoing[e.right_cell][k]-=q;
    }
    double maxrate = 0;
    for (unsigned i = 0;i<nc;++i)for (double q:outgoing[i])maxrate = std::max(maxrate, q/mesh.cell_area_m2[i]);
    unsigned nsub = std::max(1u, static_cast<unsigned>(std::ceil(r.dt_myr*maxrate/r.cfl_limit)));
    if (static_cast<std::uint64_t>(nsub)*r.steps>r.max_substeps)throw std::invalid_argument("global request exceeds internal CFL substep budget");
    double dt = r.dt_myr/nsub;
    Inventory state(nc, std::vector<GlobalAllocation>(nc));
    for (unsigned i = 0;i<nc;++i) {
      unsigned p = 0;
      for (unsigned k = 1;k<4;++k)if (dot(mesh.cell_centroid_unit[i], h.plates[k].seed_unit)>dot(mesh.cell_centroid_unit[i], h.plates[p].seed_unit))p = k;
      auto&plate = h.plates[p];
      bool continental = plate.initial_material == "continental";
      double a = mesh.cell_area_m2[i], v = a*(continental?r.continental_thickness_m:r.oceanic_thickness_m), birth = -plate.initial_age_myr;
      h.packets.push_back( {
        i, p, plate.initial_material, birth, birth, birth, continental?r.continental_density_kg_m3:r.oceanic_density_kg_m3, a, v, r.tracer_offset+r.tracer_amplitude*dot(r.tracer_axis_unit, mesh.cell_mean_unit[i])
      });
      state[i][i] =  {
        a, v, v*birth
      };
    }
    GlobalLedger ledger;
    auto initial = totals(state);
    ledger.initial_area_m2 = initial.area;
    ledger.initial_volume_m3 = initial.volume;
    ledger.initial_birth_moment_m3_myr = initial.birth;
    const auto snapshot = [&](unsigned index, GlobalDiagnostics diagnostics) {
      GlobalSnapshot s;
      s.index = index;
      s.time_myr = index*r.dt_myr;
      s.elapsed_seconds = s.time_myr*seconds_per_myr;
      s.ledger = ledger;
      s.diagnostics = diagnostics;
      std::vector<Vector3>weighted(h.packets.size());
      s.packet_totals.resize(h.packets.size());
      for (unsigned k = 0;k<h.packets.size();++k)s.packet_totals[k].packet_id = k;
      for (unsigned i = 0;i<nc;++i) {
        auto areas = plate_areas(state[i], h.packets);
        unsigned plate = largest(areas), dom = 0;
        double volume = 0, birth = 0, continent = 0, tracer = 0;
        for (unsigned k = 0;k<h.packets.size();++k) {
          auto&p = state[i][k];
          if (p.area_m2>state[i][dom].area_m2)dom = k;
          volume+=p.volume_m3;
          birth+=p.birth_moment_m3_myr;
          tracer+=p.area_m2*h.packets[k].tracer_value;
          if (h.packets[k].material == "continental")continent+=p.area_m2;
          auto&t = s.packet_totals[k];
          t.area_m2+=p.area_m2;
          t.volume_m3+=p.volume_m3;
          t.birth_moment_m3_myr+=p.birth_moment_m3_myr;
          weighted[k] = add(weighted[k], scale(mesh.cell_centroid_unit[i], p.area_m2));
        }
        double mix = std::max(0.0, 1-areas[plate]/mesh.cell_area_m2[i]);
        s.cells.push_back( {
          i, plate, dom, continent/mesh.cell_area_m2[i], volume/mesh.cell_area_m2[i], s.time_myr-birth/volume, volume, mix, tracer/mesh.cell_area_m2[i]
        });
        if (mix>1e-12)++s.diagnostics.mixed_cell_count;
        s.diagnostics.mixed_area_fraction+=mix*mesh.cell_area_m2[i]/initial.area;
      }
      for (unsigned k = 0;k<h.packets.size();++k) {
        double n = norm(weighted[k]);
        s.packet_totals[k].centroid_unit = n>0?scale(weighted[k], 1/n):Vector3 {
          0, 0, 0
        };
      }
      for (auto&e:mesh.edges) {
        unsigned a = s.cells[e.left_cell].plate_id, b = s.cells[e.right_cell].plate_id;
        if (a == b)continue;
        double normal = (flux[e.id][b]-flux[e.id][a])/e.arc_length_m;
        double shear = r.radius_m*dot(sub(h.plates[b].omega_rad_per_myr, h.plates[a].omega_rad_per_myr), unit(cross(mesh.vertices_unit[e.a], mesh.vertices_unit[e.b])));
        std::string type = normal>r.boundary_rate_tolerance_m_per_myr?"divergent":normal<-r.boundary_rate_tolerance_m_per_myr?"convergent":std::abs(shear)>r.boundary_rate_tolerance_m_per_myr?"transform":"stationary";
        s.boundaries.push_back( {
          e.id, a, b, normal, shear, type
        });
      }
      auto all = totals(state);
      auto&l = s.ledger;
      l.present_area_m2 = all.area;
      l.present_volume_m3 = all.volume;
      l.present_birth_moment_m3_myr = all.birth;
      l.area_residual_m2 = all.area-(l.initial_area_m2+l.created_area_m2-l.removed_area_m2+l.deformation_area_delta_m2+l.unresolved_area_delta_m2+l.roundoff_area_delta_m2);
      l.volume_residual_m3 = all.volume-(l.initial_volume_m3+l.created_volume_m3-l.removed_volume_m3);
      l.birth_moment_residual_m3_myr = all.birth-(l.initial_birth_moment_m3_myr+l.created_birth_moment_m3_myr-l.removed_birth_moment_m3_myr);
      h.snapshots.push_back(std::move(s));
    };
    snapshot(0, {});
    for (unsigned output = 1;output <= r.steps;++output) {
      GlobalDiagnostics diag;
      std::array<int, 4>source_ids {
        -1, -1, -1, -1
      };
      for (unsigned substep = 0;substep<nsub;++substep) {
        double begin = (output-1)*r.dt_myr+substep*dt, end = (substep+1 == nsub)?output*r.dt_myr:begin+dt;
        ++diag.substeps;
        diag.max_cfl = std::max(diag.max_cfl, dt*maxrate);
        std::vector<std::array<double, 4>>fractions(nc);
        for (unsigned i = 0;i<nc;++i) {
          fractions[i] = plate_areas(state[i], h.packets);
          for (auto&x:fractions[i])x/=mesh.cell_area_m2[i];
        }
        // Eligibility uses complete pre-transport mixtures, not only dominant labels.
        std::vector<std::vector<GlobalSupport>>activities(nc);
        for (auto&e:mesh.edges)for (unsigned a = 0;a<4;++a)for (unsigned b = a+1;b<4;++b) {
          double contrast = fractions[e.left_cell][a]*fractions[e.right_cell][b]-fractions[e.left_cell][b]*fractions[e.right_cell][a];
          if (contrast == 0)continue;
          double relative = flux[e.id][b]-flux[e.id][a], oriented = (contrast>0?1:-1)*relative;
          if (std::abs(oriented) <= r.boundary_rate_tolerance_m_per_myr*e.arc_length_m)continue;
          GlobalSupport support {
            e.id, a, b, contrast, relative, oriented
          };
          activities[e.left_cell].push_back(support);
          activities[e.right_cell].push_back(support);
        }
        // One donor debit and identical receiver credit; all edges read the old state.
        auto before = totals(state);
        Inventory next = state;
        for (auto&e:mesh.edges)for (unsigned k = 0;k<h.packets.size();++k) {
          double q = flux[e.id][h.packets[k].birth_plate_id];
          if (q == 0)continue;
          unsigned from = q>0?e.left_cell:e.right_cell, to = q>0?e.right_cell:e.left_cell;
          double fraction = std::abs(q)*dt/mesh.cell_area_m2[from];
          const auto&src = state[from][k];
          auto&donor = next[from][k];
          auto&receiver = next[to][k];
          double a = src.area_m2*fraction, v = src.volume_m3*fraction, b = src.birth_moment_m3_myr*fraction;
          donor.area_m2-=a;
          receiver.area_m2+=a;
          donor.volume_m3-=v;
          receiver.volume_m3+=v;
          donor.birth_moment_m3_myr-=b;
          receiver.birth_moment_m3_myr+=b;
        }
        state = std::move(next);
        auto after = totals(state);
        diag.transport_area_before_m2 = before.area;
        diag.transport_area_after_m2 = after.area;
        diag.transport_volume_before_m3 = before.volume;
        diag.transport_volume_after_m3 = after.volume;
        diag.transport_birth_moment_before_m3_myr = before.birth;
        diag.transport_birth_moment_after_m3_myr = after.birth;
        diag.max_transport_area_residual_m2 = std::max(diag.max_transport_area_residual_m2, std::abs(after.area-before.area));
        diag.max_transport_volume_residual_m3 = std::max(diag.max_transport_volume_residual_m3, std::abs(after.volume-before.volume));
        diag.max_transport_birth_moment_residual_m3_myr = std::max(diag.max_transport_birth_moment_residual_m3_myr, std::abs(after.birth-before.birth));
        // Closure stage: supported recycling/deformation first, explicit unresolved fallback last.
        for (unsigned cell = 0;cell<nc;++cell) {
          double target = mesh.cell_area_m2[cell], delta = target-cell_area(state[cell]), tol = target*r.roundoff_relative_tolerance;
          diag.max_cell_pre_repair_area_fraction = std::max(diag.max_cell_pre_repair_area_fraction, std::abs(delta)/target);
          if (delta>0)diag.pre_repair_deficit_m2+=delta;
          else diag.pre_repair_excess_m2-=delta;
          auto choose = [&](bool opening, int plate, bool require_loser)->std::optional<GlobalSupport> {
            std::optional<GlobalSupport>best;
            double score = -1;
            for (const auto&a:activities[cell]) {
              if ((a.oriented_relative_flux_m2_per_myr>0) != opening)continue;
              if (plate >= 0 && a.plate_a != static_cast<unsigned>(plate) && a.plate_b != static_cast<unsigned>(plate))continue;
              if (require_loser && r.pair_polarity[a.plate_a][a.plate_b] != plate)continue;
              double weight = std::abs(a.fraction_contrast*a.oriented_relative_flux_m2_per_myr);
              if (weight>score) {
                score = weight;
                best = a;
              }
            }
            return best;
          };
          auto emit = [&](std::string kind, unsigned plate, std::optional<GlobalSupport>support, double a, double v, double b, std::optional<unsigned>packet =  {}) {
            int other = -1;
            if (support)other = static_cast<int>(support->plate_a == plate?support->plate_b:support->plate_a);
            h.events.push_back( {
              std::move(kind), begin, end, cell, plate, other, packet, support, a, v, b
            });
          };
          if (delta < -tol) {
            double excess = -delta;
            for (unsigned plate = 0;plate<4 && excess>tol;++plate) {
              auto support = choose(false, static_cast<int>(plate), true);
              if (!support)continue;
              double available = 0;
              for (unsigned k = 0;k<h.packets.size();++k)if (h.packets[k].birth_plate_id == plate && h.packets[k].material == "oceanic")available+=state[cell][k].area_m2;
              if (available <= 0)continue;
              double removed = std::min(excess, available), fraction = removed/available, volume = 0, birth = 0;
              for (unsigned k = 0;k<h.packets.size();++k)if (h.packets[k].birth_plate_id == plate && h.packets[k].material == "oceanic") {
                auto&p = state[cell][k];
                volume+=p.volume_m3*fraction;
                birth+=p.birth_moment_m3_myr*fraction;
                p.area_m2*=1-fraction;
                p.volume_m3*=1-fraction;
                p.birth_moment_m3_myr*=1-fraction;
              }
              ledger.removed_area_m2+=removed;
              ledger.removed_volume_m3+=volume;
              ledger.removed_birth_moment_m3_myr+=birth;
              emit("oceanic_removal",plate,support,-removed,-volume,-birth);
              excess-=removed;
            }
            for (unsigned plate = 0;plate<4 && excess>tol;++plate) {
              auto support = choose(false, static_cast<int>(plate), false);
              if (!support)continue;
              double capacity = 0;
              for (unsigned k = 0;k<h.packets.size();++k)if (h.packets[k].birth_plate_id == plate && h.packets[k].material == "continental")capacity+=std::max(0.0,state[cell][k].area_m2-state[cell][k].volume_m3/r.max_thickness_m);
              if (capacity <= 0)continue;
              double used = std::min(excess, capacity);
              for (unsigned k = 0;k<h.packets.size();++k)if (h.packets[k].birth_plate_id == plate && h.packets[k].material == "continental") {
                auto&p = state[cell][k];
                p.area_m2-=used/capacity*std::max(0.0, p.area_m2-p.volume_m3/r.max_thickness_m);
              }
              ledger.deformation_area_delta_m2-=used;
              emit("continental_compression",plate,support,-used,0,0);
              excess-=used;
            }
          }
          else if (delta>tol) {
            double deficit = delta, extended = 0;
            for (unsigned plate = 0;plate<4 && deficit>tol;++plate) {
              auto support = choose(true, static_cast<int>(plate), false);
              if (!support)continue;
              double capacity = 0;
              for (unsigned k = 0;k<h.packets.size();++k)if (h.packets[k].birth_plate_id == plate && h.packets[k].material == "continental")capacity+=std::max(0.0,state[cell][k].volume_m3*r.breakup_stretch/r.continental_thickness_m-state[cell][k].area_m2);
              if (capacity <= 0)continue;
              double used = std::min(deficit, capacity);
              for (unsigned k = 0;k<h.packets.size();++k)if (h.packets[k].birth_plate_id == plate && h.packets[k].material == "continental") {
                auto&p = state[cell][k];
                p.area_m2+=used/capacity*std::max(0.0, p.volume_m3*r.breakup_stretch/r.continental_thickness_m-p.area_m2);
              }
              ledger.deformation_area_delta_m2+=used;
              emit("continental_extension",plate,support,used,0,0);
              deficit-=used;
              extended+=used;
              if (deficit>tol && capacity>tol && used>tol && used >= capacity)emit("continental_breakup",plate,support,0,0,0);
            }
            auto support = choose(true, -1, false);
            if (deficit>tol && support) {
              unsigned a = support->plate_a, b = support->plate_b, plate = fractions[cell][a] >= fractions[cell][b]?a:b;
              int id = source_ids[plate];
              double birth_start = begin+(end-begin)*(extended/delta), birth = 0.5*(birth_start+end), v = deficit*r.oceanic_thickness_m;
              if (id<0) {
                id = static_cast<int>(h.packets.size());
                source_ids[plate] = id;
                h.packets.push_back( {
                  static_cast<unsigned>(id),plate,"oceanic",birth_start,end,birth,r.oceanic_density_kg_m3,0,0,r.source_tracer_value
                });
                for (auto&row:state)row.resize(h.packets.size());
              }
              auto&meta = h.packets[id];
              double weighted = meta.birth_time_myr*meta.reference_volume_m3+birth*v;
              meta.reference_area_m2+=deficit;
              meta.reference_volume_m3+=v;
              meta.birth_time_myr = weighted/meta.reference_volume_m3;
              meta.birth_start_myr = std::min(meta.birth_start_myr, birth_start);
              meta.birth_end_myr = std::max(meta.birth_end_myr, end);
              auto&p = state[cell][id];
              p.area_m2+=deficit;
              p.volume_m3+=v;
              p.birth_moment_m3_myr+=birth*v;
              ledger.created_area_m2+=deficit;
              ledger.created_volume_m3+=v;
              ledger.created_birth_moment_m3_myr+=birth*v;
              emit("oceanic_creation",plate,support,deficit,v,birth*v,static_cast<unsigned>(id));
              h.events.back().start_time_myr = birth_start;
            }
          }
          // No material is pruned. Small geometry residuals are recorded as roundoff,
          // while larger unsupported corrections remain separately visible.
          double remaining = target-cell_area(state[cell]);
          if (remaining != 0) {
            double area = cell_area(state[cell]);
            if (!(area>0) || !std::isfinite(area))throw std::runtime_error("empty or nonfinite global closure inventory");
            double factor = target/area;
            for (auto&p:state[cell])p.area_m2*=factor;
            if (std::abs(remaining) <= tol) {
              ledger.roundoff_area_delta_m2+=remaining;
              ledger.roundoff_area_abs_m2+=std::abs(remaining);
              diag.roundoff_area_delta_m2+=remaining;
              diag.roundoff_area_abs_m2+=std::abs(remaining);
            }
            else {
              ledger.unresolved_area_delta_m2+=remaining;
              ledger.unresolved_area_abs_m2+=std::abs(remaining);
              diag.unresolved_area_delta_m2+=remaining;
              diag.unresolved_area_abs_m2+=std::abs(remaining);
              emit(remaining>0?"unresolved_extension":"unresolved_compression",largest(fractions[cell]), {},
              remaining, 0, 0);
            }
          }
          for (auto&p:state[cell])if (!std::isfinite(p.area_m2) || !std::isfinite(p.volume_m3) || !std::isfinite(p.birth_moment_m3_myr) || p.area_m2<0 || p.volume_m3<0 || (p.volume_m3>0 && (p.area_m2 <= 0 || p.volume_m3/p.area_m2>r.max_thickness_m*(1+1e-12))))throw std::runtime_error("global material or thickness left declared numerical bounds");
        }
      }
      snapshot(output, diag);
    }
    h.final_allocations = std::move(state);
    return h;
  }

  std::string global_history_json(const GlobalHistory&h) {
    auto o = stream();
    o
        << "{\"schema_version\":"
        << quote(global_schema_version)
        << ",\"model_version\":"
        << quote(global_model_version)
        << ",\"recipe_id\":"
        << quote(h.recipe_id)
        << ",\"recipe\":"
        << global_recipe_json(h.recipe)
        << ",\"scope\":\"Conservative coarse spherical mixture laboratory with prescribed plate poles, authored recycling polarity and explicitly measured unresolved deformation. Fixed grid and diffusive interfaces; no force balance, geological reconstruction, terrain or visual fidelity.\",\"units\":{\"length\":\"metre\",\"area\":\"m2\",\"volume\":\"m3\",\"time\":\"Myr\",\"density\":\"kg/m3\",\"angle\":\"radian\",\"birth_moment\":\"m3*Myr\"},\"allocation_tuple\":[\"packet_id\",\"area_m2\",\"volume_m3\",\"birth_moment_m3_myr\"],\"mesh\":{\"vertices_unit\":[";
    bool first = true;
    for (auto v:h.mesh.vertices_unit) {
      if (!first)o<<',';
      first = false;
      vec(o, v);
    }
    o<<"],\"faces\":[";
    first = true;
    for (auto f:h.mesh.faces) {
      if (!first)o<<',';
      first = false;
      o<<'['<<f[0]<<','<<f[1]<<','<<f[2]<<']';
    }
    o<<"],\"cell_area_m2\":[";
    first = true;
    for (double a:h.mesh.cell_area_m2) {
      if (!first)o<<',';
      first = false;
      o<<a;
    }
    o<<"],\"cell_centroid_unit\":[";
    first = true;
    for (auto v:h.mesh.cell_centroid_unit) {
      if (!first)o<<',';
      first = false;
      vec(o, v);
    }
    o<<"],\"edges\":[";
    first = true;
    for (auto&e:h.mesh.edges) {
      if (!first)o<<',';
      first = false;
      o
          << "{\"id\":"
          << e.id
          << ",\"vertices\":["
          << e.a
          << ','
          << e.b
          << "],\"left_cell\":"
          << e.left_cell
          << ",\"right_cell\":"
          << e.right_cell
          << ",\"arc_length_m\":"
          << e.arc_length_m
          << '}';
    }
    o<<"]},\"plates\":";
    write_plates(o, h.plates, false);
    o<<",\"packets\":[";
    first = true;
    for (auto&p:h.packets) {
      if (!first)o<<',';
      first = false;
      o<<"{\"id\":"<<p.id<<",\"birth_plate_id\":"<<p.birth_plate_id<<",\"material\":"<<quote(p.material);
#define PNUM(x) o<<",\"" #x "\":"<<p.x
      PNUM(birth_start_myr);
      PNUM(birth_end_myr);
      PNUM(birth_time_myr);
      PNUM(density_kg_m3);
      PNUM(reference_area_m2);
      PNUM(reference_volume_m3);
      PNUM(tracer_value);
#undef PNUM
      o<<'}';
    }
    o<<"],\"snapshots\":[";
    first = true;
    for (auto&s:h.snapshots) {
      if (!first)o<<',';
      first = false;
      o<<"{\"index\":"<<s.index<<",\"time_myr\":"<<s.time_myr<<",\"elapsed_seconds\":"<<s.elapsed_seconds<<",\"cells\":[";
      bool item = true;
      for (auto&c:s.cells) {
        if (!item)o<<',';
        item = false;
        o<<"{\"id\":"<<c.id<<",\"plate_id\":"<<c.plate_id<<",\"dominant_packet_id\":"<<c.dominant_packet_id;
#define CNUM(x) o<<",\"" #x "\":"<<c.x
        CNUM(continental_fraction);
        CNUM(thickness_m);
        CNUM(mean_age_myr);
        CNUM(volume_m3);
        CNUM(mixed_fraction);
        CNUM(tracer_fraction);
#undef CNUM
        o<<'}';
      }
      o<<"],\"boundaries\":[";
      item = true;
      for (auto&b:s.boundaries) {
        if (!item)o<<',';
        item = false;
        o
            << "{\"edge_id\":"
            << b.edge_id
            << ",\"left_plate_id\":"
            << b.left_plate_id
            << ",\"right_plate_id\":"
            << b.right_plate_id
            << ",\"normal_rate_m_per_myr\":"
            << b.normal_rate_m_per_myr
            << ",\"shear_rate_m_per_myr\":"
            << b.shear_rate_m_per_myr
            << ",\"type\":"
            << quote(b.type)
            << '}';
      }
      o<<"],\"packet_totals\":[";
      item = true;
      for (auto&p:s.packet_totals) {
        if (!item)o<<',';
        item = false;
        o
            << "{\"packet_id\":"
            << p.packet_id
            << ",\"area_m2\":"
            << p.area_m2
            << ",\"volume_m3\":"
            << p.volume_m3
            << ",\"birth_moment_m3_myr\":"
            << p.birth_moment_m3_myr
            << ",\"centroid_unit\":";
        vec(o, p.centroid_unit);
        o<<'}';
      }
      o<<"],\"ledger\":{\"initial_area_m2\":"<<s.ledger.initial_area_m2;
      auto&l = s.ledger;
#define LNUM(x) o<<",\"" #x "\":"<<l.x
      LNUM(created_area_m2);
      LNUM(removed_area_m2);
      LNUM(deformation_area_delta_m2);
      LNUM(present_area_m2);
      LNUM(area_residual_m2);
      LNUM(initial_volume_m3);
      LNUM(created_volume_m3);
      LNUM(removed_volume_m3);
      LNUM(present_volume_m3);
      LNUM(volume_residual_m3);
      LNUM(unresolved_area_delta_m2);
      LNUM(unresolved_area_abs_m2);
      LNUM(roundoff_area_delta_m2);
      LNUM(roundoff_area_abs_m2);
      LNUM(initial_birth_moment_m3_myr);
      LNUM(created_birth_moment_m3_myr);
      LNUM(removed_birth_moment_m3_myr);
      LNUM(present_birth_moment_m3_myr);
      LNUM(birth_moment_residual_m3_myr);
#undef LNUM
      auto&d = s.diagnostics;
      o<<"},\"diagnostics\":{\"substeps\":"<<d.substeps;
#define DNUM(x) o<<",\"" #x "\":"<<d.x
      DNUM(max_cfl);
      DNUM(mixed_cell_count);
      DNUM(mixed_area_fraction);
      DNUM(pre_repair_deficit_m2);
      DNUM(pre_repair_excess_m2);
      DNUM(unresolved_area_delta_m2);
      DNUM(unresolved_area_abs_m2);
      DNUM(roundoff_area_delta_m2);
      DNUM(roundoff_area_abs_m2);
      DNUM(max_cell_pre_repair_area_fraction);
      DNUM(transport_area_before_m2);
      DNUM(transport_area_after_m2);
      DNUM(transport_volume_before_m3);
      DNUM(transport_volume_after_m3);
      DNUM(transport_birth_moment_before_m3_myr);
      DNUM(transport_birth_moment_after_m3_myr);
      DNUM(max_transport_area_residual_m2);
      DNUM(max_transport_volume_residual_m3);
      DNUM(max_transport_birth_moment_residual_m3_myr);
#undef DNUM
      o<<"}}";
      if (o.tellp()>static_cast<std::streamoff>(max_global_json_bytes))throw std::length_error("global history exceeds 16 MiB output limit");
    }
    o<<"],\"events\":[";
    first = true;
    for (auto&e:h.events) {
      if (!first)o<<',';
      first = false;
      o
          << "{\"kind\":"
          << quote(e.kind)
          << ",\"start_time_myr\":"
          << e.start_time_myr
          << ",\"end_time_myr\":"
          << e.end_time_myr
          << ",\"cell_id\":"
          << e.cell_id
          << ",\"plate_id\":"
          << e.plate_id
          << ",\"other_plate_id\":"
          << e.other_plate_id
          << ",\"packet_id\":";
      if (e.packet_id)o<<*e.packet_id;
      else o<<"null";
      o<<",\"boundary_edges\":[";
      if (e.support)o<<e.support->edge_id;
      o
          << "],\"area_delta_m2\":"
          << e.area_delta_m2
          << ",\"volume_delta_m3\":"
          << e.volume_delta_m3
          << ",\"birth_moment_delta_m3_myr\":"
          << e.birth_moment_delta_m3_myr
          << ",\"support\":";
      if (e.support) {
        auto&a = *e.support;
        o
            << "{\"edge_id\":"
            << a.edge_id
            << ",\"plate_a\":"
            << a.plate_a
            << ",\"plate_b\":"
            << a.plate_b
            << ",\"fraction_contrast\":"
            << a.fraction_contrast
            << ",\"relative_flux_m2_per_myr\":"
            << a.relative_flux_m2_per_myr
            << ",\"oriented_relative_flux_m2_per_myr\":"
            << a.oriented_relative_flux_m2_per_myr
            << '}';
      }
      else o<<"null";
      o<<'}';
    }
    o<<"],\"final_allocations\":[";
    for (unsigned i = 0;i<h.final_allocations.size();++i) {
      if (i)o<<',';
      o<<"{\"cell_id\":"<<i<<",\"contents\":[";
      first = true;
      for (unsigned k = 0;k<h.final_allocations[i].size();++k) {
        auto&p = h.final_allocations[i][k];
        if (p.area_m2 == 0 && p.volume_m3 == 0 && p.birth_moment_m3_myr == 0)continue;
        if (!first)o<<',';
        first = false;
        o<<'['<<k<<','<<p.area_m2<<','<<p.volume_m3<<','<<p.birth_moment_m3_myr<<']';
      }
      o<<"]}";
      if (o.tellp()>static_cast<std::streamoff>(max_global_json_bytes))throw std::length_error("global history exceeds 16 MiB output limit");
    }
    o<<"]}";
    auto result = o.str();
    if (result.size()>max_global_json_bytes)throw std::length_error("global history exceeds 16 MiB output limit");
    return result;
  }
}
// namespace planet
