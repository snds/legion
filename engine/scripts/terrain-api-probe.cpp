// Independently authored public-API driver. No production algorithms are copied.
#include "planet/terrain.hpp"
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>

template<class T> void triple(const T& values) {
  std::cout << '[' << values[0] << ',' << values[1] << ',' << values[2] << ']';
}
void query_json(const planet::TerrainSurfaceQuery& q) {
  std::cout << "{\"source_id\":\"" << q.source_id << "\",\"revision_id\":\"" << q.revision_id
            << "\",\"leaf_key\":\"" << q.leaf_key << "\",\"triangle_id\":" << q.triangle_id << ",\"node_ids\":";
  triple(q.node_ids);
  std::cout << ",\"barycentric\":"; triple(q.barycentric);
  std::cout << ",\"position_m\":"; triple(q.position_m);
  std::cout << ",\"normal_local_unit\":"; triple(q.normal_unit);
  std::cout << ",\"source_height_m\":" << q.source_height_m << ",\"source_error_m\":" << q.source_error_m << '}';
}
template<class F> bool rejects(F function) {
  try { function(); } catch (const std::invalid_argument&) { return true; }
  return false;
}
std::string read(const char* path) {
  std::ifstream stream(path);
  if (!stream) throw std::runtime_error("fixture unavailable");
  return {std::istreambuf_iterator<char>(stream), {}};
}
void invariant_checks() {
  planet::GlobalRecipe global_recipe;
  const auto parent = planet::compile_global(global_recipe);
  auto recipe = planet::catchment_preset("plane");
  recipe.resolution = 16; recipe.steps = 1; recipe.dt_years = 1;
  const auto history = planet::compile_catchment(parent, recipe);
  const auto original_history = planet::catchment_history_json(history);
  const auto source = planet::extract_terrain_source(history, 1);
  const auto original_source = source;
  const auto original_text = planet::terrain_source_text(source);
  auto mesh = planet::build_terrain(source);
  const auto original_mesh = mesh;
  const auto before_queries = planet::terrain_mesh_json(mesh);
  (void)planet::query_terrain_surface(mesh, 0, 0);
  (void)planet::query_terrain_source(source, 0, 0);
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  auto bad_mesh = mesh;
  bad_mesh.vertices[0].position_m[2] += 1;
  auto bad_source = source; bad_source.ground_z_m.pop_back();
  auto bad_request = planet::TerrainRequest{}; bad_request.pin_east_m = source.width_m;
  auto changed_error = mesh; changed_error.hierarchy[0].mask_error_m[0] = 999;
  auto changed_revision = mesh; changed_revision.revision_id = "fnv1a64-0000000000000000";
  auto changed_winding = mesh; std::swap(changed_winding.triangles[0][0], changed_winding.triangles[0][1]);
  std::vector<std::array<double,3>> points;
  const double z[] = {-1,0,0,-1,1,-1,0,-1,0};
  for (unsigned y=0;y<3;++y) for(unsigned x=0;x<3;++x) points.push_back({double(x),double(y),z[y*3+x]});
  std::vector<std::array<unsigned,3>> fine;
  for(unsigned y=0;y<2;++y) for(unsigned x=0;x<2;++x) {unsigned a=y*3+x;fine.push_back({a,a+1,a+4});fine.push_back({a,a+4,a+3});}
  const std::vector<std::array<unsigned,3>> fan{{4,0,2},{4,2,8},{4,8,6},{4,6,0}};
  auto hole=fan;hole.pop_back();
  auto duplicate=fan;duplicate.push_back(fan[0]);
  const auto overlay=planet::terrain_overlay_error(points,fan,fine);
  std::cout << "{\"source\":" << original_text.size() << ",\"overlay_error_m\":" << overlay << ",\"checks\":{";
  bool first=true;
  auto report=[&](const char* name,bool result){if(!first)std::cout<<',';first=false;std::cout<<'"'<<name<<"\":"<<(result?"true":"false");};
  report("history_unchanged_after_extract_build_query", planet::catchment_history_json(history)==original_history);
  report("extracted_source_exact",source.region_recipe_id==history.recipe_id && source.snapshot_index==1 && source.time_years==history.snapshots[1].time_years && source.ground_z_m==history.snapshots[1].ground_z_m);
  report("source_unchanged_after_build_query",source==original_source && planet::terrain_source_text(source)==original_text);
  report("mesh_unchanged_after_query",mesh==original_mesh && planet::terrain_mesh_json(mesh)==before_queries);
  report("source_text_roundtrip",planet::parse_terrain_source(original_text)==source);
  report("invalid_source_count",rejects([&]{(void)planet::build_terrain(bad_source);}));
  report("invalid_source_serialization",rejects([&]{(void)planet::terrain_source_text(bad_source);}));
  report("invalid_parent_epoch",rejects([&]{(void)planet::extract_terrain_source(history,32);}));
  report("outside_pin",rejects([&]{(void)planet::build_terrain(source,bad_request);}));
  report("nonfinite_source_query",rejects([&]{(void)planet::query_terrain_source(source,nan,0);}));
  report("infinite_source_query",rejects([&]{(void)planet::query_terrain_source(source,0,inf);}));
  report("outside_source_query",rejects([&]{(void)planet::query_terrain_source(source,source.width_m,0);}));
  report("nonfinite_emitted_query",rejects([&]{(void)planet::query_terrain_surface(mesh,nan,0);}));
  report("outside_emitted_query",rejects([&]{(void)planet::query_terrain_surface(mesh,source.width_m,0);}));
  report("mutated_mesh_serialization",rejects([&]{(void)planet::terrain_mesh_json(bad_mesh);}));
  report("mutated_mesh_query",rejects([&]{(void)planet::query_terrain_surface(bad_mesh,0,0);}));
  report("mutated_error_serialization",rejects([&]{(void)planet::terrain_mesh_json(changed_error);}));
  report("mutated_revision_serialization",rejects([&]{(void)planet::terrain_mesh_json(changed_revision);}));
  report("mutated_winding_serialization",rejects([&]{(void)planet::terrain_mesh_json(changed_winding);}));
  report("overlay_hole_rejected",rejects([&]{(void)planet::terrain_overlay_error(points,hole,fine);}));
  report("overlay_duplicate_rejected",rejects([&]{(void)planet::terrain_overlay_error(points,duplicate,fine);}));
  std::cout << "}}\n";
}
int main(int argc,char** argv) {
  try {
    std::cout << std::setprecision(17);
    if(argc==2 && std::string(argv[1])=="invariants") {invariant_checks();return 0;}
    if(argc!=8)throw std::invalid_argument("source selection error pin-east pin-north pin-radius points-file required");
    const auto source=planet::parse_terrain_source(read(argv[1]));
    const auto source_before=source;
    planet::TerrainRequest request;
    request.selection=argv[2];request.max_error_m=std::stod(argv[3]);request.pin_east_m=std::stod(argv[4]);
    request.pin_north_m=std::stod(argv[5]);request.pin_radius_m=std::stod(argv[6]);
    const auto mesh=planet::build_terrain(source,request);
    std::cout << "{\"kind\":\"mesh\",\"data\":" << planet::terrain_mesh_json(mesh) << "}\n";
    std::ifstream stream(argv[7]);if(!stream)throw std::runtime_error("query points unavailable");
    double east,north;std::size_t count=0;
    while(stream>>east>>north) {
      std::cout << "{\"kind\":\"query\",\"east_m\":"<<east<<",\"north_m\":"<<north<<",\"source\":";
      query_json(planet::query_terrain_source(source,east,north));
      std::cout << ",\"emitted\":";query_json(planet::query_terrain_surface(mesh,east,north));std::cout<<"}\n";++count;
    }
    std::cout << "{\"kind\":\"summary\",\"count\":"<<count<<",\"source_unchanged\":"<<(source==source_before?"true":"false")<<"}\n";
    return 0;
  } catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 2;}
}
