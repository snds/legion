// Independent public-header adapter. Expected mathematics lives in the frozen
// Python oracle; this file only invokes public operations and exposes results.
#include "planet/terrain_view.hpp"
#include <cfenv>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>

std::string read(const char* path) {
  std::ifstream stream(path);
  if (!stream) throw std::runtime_error("fixture unavailable");
  return {std::istreambuf_iterator<char>(stream), {}};
}
template<class F> bool rejects(F fn) {
  try { fn(); } catch (const std::invalid_argument&) { return true; }
  return false;
}
void invariant_checks(const planet::TerrainSource& source, const planet::TerrainViewRequest& request) {
  const auto source_before = source;
  const auto request_before = request;
  auto catalog = planet::prepare_terrain_view_catalog(source);
  const auto copy = catalog;
  const auto plan = planet::build_terrain_view(catalog, request);
  const auto text = planet::terrain_view_plan_json(plan);
  const auto transfer = planet::terrain_view_request_text(catalog, request);
  std::cout << "{\"checks\":{";
  bool first = true;
  auto report = [&](const char* name, bool ok) {if (!first) std::cout << ','; first=false; std::cout << '"' << name << "\":" << (ok?"true":"false");};
  auto mutation = [&](const char* name, auto mutate) {auto bad=plan; mutate(bad); report(name,rejects([&]{(void)planet::terrain_view_plan_json(bad);}));};
  report("request_text_roundtrip", planet::parse_terrain_view_request(catalog, transfer)==request);
  report("catalog_copy_same_plan", planet::terrain_view_plan_json(planet::build_terrain_view(copy, request))==text);
  auto external_source=source; auto independent_catalog=planet::prepare_terrain_view_catalog(external_source);
  external_source.ground_z_m[0] += 123;
  report("catalog_owns_source_copy", independent_catalog.source()==source);
  const auto decision=planet::select_terrain_view(catalog, request);
  report("cheap_select_same_full_plan", decision.plan_id==plan.plan_id && decision.geometry_revision_id==plan.terrain.revision_id && decision.selection==plan.selection);
  report("cheap_evaluate_same_full_plan", planet::evaluate_terrain_view(catalog,request,plan.selection.leaf_keys)==plan.selection);
  report("source_request_unchanged", source==source_before && request==request_before);
  mutation("mutated_source_id", [](auto& p){p.source_id="fnv1a64-0000000000000000";});
  mutation("mutated_plan_id", [](auto& p){p.plan_id="fnv1a64-0000000000000000";});
  mutation("mutated_view", [](auto& p){p.request.view.principal_x_px+=1;});
  mutation("mutated_policy", [](auto& p){p.request.policy.merge_ratio=.2;});
  mutation("mutated_nested_source", [](auto& p){p.terrain.source.ground_z_m[0]+=1;});
  mutation("mutated_nested_source_id", [](auto& p){p.terrain.source_id="fnv1a64-0000000000000000";});
  mutation("mutated_mesh_revision", [](auto& p){p.terrain.revision_id=p.plan_id;});
  mutation("mutated_hidden_partition_policy", [](auto& p){p.terrain.request.max_error_m=1;});
  mutation("mutated_partition_keys", [](auto& p){p.terrain.request.leaf_keys.push_back("L0-X0-Y0");});
  mutation("mutated_vertex", [](auto& p){p.terrain.vertices[0].position_m[0]+=1;});
  mutation("mutated_triangle", [](auto& p){std::swap(p.terrain.triangles[0][0],p.terrain.triangles[0][1]);});
  mutation("mutated_geometry_bound", [](auto& p){p.terrain.hierarchy[0].mask_error_m[0]+=1;});
  mutation("mutated_catalog_xy_upload", [](auto& p){p.catalog[0].upload_bound_m[0]=0;});
  mutation("mutated_catalog_expansion", [](auto& p){p.catalog[0].expanded_min_m[1]+=1;});
  mutation("mutated_catalog_coverage", [](auto& p){p.catalog.pop_back();});
  mutation("mutated_leaf_bound", [](auto& p){p.selection.leaves[0].bound_px=12345;});
  mutation("mutated_depth_bound", [](auto& p){p.selection.leaves[0].depth_min_m+=1;});
  mutation("mutated_projection_factor", [](auto& p){p.selection.leaves[0].projection_factors_px[0]+=1;});
  mutation("mutated_quantization_reason", [](auto& p){p.selection.leaves[0].reason="unknown";});
  mutation("mutated_ready", [](auto& p){p.selection.within_budget=!p.selection.within_budget;});
  mutation("mutated_resolution_limit", [](auto& p){p.selection.resolution_limited=!p.selection.resolution_limited;});
  mutation("mutated_worst_leaf", [](auto& p){p.selection.worst_leaf="L99-X0-Y0";});
  mutation("mutated_pin_satisfied", [](auto& p){p.selection.pin_satisfied=!p.selection.pin_satisfied;});
  auto eval=plan.selection; eval.bound_px=123;
  report("mutated_evaluation_rejected", rejects([&]{(void)planet::terrain_view_evaluation_json(catalog,request,eval);}));
  report("hole_committed_partition_rejected", rejects([&]{(void)planet::evaluate_terrain_view(catalog,request,{"L1-X0-Y0"});}));
  report("duplicate_committed_partition_rejected", rejects([&]{(void)planet::evaluate_terrain_view(catalog,request,{"L0-X0-Y0","L0-X0-Y0"});}));
  report("wrong_spelling_committed_partition_rejected", rejects([&]{(void)planet::evaluate_terrain_view(catalog,request,{"L00-X0-Y0"});}));
  auto previous=request; previous.policy.previous_source_id="fnv1a64-0000000000000000"; previous.policy.previous_leaf_keys={"L0-X0-Y0"};
  report("wrong_previous_source_rejected", rejects([&]{(void)planet::select_terrain_view(catalog,previous);}));
  auto old_request=planet::TerrainRequest{}; old_request.selection="finest"; old_request.leaf_keys={"L0-X0-Y0"};
  report("legacy_preset_hidden_keys_rejected", rejects([&]{(void)planet::build_terrain(source,old_request);}));
  const double nan=std::numeric_limits<double>::quiet_NaN();
  report("nonfinite_projected_point_rejected", rejects([&]{(void)planet::project_terrain_point(request.view,{nan,0,0});}));
  auto bad_view=request.view; bad_view.right[0]=nan;
  report("nonfinite_projection_basis_rejected", rejects([&]{(void)planet::project_terrain_point(bad_view,{0,0,0});}));
  auto moved=std::move(catalog);
  report("moved_catalog_rejected", rejects([&]{(void)planet::select_terrain_view(catalog,request);}));
  report("moved_destination_works", planet::select_terrain_view(moved,request)==decision);
  const int initial_round=std::fegetround();
  const bool rounding_set=std::fesetround(FE_DOWNWARD)==0;
  report("nondefault_rounding_available", rounding_set);
  if(rounding_set) {
    report("rounding_prepare_rejected", rejects([&]{(void)planet::prepare_terrain_view_catalog(source);}));
    report("rounding_select_rejected", rejects([&]{(void)planet::select_terrain_view(copy,request);}));
    report("rounding_evaluate_rejected", rejects([&]{(void)planet::evaluate_terrain_view(copy,request,plan.selection.leaf_keys);}));
    report("rounding_build_rejected", rejects([&]{(void)planet::build_terrain_view(copy,request);}));
    report("rounding_serialize_rejected", rejects([&]{(void)planet::terrain_view_plan_json(plan);}));
    report("rounding_parse_rejected", rejects([&]{(void)planet::parse_terrain_view_request(copy,transfer);}));
    report("rounding_transfer_rejected", rejects([&]{(void)planet::terrain_view_request_text(copy,request);}));
    report("rounding_project_rejected", rejects([&]{(void)planet::project_terrain_point(request.view,{0,0,0});}));
    (void)std::fesetround(initial_round);
  }
  std::cout << "},\"source_unchanged\":" << (source==source_before?"true":"false") << "}\n";
}
int main(int argc,char** argv) {
  try {
    std::cout << std::setprecision(17);
    if(argc<4) throw std::invalid_argument("mode source view [keys points] required");
    const auto source=planet::parse_terrain_source(read(argv[2]));
    const auto catalog=planet::prepare_terrain_view_catalog(source);
    const auto request=planet::parse_terrain_view_request(catalog,read(argv[3]));
    if(std::string(argv[1])=="invariants" && argc==4) {invariant_checks(source,request);return 0;}
    if(std::string(argv[1])!="sample" || argc!=6) throw std::invalid_argument("invalid mode/arguments");
    const auto before=source;
    std::ifstream keys_stream(argv[4]); if(!keys_stream) throw std::invalid_argument("keys missing");
    std::vector<std::string> keys; std::string key; while(keys_stream>>key) keys.push_back(key);
    const auto evaluation=planet::evaluate_terrain_view(catalog,request,keys);
    std::cout << "{\"kind\":\"evaluation\",\"data\":" << planet::terrain_view_evaluation_json(catalog,request,evaluation) << "}\n";
    const auto decision=planet::select_terrain_view(catalog,request);
    std::cout << "{\"kind\":\"decision\",\"plan_id\":\"" << decision.plan_id << "\",\"geometry_revision_id\":\"" << decision.geometry_revision_id << "\",\"data\":" << planet::terrain_view_evaluation_json(catalog,request,decision.selection) << "}\n";
    std::ifstream points(argv[5]); if(!points) throw std::invalid_argument("points missing");
    std::array<double,3> point; unsigned count=0;
    while(points>>point[0]>>point[1]>>point[2]) {
      const auto projection=planet::project_terrain_point(request.view,point);
      std::cout << "{\"kind\":\"projection\",\"point_m\":[" << point[0] << ',' << point[1] << ',' << point[2] << "],\"pixel\":";
      if(projection) std::cout << '[' << (*projection)[0] << ',' << (*projection)[1] << ']'; else std::cout << "null";
      std::cout << "}\n"; ++count;
    }
    std::cout << "{\"kind\":\"summary\",\"count\":" << count << ",\"source_unchanged\":" << (source==before?"true":"false") << "}\n";
    return 0;
  } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 2;}
}
