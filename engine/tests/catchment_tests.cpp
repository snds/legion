#include "planet/catchment.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>
namespace {
  int failures=0;
  void check(bool value, const char* message) {
    if (!value) {
      ++failures;
      std::cerr<<message<<'\n';
    }
  }
  void near(double a, double b, double tolerance=1e-10) {
    check(std::abs(a-b)<=tolerance*std::max( {
      1.0, std::abs(a), std::abs(b)
    }),
    "numeric comparison");
  }
  template<class F> void rejects(F f) {
    bool failed=false;
    try {
      f();
    }
    catch (const std::exception&) {
      failed=true;
    }
    check(failed,"invalid request rejected");
  }
  void audit(const planet::CatchmentHistory&h) {
    auto&g=h.grid;
    double area=std::accumulate(g.node_area_m2.begin(), g.node_area_m2.end(), 0.0);
    near(area, h.recipe.width_m*h.recipe.width_m);
    for (auto&s:h.snapshots) {
      long double rock=0, sed=0, lake=0;
      std::vector<bool>ranks(g.node_area_m2.size(), false);
      for (unsigned i=0;i<g.node_area_m2.size();++i) {
        rock+=g.node_area_m2[i]*(s.bedrock_z_m[i]-g.base_z_m[i]);
        sed+=s.sediment_solid_m3[i];
        near(s.ground_z_m[i], s.bedrock_z_m[i]+s.sediment_solid_m3[i]/g.node_area_m2[i]);
        if (g.authored_lake_mask[i])lake+=g.node_area_m2[i]*s.water_depth_m[i];
        check(s.sediment_solid_m3[i]>=0,"nonnegative sediment");
        check(s.routing_rank[i]<ranks.size() && !ranks[s.routing_rank[i]],"routing rank permutation");
        ranks[s.routing_rank[i]]=true;
        int j=s.receiver_id[i];
        if(j>=0)check(std::pair(s.routing_z_m[j],s.routing_rank[j])<std::pair(s.routing_z_m[i],s.routing_rank[i]),"receiver descends routing order");
        unsigned length=0;
        int at=static_cast<int>(i);
        while (at>=0 && length++<=g.node_area_m2.size())at=s.receiver_id[at];
        check(length<=g.node_area_m2.size()+1 && (at==-1 || at==-2),"drainage terminates without cycle");
      }
      const auto&w=s.water_ledger;
      near(w.initial_storage_m3+w.precipitation_m3+w.boundary_inflow_m3, w.infiltration_export_m3+w.ocean_export_m3+w.present_storage_m3);
      near(static_cast<double>(lake), w.present_storage_m3);
      const auto&v=s.solid_ledger;
      near(static_cast<double>(rock), v.present_bedrock_m3);
      near(static_cast<double>(sed), v.present_sediment_m3);
      near(v.initial_bedrock_m3+v.initial_sediment_m3+v.boundary_inflow_m3, v.present_bedrock_m3+v.present_sediment_m3+v.export_m3);
    }
  }
}
int main() {
  near(planet::lake_capacity( {
    1, 1, 1, 1
  },
  {
    0, 1, 1, 2
  },
  3), 8);
  near(planet::lake_level( {
    1, 1, 1, 1
  },
  {
    0, 1, 1, 2
  },
  1), 1);
  near(planet::lake_level( {
    1, 1, 1, 1
  },
  {
    0, 1, 1, 2
  },
  4), 2);
  near(planet::lake_level( {
    1, 1, 1, 1
  },
  {
    0, 1, 1, 2
  },
  5), 2.25);
  rejects([] {
    (void)planet::lake_level( {
      1
    },
    {
      0
    },
    -1);
  });
  planet::GlobalRecipe pr;
  auto parent=planet::compile_global(pr);
  for (auto name: {
    "mountain-coast","closed-basin","lake-spill","plane"
  }) {
    auto r=planet::catchment_preset(name);
    r.resolution=16;
    auto h=planet::compile_catchment(parent, r);
    audit(h);
    auto&last=h.snapshots.back();
    check(planet::catchment_history_json(h).size()<planet::max_catchment_json_bytes,"bounded serialization");
    if(r.case_name=="closed-basin")check(last.lake->stored_water_m3>0 && last.water_ledger.ocean_export_m3==0,"closed reservoir stores rainfall");
    if(r.case_name=="lake-spill")check(std::any_of(h.events.begin(),h.events.end(),[](auto&e) {
      return e.kind=="lake_filled";
    }) && last.water_ledger.ocean_export_m3>0,
    "lake actually fills and spills");
    if(r.case_name=="mountain-coast")check(last.solid_ledger.bedrock_eroded_m3>0 && last.solid_ledger.deposited_m3>0 && last.solid_ledger.export_m3>0,"mountain erosion deposition export");
    r.source_cell=h.recipe.source_cell;
    check(planet::compile_catchment(parent,r).recipe_id==h.recipe_id,"auto and explicit source identity");
    if(r.case_name=="plane") {
      auto q=planet::query_catchment_surface(h, 20, 0, 0);
      near(q.point_local_m[2], r.plane_slope*r.width_m/2);
      check(q.triangle_id==2*((r.resolution/2-1)*r.resolution+r.resolution/2-1),"shared vertex chooses lowest triangle");
      rejects([&] {
        (void)planet::query_catchment_surface(h, 0, r.width_m, 0);
      });
    }
  }
  auto early=planet::catchment_preset("plane");early.epoch_index=3;early.resolution=16;early.steps=1;
  auto early_history=planet::compile_catchment(parent,early);audit(early_history);
  near(early_history.global_cell.continental_fraction,parent.snapshots[3].cells[early_history.recipe.source_cell].continental_fraction,0);
  auto r=planet::catchment_preset("plane");
  r.resolution=16;
  r.rain_m_per_year=0;
  r.erosion_m_per_year=1;
  r.discharge_exponent=0;
  r.transport_coefficient=1;
  unsigned source=8*17+15;
  r.inflows= {
    {
      source, 1, 0
    }
  };
  r.steps=10;
  r.dt_years=50;
  auto coarse=planet::compile_catchment(parent, r);
  audit(coarse);
  r.steps=20;
  r.dt_years=25;
  auto fine=planet::compile_catchment(parent, r);
  audit(fine);
  double exact=40*std::exp(-500.0/2000.0);
  double ec=std::abs(coarse.snapshots.back().ground_z_m[source]-exact), ef=std::abs(fine.snapshots.back().ground_z_m[source]-exact);
  check(ef<ec*0.6,"constant-Q n=1 incision converges to exponential");
  std::cout<<"Incision errors "<<ec<<" -> "<<ef<<'\n';
  r.bedrock_inventory_m=0.01;
  auto exhausted=planet::compile_catchment(parent, r);
  audit(exhausted);
  check(std::any_of(exhausted.events.begin(), exhausted.events.end(), [](auto&e) {
    return e.kind=="material_exhausted";
  }),
  "finite bedrock exhaustion recorded");
  r.width_m=std::numeric_limits<double>::quiet_NaN();
  rejects([&] {
    (void)planet::compile_catchment(parent, r);
  });
  r=planet::catchment_preset("plane");
  r.resolution=64;
  r.steps=20;
  rejects([&] {
    (void)planet::compile_catchment(parent, r);
  });
  r.resolution=16;
  r.steps=1;
  r.epoch_index=21;
  rejects([&] {
    (void)planet::compile_catchment(parent, r);
  });
  double previous_error=1e100;
  for(unsigned resolution : {16u,32u,64u}) {
    auto basin=planet::catchment_preset("closed-basin");basin.resolution=resolution;basin.steps=1;
    auto h=planet::compile_catchment(parent,basin);
    std::vector<double>a,z;
    for(unsigned i=0;i<h.grid.node_area_m2.size();++i)if(h.grid.authored_lake_mask[i]) {
      a.push_back(h.grid.node_area_m2[i]);z.push_back(h.snapshots[0].ground_z_m[i]);
    }
    const double exact_volume=std::acos(-1.0)*basin.width_m*basin.width_m*100.0/(2*basin.relief_m);
    const double error=std::abs(planet::lake_capacity(a,z,10)-exact_volume);
    check(error<previous_error,"lumped paraboloid lake capacity converges to continuum");previous_error=error;
    std::cout<<"Lake volume error N="<<resolution<<": "<<error<<'\n';
  }
  auto largest=planet::catchment_preset("mountain-coast");largest.resolution=64;largest.steps=8;
  auto big=planet::compile_catchment(parent,largest);audit(big);
  auto bytes=planet::catchment_history_json(big).size()+1;
  check(bytes<=16*1024*1024,"maximum saved-node dimensions fit stdout");
  std::cout<<"Maximum regional fixture bytes "<<bytes<<'\n';
  return failures?1:0;
}
