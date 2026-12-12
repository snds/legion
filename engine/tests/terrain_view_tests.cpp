#include "planet/terrain_view.hpp"
#include <algorithm>
#include <cfenv>
#include <clocale>
#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>

namespace {
int failures=0,probes=0;
void check(bool ok,const char* why){if(!ok){++failures;std::cerr<<why<<'\n';}}
void near(double a,double b,double tolerance,const char* why){check(std::abs(a-b)<=tolerance,why);}
template<class F>void rejects(F f,const char*why){bool ok=false;try{f();}catch(const std::invalid_argument&){ok=true;}check(ok,why);}
planet::TerrainSource source(unsigned n=16){planet::TerrainSource s;s.region_recipe_id="fnv1a64-0123456789abcdef";s.resolution=n;s.ground_z_m.assign((n+1)*(n+1),0);return s;}
planet::TerrainRequest partition(std::vector<std::string> keys){planet::TerrainRequest r;r.selection="partition";r.max_error_m=0;r.leaf_keys=std::move(keys);return r;}
std::vector<std::string> keys(const planet::TerrainMesh&m){std::vector<std::string>k;for(const auto&t:m.leaves)k.push_back(t.key);return k;}
planet::TerrainViewRequest request(const planet::TerrainViewCatalog&c){planet::TerrainViewRequest r;r.source_id=c.source_id();return r;}
void partition_tests(){
  auto s=source();const auto legacy=planet::build_terrain(s,{"mixed",10,0,0,0});
  const auto p=planet::build_terrain(s,partition(keys(legacy)));
  check(p.vertices==legacy.vertices&&p.triangles==legacy.triangles&&p.leaves==legacy.leaves,"partition reproduces exact legacy geometry");
  check(p.revision_id!=legacy.revision_id,"partition identity is separately versioned");
  check(planet::terrain_mesh_json(legacy).find("leaf_keys")==std::string::npos,"old presets retain JSON shape");
  check(planet::terrain_mesh_json(p).find("\"leaf_keys\":[")!=std::string::npos,"partition discloses canonical keys");
  for(const auto&bad:std::vector<std::vector<std::string>>{{},{"L0-X0-Y0","L0-X0-Y0"},{"L1-X0-Y0"},{"L0-X0-Y0","L1-X0-Y0"},{"L00-X0-Y0"},{"L0-X1-Y0"},{"L9-X0-Y0"},{"L0-X0-Y0junk"},{std::string(100000,'x')}})
    rejects([&]{(void)planet::build_terrain(s,partition(bad));},"reject malformed or incomplete partition");
  auto unsorted=keys(legacy);std::reverse(unsorted.begin(),unsorted.end());rejects([&]{(void)planet::build_terrain(s,partition(unsorted));},"reject noncanonical partition order");
  auto r=partition({"L0-X0-Y0"});r.max_error_m=1;rejects([&]{(void)planet::build_terrain(s,r);},"partition rejects numeric policy");
  r=partition({"L0-X0-Y0"});r.pin_east_m=1;rejects([&]{(void)planet::build_terrain(s,r);},"partition rejects disabled pin coordinates");
  r=partition({"L0-X0-Y0"});r.selection="coarse";rejects([&]{(void)planet::build_terrain(s,r);},"legacy selection rejects keys");
  std::vector<std::string>unbalanced{"L1-X0-Y0","L1-X0-Y1","L1-X1-Y1"};
  for(unsigned y=0;y<4;++y)for(unsigned x=4;x<8;++x)unbalanced.push_back("L3-X"+std::to_string(x)+"-Y"+std::to_string(y));
  rejects([&]{(void)planet::build_terrain(source(32),partition(unbalanced));},"reject complete but unbalanced partition");
}
void catalog_and_identity_tests(){
  auto s=source();s.width_m=41943.0425;s.ground_z_m[18]=123.456789123;s.ground_z_m[19]=-123.456789123;
  const auto original=s;const auto c=planet::prepare_terrain_view_catalog(s);auto r=request(c);
  check(c.tiles().size()==21&&c.max_level()==2,"catalog covers full hierarchy");
  check(c.tiles()[0].source_max_m[2]==s.ground_z_m[18]&&c.tiles()[0].source_min_m[2]==s.ground_z_m[19],"catalog includes heights omitted by root's 25 nodes");
  check(c.tiles()[0].upload_error_m[0]>0&&c.tiles()[0].upload_error_m[1]>0&&c.tiles()[0].upload_error_m[2]>0,"catalog includes X Y and Z upload error");
  for(const auto&t:c.tiles())for(unsigned j=0;j<3;++j){check(t.quantization_pad_m[j]>0&&t.upload_bound_m[j]>t.upload_error_m[j],"all axes have strictly outward positive quantization bounds");check(t.expanded_min_m[j]<t.source_min_m[j]&&t.expanded_max_m[j]>t.source_max_m[j],"source boxes expand strictly outward");}
  const auto cold=planet::select_terrain_view(c,r);r.view.position_m[0]+=.0001;
  const auto changed=planet::select_terrain_view(c,r);
  check(cold.selection.leaf_keys==changed.selection.leaf_keys&&cold.geometry_revision_id==changed.geometry_revision_id&&cold.plan_id!=changed.plan_id,"small camera motion changes plan but preserves geometry identity");
  r.policy.previous_source_id=c.source_id();r.policy.previous_leaf_keys=cold.selection.leaf_keys;
  const auto history=planet::select_terrain_view(c,r);check(history.plan_id!=changed.plan_id,"history participates in plan identity");
  check(planet::parse_terrain_view_request(c,planet::terrain_view_request_text(c,r))==r,"view transfer roundtrip is exact");
  check(planet::select_terrain_view(c,r)==history,"selection replays deterministically");
  s.ground_z_m[0]=999;check(c.source()==original,"catalog owns an immutable source snapshot");
  auto copied=c;auto moved=std::move(copied);check(moved.source()==original,"catalog move retains immutable allocation");
  rejects([&]{(void)copied.source();},"moved-from getter rejects");rejects([&]{(void)planet::select_terrain_view(copied,r);},"moved-from selection rejects");
  auto z=request(c),positive=z;z.view.position_m[0]=-0.;check(planet::terrain_view_request_text(c,z)==planet::terrain_view_request_text(c,positive),"request hash encoding normalizes negative zero");
  const auto different=planet::prepare_terrain_view_catalog(s);auto different_request=request(different);
  check(planet::select_terrain_view(different,different_request).geometry_revision_id!=cold.geometry_revision_id,"changed immutable source changes geometry identity");
}
void near_quantization_and_pin_tests(){
  auto s=source();s.width_m=41943.0425;const auto c=planet::prepare_terrain_view_catalog(s);auto r=request(c);
  const auto ordinary=planet::evaluate_terrain_view(c,r,{"L0-X0-Y0"});check(ordinary.within_budget&&ordinary.bound_px&&*ordinary.bound_px>0,"zero vertical error retains positive upload floor");
  r.view.position_m[2]=r.view.near_m;
  auto coarse=planet::evaluate_terrain_view(c,r,{"L0-X0-Y0"});check(!coarse.bound_px&&!coarse.within_budget&&!coarse.resolution_limited,"coarse near intersection is unmet without claiming a finest limit");
  const auto near_plan=planet::select_terrain_view(c,r);check(near_plan.selection.leaf_keys.size()==16&&!near_plan.selection.within_budget&&near_plan.selection.resolution_limited,"near equality refines to finest and remains unresolved");
  check(near_plan.selection.worst_leaf==near_plan.selection.leaf_keys.front(),"unbounded worst leaf tie is canonical");
  r.view.position_m[2]=-1;
  const auto behind=planet::select_terrain_view(c,r);check(behind.selection.leaf_keys.size()==1&&behind.selection.bound_px==0&&behind.selection.within_budget&&behind.selection.leaves[0].reason=="behind_near","behind-near geometry stays complete coarse with visible bound zero");
  r.view.position_m[2]=1;r.view.focal_x_px=1e7;r.view.focal_y_px=1e7;r.policy.target_error_px=.01;
  const auto floor=planet::select_terrain_view(c,r);check(floor.selection.leaf_keys.size()==16&&floor.selection.bound_px&&*floor.selection.bound_px>.01&&!floor.selection.within_budget&&floor.selection.resolution_limited,"finest float XY floor cannot silently certify target");
  r=request(c);r.policy.pin_radius_m=1;
  const auto pinned=planet::select_terrain_view(c,r);check(pinned.selection.pin_satisfied&&pinned.selection.leaf_keys.size()>1,"camera-centered closed pin causes refinement");
  coarse=planet::evaluate_terrain_view(c,r,{"L0-X0-Y0"});check(coarse.within_budget&&!coarse.pin_satisfied,"committed error and pin compliance remain separate");
  r.view.position_m[0]=1e7;const auto outside=planet::select_terrain_view(c,r);check(outside.selection.leaf_keys.size()==1&&outside.selection.pin_satisfied,"outside pin is not clamped onto the region");
  r.view.position_m[0]=s.width_m/2+1;r.view.position_m[1]=s.width_m/2;
  const auto touching=planet::select_terrain_view(c,r);check(touching.selection.leaf_keys.size()>1&&touching.selection.pin_satisfied,"closed disk touching exterior corner refines");
}
void hysteresis_and_masks_tests(){
  auto s=source();s.ground_z_m[7*17+7]=100;const auto c=planet::prepare_terrain_view_catalog(s);auto r=request(c);
  const auto root=planet::evaluate_terrain_view(c,r,{"L0-X0-Y0"});const double b=*root.bound_px;
  check(b>.01&&b<10,"hysteresis fixture lies within policy range");
  // Root actual mask can differ from all-mask selection. Use a spike absent from
  // every coarse topology so the root's largest mask gives the threshold.
  r.policy.target_error_px=2*b;const auto cold=planet::select_terrain_view(c,r);
  check(cold.selection.leaf_keys.size()==1,"cold view can accept root");
  r.policy.previous_source_id=c.source_id();r.policy.previous_leaf_keys=keys(planet::build_terrain(s,{"finest",10,0,0,0}));r.policy.merge_ratio=.49;
  const auto retained=planet::select_terrain_view(c,r);check(retained.selection.leaf_keys.size()>1,"previous descendants retained above lower merge threshold");
  r.policy.merge_ratio=.51;const auto merged=planet::select_terrain_view(c,r);check(merged.selection.leaf_keys.size()==1,"history merges below lower threshold");
  r.policy.merge_ratio=.5;check(planet::select_terrain_view(c,r).selection.leaf_keys.size()==1,"exact equality at merge threshold permits coarsening");
  // All-mask errors drive planning, but committed neighbors drive evaluation.
  auto mask_source=source();for(unsigned y=0;y<=16;++y)for(unsigned x=0;x<=16;++x)mask_source.ground_z_m[y*17+x]=((x+y)%2?31.0:-17.0)+((x*7+y*13)%11);
  const auto mask_catalog=planet::prepare_terrain_view_catalog(mask_source);auto mr=request(mask_catalog);const auto mixed=planet::build_terrain(mask_source,{"mixed",10,0,0,0});
  const auto actual=planet::evaluate_terrain_view(mask_catalog,mr,keys(mixed));
  for(unsigned i=0;i<mixed.leaves.size();++i)near(actual.leaves[i].approximation_error_m,mixed.leaves[i].error_m,0,"evaluation uses actual committed edge masks");
  mr.policy.target_error_px=.01;const auto desired=planet::select_terrain_view(mask_catalog,mr);(void)desired;
  const auto still=planet::evaluate_terrain_view(mask_catalog,mr,keys(mixed));for(unsigned i=0;i<mixed.leaves.size();++i)near(still.leaves[i].approximation_error_m,mixed.leaves[i].error_m,0,"desired selection cannot replace committed mask diagnostics");
  // The camera pin exposes a balancing child with 1.5 m error below an accepted
  // parent with 1 m error. Inserting balance children without rerunning selection
  // yields L2-X0-Y0 at 2.8188079202 px under this 2.6 px request.
  auto nonmonotone=source(32);nonmonotone.ground_z_m[6*33+6]=1;nonmonotone.ground_z_m[6*33+5]=-1;
  const auto nc=planet::prepare_terrain_view_catalog(nonmonotone);auto nr=request(nc);
  nr.view.position_m={1000,-16000,10000};nr.view.focal_x_px=10000;nr.view.focal_y_px=10000;nr.policy.target_error_px=2.6;nr.policy.pin_radius_m=1;
  const auto balanced=planet::select_terrain_view(nc,nr);
  check(nc.hierarchy()[5].max_error_m>nc.hierarchy()[1].max_error_m,"balance fixture really has a larger child error");
  check(balanced.selection.within_budget&&balanced.selection.pin_satisfied,"balance children rerun the pixel and pin predicates");
  check(std::find(balanced.selection.leaf_keys.begin(),balanced.selection.leaf_keys.end(),"L2-X0-Y0")==balanced.selection.leaf_keys.end(),"balancing cannot retain the exposed over-budget child");
}
void validation_tests(){
  const auto c=planet::prepare_terrain_view_catalog(source());const auto good=request(c);auto invalid=good;
  auto reject_request=[&](const char*why){rejects([&]{(void)planet::select_terrain_view(c,invalid);},why);invalid=good;};
  invalid.source_id="fnv1a64-0000000000000000";reject_request("wrong source rejected");
  invalid.view.position_m[0]=1e8+1;reject_request("out of range position rejected");
  invalid.view.right={0,0,0};reject_request("degenerate basis rejected");
  invalid.view.forward={0,0,1};reject_request("wrong handed basis rejected");
  invalid.view.up={1,0,0};reject_request("nonorthogonal basis rejected");
  invalid.view.focal_x_px=std::numeric_limits<double>::infinity();reject_request("infinite focal rejected");
  invalid.view.viewport_width=63;reject_request("small output rectangle rejected");
  invalid.view.principal_y_px=16385;reject_request("invalid principal point rejected");
  invalid.view.near_m=0;reject_request("invalid near plane rejected");
  invalid.policy.target_error_px=0;reject_request("invalid target rejected");
  invalid.policy.merge_ratio=1;reject_request("invalid merge ratio rejected");
  invalid.policy.pin_radius_m=32001;reject_request("invalid pin rejected");
  invalid.policy.previous_source_id=c.source_id();reject_request("empty history with source rejected");
  invalid.policy.previous_leaf_keys={"L0-X0-Y0"};reject_request("history without source rejected");
  invalid.policy.previous_source_id="fnv1a64-0000000000000000";invalid.policy.previous_leaf_keys={"L0-X0-Y0"};reject_request("stale history source rejected");
  invalid.policy.previous_source_id=c.source_id();invalid.policy.previous_leaf_keys={"L1-X0-Y0"};reject_request("history hole rejected");
  invalid.policy.previous_source_id=c.source_id();invalid.policy.previous_leaf_keys.assign(257,"L0-X0-Y0");reject_request("unbounded history rejected");
  const auto text=planet::terrain_view_request_text(c,good);
  for(const auto&bad:std::vector<std::string>{"",text+"junk",text.substr(0,text.size()-3),std::string(65537,' '),"planet-terrain-view-v1\n"})rejects([&]{(void)planet::parse_terrain_view_request(c,bad);},"invalid or oversized view transfer rejected");
  const int old=std::fegetround();std::fesetround(FE_UPWARD);rejects([&]{(void)planet::select_terrain_view(c,good);},"changed rounding mode rejected");std::fesetround(old);
  auto plan=planet::build_terrain_view(c,good);const auto encoded=planet::terrain_view_plan_json(plan);
  check(encoded.find("\"schema_version\":\"planet-terrain-view-v1\"")!=std::string::npos,"view JSON uses fixed envelope");check(encoded==planet::terrain_view_plan_json(plan),"plan JSON byte replay");
  auto bad=plan;bad.catalog[0].upload_bound_m[0]=0;rejects([&]{(void)planet::terrain_view_plan_json(bad);},"mutated public catalog rejected");
  bad=plan;bad.selection.leaves[0].bound_px=0;rejects([&]{(void)planet::terrain_view_plan_json(bad);},"mutated public bound rejected");
  bad=plan;bad.plan_id="fnv1a64-0000000000000000";rejects([&]{(void)planet::terrain_view_plan_json(bad);},"mutated plan identity rejected");
  bad=plan;bad.terrain.triangles[0][0]=999999;rejects([&]{(void)planet::terrain_view_plan_json(bad);},"mutated nested triangle rejected");
  bad=plan;bad.request.view.focal_y_px+=1;rejects([&]{(void)planet::terrain_view_plan_json(bad);},"mutated view metadata rejected");
  bad=plan;bad.terrain.source.ground_z_m[0]=1;rejects([&]{(void)planet::terrain_view_plan_json(bad);},"mutated nested source rejected");
  auto evaluation=planet::evaluate_terrain_view(c,good,{"L0-X0-Y0"});check(!planet::terrain_view_evaluation_json(c,good,evaluation).empty(),"evaluation serializes independently");
  evaluation.pin_satisfied=false;rejects([&]{(void)planet::terrain_view_evaluation_json(c,good,evaluation);},"mutated evaluation rejected");
}
void decimal_compatibility_tests(){
  auto s=source();
  const std::array<double,8> traps{1.0000000000000002,-1.0000000000000002,123.45678912345678,-123.45678912345678,std::numeric_limits<double>::min(),-std::numeric_limits<double>::min(),std::numeric_limits<double>::denorm_min(),-std::numeric_limits<double>::denorm_min()};
  std::copy(traps.begin(),traps.end(),s.ground_z_m.begin());
  check(planet::parse_terrain_source(planet::terrain_source_text(s))==s,"17-digit normal and subnormal source values roundtrip exactly");
  const auto flat=planet::terrain_source_text(source());const auto prefix=flat.substr(0,flat.size()-2);
  for(const char*token:{"+1","0x1p0","1,5","1junk","1e9999","1e-9999"})rejects([&]{(void)planet::parse_terrain_source(prefix+token+'\n');},"decimal grammar and range errors match original source parser");
  const std::string previous_locale=std::setlocale(LC_NUMERIC,nullptr);
  if(std::setlocale(LC_NUMERIC,"fr_FR.UTF-8")){
    check(planet::parse_terrain_source(planet::terrain_source_text(s))==s,"source parser and serializer remain independent of decimal-comma locale");
    std::setlocale(LC_NUMERIC,previous_locale.c_str());
  }
}
// Interpolate the fixed finest SW-NE source face directly, independently of the
// production query and bound code. Uploaded approximation uses barycentrics in
// the actual emitted triangle, including X/Y float-coordinate displacements.
double source_height(const planet::TerrainSource&s,double x,double y){
  double gx=(x/s.width_m+.5)*s.resolution,gy=(y/s.width_m+.5)*s.resolution;
  gx=std::clamp(gx,0.,double(s.resolution));gy=std::clamp(gy,0.,double(s.resolution));
  unsigned i=std::min(unsigned(gx),s.resolution-1),j=std::min(unsigned(gy),s.resolution-1);double u=gx-i,v=gy-j;
  double a=s.ground_z_m[j*(s.resolution+1)+i],b=s.ground_z_m[j*(s.resolution+1)+i+1],cc=s.ground_z_m[(j+1)*(s.resolution+1)+i],d=s.ground_z_m[(j+1)*(s.resolution+1)+i+1];
  return u>=v ? (1-u)*a+(u-v)*b+v*d : (1-v)*a+u*d+(v-u)*cc;
}
std::array<double,2> independent_project(const planet::TerrainView&v,const std::array<double,3>&p){
  double x=0,y=0,z=0;for(unsigned j=0;j<3;++j){x+=v.right[j]*(p[j]-v.position_m[j]);y+=v.up[j]*(p[j]-v.position_m[j]);z+=v.forward[j]*(p[j]-v.position_m[j]);}return {v.principal_x_px+v.focal_x_px*x/z,v.principal_y_px-v.focal_y_px*y/z};
}
void projection_tests(){
  planet::TerrainView v;v.position_m={0,0,1000};v.principal_x_px=0;v.principal_y_px=0;
  const auto p0=planet::project_terrain_point(v,{1000,0,0}),p1=planet::project_terrain_point(v,{1000,0,1});
  near((*p1)[0]-(*p0)[0],1000./999,1e-12,"off-axis perspective trap exceeds naive focal-error/depth");
  check((*p1)[0]-(*p0)[0]>1,"off-axis trap detects underestimated naive formula");
  v.near_m=1;check(!planet::project_terrain_point(v,{0,0,999}),"at-near point has no visible projection");
  rejects([&]{(void)planet::project_terrain_point(v,{0,0,std::numeric_limits<double>::infinity()});},"nonfinite point rejected");
  for(unsigned shape=0;shape<3;++shape){auto s=source();s.width_m=41943.0425;
    for(unsigned y=0;y<=16;++y)for(unsigned x=0;x<=16;++x)s.ground_z_m[y*17+x]=shape==0 ? 2*x-3.*y+100 : shape==1 ? double(int((x*17+y*31+x*y*7)%101)-50) : ((x+y)%2?123.456789123:-123.456789123);
    const auto c=planet::prepare_terrain_view_catalog(s);
    for(unsigned pose=0;pose<3;++pose){auto r=request(c);r.policy.target_error_px=64;r.view.position_m={15000+double(pose)*3000,-7000,40000};r.view.focal_x_px=1000+pose*437;r.view.focal_y_px=700+pose*89;r.view.principal_x_px=-200+int(pose)*123;r.view.principal_y_px=700;
      if(pose==1){const double q=std::sqrt(.5);r.view.up={0,q,q};r.view.forward={0,q,-q};}
      if(pose==2){const double q=std::sqrt(.5);r.view.right={q,q,0};r.view.up={-q,q,0};}
      const auto mesh=planet::build_terrain(s,{"mixed",10,0,0,0});const auto evaluation=planet::evaluate_terrain_view(c,r,keys(mesh));
      for(unsigned ti=0;ti<mesh.triangles.size();++ti){const auto&t=mesh.triangles[ti];const auto&b=evaluation.leaves[mesh.triangle_tiles[ti]];if(!b.bound_px||b.reason=="behind_near")continue;
        for(const auto&w:std::array<std::array<double,3>,4>{{{.2,.3,.5},{.6,.1,.3},{.01,.98,.01},{1./3,1./3,1./3}}}){
          std::array<double,3> original{},uploaded{};
          for(unsigned k=0;k<3;++k)for(unsigned j=0;j<3;++j){double coord=mesh.vertices[t[k]].position_m[j];original[j]+=w[k]*coord;uploaded[j]+=w[k]*(double(float(100*coord))/100);}
          original[2]=source_height(s,original[0],original[1]);const auto a=independent_project(r.view,original),p=independent_project(r.view,uploaded);
          const double displacement=std::hypot(a[0]-p[0],a[1]-p[1]);check(displacement<=*b.bound_px+1e-8,"independently projected source/uploaded correspondence stays bounded");++probes;
        }
      }
    }
  }
  check(probes>1000,"projection fixtures actually exercise over 1000 correspondences");
}
}
int main(){try{partition_tests();catalog_and_identity_tests();near_quantization_and_pin_tests();hysteresis_and_masks_tests();validation_tests();decimal_compatibility_tests();projection_tests();}catch(const std::exception&e){std::cerr<<"unexpected: "<<e.what()<<'\n';return 2;}std::cout<<"projection probes="<<probes<<", failures="<<failures<<'\n';return failures?1:0;}
