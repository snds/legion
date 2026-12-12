#include "planet/terrain.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
int failures=0;
void check(bool condition,const char* why) {if(!condition){++failures;std::cerr<<why<<'\n';}}
void near(double a,double b,double tolerance,const char* why) {check(std::abs(a-b)<=tolerance,why);}
template<class F>void rejects(F f,const char* why){bool rejected=false;try{f();}catch(const std::invalid_argument&){rejected=true;}check(rejected,why);}
using Tri=std::array<unsigned,3>;
planet::TerrainSource source(unsigned n=16) {
  planet::TerrainSource s;s.region_recipe_id="fnv1a64-0123456789abcdef";s.resolution=n;
  for(unsigned j=0;j<=n;++j)for(unsigned i=0;i<=n;++i)s.ground_z_m.push_back(2.0*i-3.0*j-5);
  return s;
}
std::vector<Tri> original(unsigned n) {
  std::vector<Tri> tris;
  for(unsigned j=0;j<n;++j)for(unsigned i=0;i<n;++i){unsigned a=j*(n+1)+i,b=a+1,c=a+n+1,d=c+1;tris.push_back({a,b,d});tris.push_back({a,d,c});}
  return tris;
}
std::vector<Tri> root_mask(unsigned n,unsigned mask) {
  const unsigned step=n/4;
  auto id=[&](unsigned i,unsigned j){return j*(n+1)+i;};
  std::vector<Tri> result;
  for(unsigned j=0;j<4;++j)for(unsigned i=0;i<4;++i) {
    const unsigned x=i*step,y=j*step,a=id(x,y),b=id(x+step,y),c=id(x,y+step),d=id(x+step,y+step);
    unsigned m=mask&((j==0?1U:0U)|(i==3?2U:0U)|(j==3?4U:0U)|(i==0?8U:0U));
    if(!m){result.push_back({a,b,d});result.push_back({a,d,c});continue;}
    std::vector<unsigned> boundary{a};
    if(m&1)boundary.push_back(id(x+step/2,y));boundary.push_back(b);
    if(m&2)boundary.push_back(id(x+step,y+step/2));boundary.push_back(d);
    if(m&4)boundary.push_back(id(x+step/2,y+step));boundary.push_back(c);
    if(m&8)boundary.push_back(id(x,y+step/2));
    for(unsigned k=0;k<boundary.size();++k)result.push_back({id(x+step/2,y+step/2),boundary[k],boundary[(k+1)%boundary.size()]});
  }
  return result;
}
void topology(const planet::TerrainMesh& mesh) {
  std::map<std::pair<unsigned,unsigned>,std::pair<unsigned,int>> edges;
  double area=0;
  unsigned last=0;bool first=true;
  for(const auto& v:mesh.vertices){check(first||last<v.node_id,"vertices sorted and globally unique");last=v.node_id;first=false;check(v.position_m[2]==mesh.source.ground_z_m[v.node_id],"every emitted height is exact source sample");}
  for(const auto& t:mesh.triangles) {
    const auto&a=mesh.vertices[t[0]].grid;const auto&b=mesh.vertices[t[1]].grid;const auto&c=mesh.vertices[t[2]].grid;
    double triangle_area=((double(b[0])-a[0])*(double(c[1])-a[1])-(double(b[1])-a[1])*(double(c[0])-a[0]))/2;
    check(triangle_area>0,"all faces have positive winding");area+=triangle_area;
    for(unsigned k=0;k<3;++k){unsigned a=t[k],b=t[(k+1)%3];auto&e=edges[{std::min(a,b),std::max(a,b)}];++e.first;e.second+=a<b ? 1:-1;}
  }
  near(area,double(mesh.source.resolution)*mesh.source.resolution,0,"triangles cover complete source area");
  for(const auto&[ids,e]:edges){
    check(e.first==1||e.first==2,"at most two incident faces");
    if(e.first==2)check(e.second==0,"internal edges traverse in opposite directions");
    else {const auto&a=mesh.vertices[ids.first].grid;const auto&b=mesh.vertices[ids.second].grid;unsigned n=mesh.source.resolution;check((a[0]==b[0]&&(a[0]==0||a[0]==n))||(a[1]==b[1]&&(a[1]==0||a[1]==n)),"unpaired edge lies on exterior, no T-junction");}
  }
  std::size_t next=0;
  for(unsigned k=0;k<mesh.leaves.size();++k){const auto&l=mesh.leaves[k];check(l.first_triangle==next,"leaf triangle ranges contiguous");for(std::size_t j=next;j<next+l.triangle_count;++j)check(mesh.triangle_tiles[j]==k,"triangle leaf identity exact");next+=l.triangle_count;check(l.level<mesh.max_level||l.edge_mask==0,"finest tile mask is zero");}
  check(next==mesh.triangles.size(),"all triangles owned by a leaf");
  for(const auto&a:mesh.leaves)for(const auto&b:mesh.leaves){unsigned ax=a.x*a.span,ay=a.y*a.span,bx=b.x*b.span,by=b.y*b.span;
    bool edge=(((ax+a.span==bx)||(bx+b.span==ax))&&std::max(ay,by)<std::min(ay+a.span,by+b.span))||(((ay+a.span==by)||(by+b.span==ay))&&std::max(ax,bx)<std::min(ax+a.span,bx+b.span));
    if(edge)check(a.level<=b.level+1&&b.level<=a.level+1,"2:1 edge balance");
  }
}
void overlay_fixtures() {
  std::vector<std::array<double,3>> grid;
  std::array<double,9> z{-1,0,0,-1,1,-1,0,-1,0};
  for(unsigned j=0;j<3;++j)for(unsigned i=0;i<3;++i)grid.push_back({double(i),double(j),z[j*3+i]});
  const auto fine=original(2);const std::vector<Tri> fan{{4,0,2},{4,2,8},{4,8,6},{4,6,0}};
  near(planet::terrain_overlay_error(grid,fan,fine),1.5,1e-14,"crossing diagonal trap reaches 1.5, not source-node maximum 1");
  for(auto&p:grid)p[2]=2*p[0]-3*p[1]+7;
  near(planet::terrain_overlay_error(grid,fan,fine),0,0,"affine plane is geometrically exact");
  for(auto&p:grid)p[2]=0;grid[4][2]=17;
  const std::vector<Tri> coarse{{0,2,8},{0,8,6}};
  near(planet::terrain_overlay_error(grid,coarse,fine),17,0,"omitted center spike detected");
  auto broken=fan;broken.pop_back();rejects([&]{(void)planet::terrain_overlay_error(grid,broken,fine);},"overlay rejects hole");
  broken=fan;std::swap(broken[0][1],broken[0][2]);rejects([&]{(void)planet::terrain_overlay_error(grid,broken,fine);},"overlay rejects wrong winding");
  broken=fan;broken[0][0]=99;rejects([&]{(void)planet::terrain_overlay_error(grid,broken,fine);},"overlay rejects out of range triangle");
  broken=fan;broken.push_back(fan[0]);rejects([&]{(void)planet::terrain_overlay_error(grid,broken,fine);},"overlay rejects overlap");
  auto badpoints=grid;badpoints[0][0]=std::numeric_limits<double>::infinity();rejects([&]{(void)planet::terrain_overlay_error(badpoints,fan,fine);},"overlay rejects nonfinite vertex");
  std::vector<Tri> excessive(2100,fan[0]);rejects([&]{(void)planet::terrain_overlay_error(grid,excessive,excessive);},"overlay pair-work bounded before geometry scan");
}
void selection_fixtures() {
  auto s=source();const auto original_source=s;
  for(const char* selection:{"coarse","mixed","finest","error"}) {
    planet::TerrainRequest r;r.selection=selection;r.max_error_m=0;
    auto mesh=planet::build_terrain(s,r);topology(mesh);
    check(mesh.hierarchy.size()==21&&mesh.max_level==2,"N16 complete bounded hierarchy");
    for(const auto&t:mesh.hierarchy){for(double e:t.mask_error_m)near(e,0,0,"all sixteen masks preserve plane exactly");for(double d:t.parent_residual_m)near(d,0,0,"plane has zero parent residuals");}
    if(r.selection=="coarse"||r.selection=="error")check(mesh.leaves.size()==1,"plane root selection");
    if(r.selection=="mixed")check(mesh.leaves.size()==7,"deterministic southwest mixed path");
    if(r.selection=="finest") {
      check(mesh.triangles.size()==512&&mesh.vertices.size()==289,"finest topology is complete source");
      std::set<Tri> expected,actual;for(const auto&t:original(16))expected.insert(t);
      for(const auto&t:mesh.triangles)actual.insert({mesh.vertices[t[0]].node_id,mesh.vertices[t[1]].node_id,mesh.vertices[t[2]].node_id});
      check(actual==expected,"finest preserves exact source face topology");
    }
    const auto json=planet::terrain_mesh_json(mesh);check(json==planet::terrain_mesh_json(planet::build_terrain(s,r)),"byte deterministic replay");
    check(json.size()+1<=planet::max_terrain_json_bytes,"bounded JSON");
  }
  check(s==original_source,"build leaves source immutable");
  s.ground_z_m.assign(289,0);s.ground_z_m[8*17+8]=100;s.ground_z_m[7*17+9]=-30;
  planet::TerrainRequest r;r.selection="error";r.max_error_m=0;
  const auto zero=planet::build_terrain(s,r);topology(zero);near(zero.max_error_m,0,0,"zero budget removes all source discrepancy");
  r.max_error_m=5;const auto limited=planet::build_terrain(s,r);topology(limited);check(limited.max_error_m<=5+limited.error_margin_m,"error selection meets request");
  r.selection="coarse";r.pin_radius_m=500;r.pin_east_m=0;r.pin_north_m=0;
  const auto pin=planet::build_terrain(s,r);topology(pin);
  for(const auto&t:pin.leaves){const double lowx=(double(t.x*t.span)/16-0.5)*s.width_m,lowy=(double(t.y*t.span)/16-0.5)*s.width_m;const double highx=lowx+t.span*s.width_m/16,highy=lowy+t.span*s.width_m/16;double dx=std::max({lowx-r.pin_east_m,0.0,r.pin_east_m-highx}),dy=std::max({lowy-r.pin_north_m,0.0,r.pin_north_m-highy});if(dx*dx+dy*dy<=r.pin_radius_m*r.pin_radius_m)check(t.level==pin.max_level,"closed pin intersects only finest leaves");}
  r.pin_radius_m=s.width_m;const auto fullpin=planet::build_terrain(s,r);check(fullpin.leaves.size()==16,"maximum pin makes complete finest cut");
  r.pin_radius_m=0;const auto no_pin=planet::build_terrain(s,r);r.pin_east_m=1;const auto inert_pin=planet::build_terrain(s,r);
  check(no_pin.triangles==inert_pin.triangles&&no_pin.revision_id!=inert_pin.revision_id,"disabled pin request remains part of identity");
  auto altered=s;altered.snapshot_index=1;check(planet::build_terrain(altered,r).source_id!=no_pin.source_id,"snapshot identity affects source hash");
  altered=s;altered.ground_z_m[0]=1;check(planet::build_terrain(altered,r).source_id!=no_pin.source_id,"every source sample participates in hash");
  // Accepted parent error is not an upper bound for each child. A southwest
  // pin forces balancing through an accepted tile and exposes a 94 m child
  // under a 79 m request unless every newly introduced child is reconsidered.
  auto nonmonotone=source(32);
  for(unsigned j=0;j<=32;++j)for(unsigned i=0;i<=32;++i)
    nonmonotone.ground_z_m[j*33+i]=double((i*17+j*31+i*j*7)%101)-50;
  const auto balanced_error=planet::build_terrain(nonmonotone,{"error",79,-16000,-16000,1});
  topology(balanced_error);
  check(balanced_error.max_error_m<=79+balanced_error.error_margin_m,"balancing rechecks nonmonotone child error bounds");
  auto minimal=source(32);minimal.ground_z_m.assign(33*33,0);
  minimal.ground_z_m[6*33+6]=1;minimal.ground_z_m[6*33+5]=-1;
  const auto minimal_balance=planet::build_terrain(minimal,{"error",1.1,1000,-10000,1});
  topology(minimal_balance);
  check(minimal_balance.hierarchy[0].max_error_m<1.1,"minimal accepted parent stays below error request");
  check(minimal_balance.hierarchy[5].max_error_m>1.1,"minimal child violates monotonicity assumption");
  check(minimal_balance.max_error_m<=1.1+minimal_balance.error_margin_m,"minimal balance fixture refines exposed high-error child");
  for(unsigned n:{32U,64U}){auto big=source(n);planet::TerrainRequest mixed;const auto mesh=planet::build_terrain(big,mixed);topology(mesh);check(mesh.hierarchy.size()==(n==32?85:341),"full supported hierarchy size");}
}
void mask_fixtures() {
  auto s=source();
  for(unsigned j=0;j<=16;++j)for(unsigned i=0;i<=16;++i)s.ground_z_m[j*17+i]=((i+j)%2?31.0:-17.0)+double((i*7+j*13)%11);
  auto mesh=planet::build_terrain(s,{"coarse",10,0,0,0});
  std::vector<std::array<double,3>> vertices;
  for(unsigned j=0;j<=16;++j)for(unsigned i=0;i<=16;++i)vertices.push_back({double(i),double(j),s.ground_z_m[j*17+i]});
  const auto fine=original(16);
  for(unsigned mask=0;mask<16;++mask) {
    const auto triangles=root_mask(16,mask);
    const double raw=planet::terrain_overlay_error(vertices,triangles,fine);
    near(mesh.hierarchy[0].mask_error_m[mask],raw+mesh.error_margin_m,1e-11,"every stitch mask and corner fan matches full overlay");
    check(raw>0,"saddle fixture has nonzero error for every mask");
  }
  check(std::any_of(mesh.hierarchy[1].parent_residual_m.begin(),mesh.hierarchy[1].parent_residual_m.end(),[](double z){return z!=0;}),"saddle child residuals preserve source detail");
  auto second=planet::build_terrain(s,{"mixed",10,0,0,0});
  check(mesh.hierarchy==second.hierarchy,"residuals and error metadata are neighbor-selection independent");
}
void parser_and_invalid_fixtures() {
  const auto s=source();const auto text=planet::terrain_source_text(s);
  check(planet::parse_terrain_source(text)==s,"source transfer exact roundtrip");
  auto signed_zero=s;signed_zero.time_years=-0.0;signed_zero.ground_z_m[0]=-0.0;auto positive=signed_zero;positive.time_years=0;positive.ground_z_m[0]=0;
  check(planet::terrain_source_text(signed_zero)==planet::terrain_source_text(positive),"canonical source normalizes signed zero");
  rejects([&]{(void)planet::parse_terrain_source(text+"trailing");},"reject trailing source token");
  rejects([&]{(void)planet::parse_terrain_source(text.substr(0,text.size()-4));},"reject truncated source");
  rejects([&]{(void)planet::parse_terrain_source(std::string(planet::max_terrain_source_bytes+1,' '));},"reject oversized input");
  rejects([&]{(void)planet::parse_terrain_source("planet-terrain-source-v1\nfnv1a64-0123456789abcdef\n0 0 999999999 32000\n");},"reject huge source resolution before allocating");
  rejects([&]{(void)planet::parse_terrain_source("planet-terrain-source-v1\nfnv1a64-0123456789abcdef\n0 0 16x 32000\n");},"reject incomplete numeric source token");
  auto bad=s;bad.ground_z_m[0]=std::numeric_limits<double>::quiet_NaN();rejects([&]{(void)planet::build_terrain(bad);},"reject NaN source");
  bad=s;bad.region_recipe_id="fnv1a64-0123456789abcdeF";rejects([&]{(void)planet::terrain_source_text(bad);},"reject malformed source ID");
  bad=s;bad.resolution=0;rejects([&]{(void)planet::build_terrain(bad);},"reject invalid source resolution");
  bad=s;bad.ground_z_m.pop_back();rejects([&]{(void)planet::build_terrain(bad);},"reject missing source sample");
  bad=s;bad.time_years=8001;rejects([&]{(void)planet::build_terrain(bad);},"reject out of range source time");
  bad=s;bad.width_m=7999;rejects([&]{(void)planet::build_terrain(bad);},"reject out of range source width");
  bad=s;bad.snapshot_index=33;rejects([&]{(void)planet::build_terrain(bad);},"reject out of range snapshot");
  bad=s;bad.ground_z_m[0]=20001;rejects([&]{(void)planet::build_terrain(bad);},"reject out of range source height");
  planet::TerrainRequest r;r.selection="bogus";rejects([&]{(void)planet::build_terrain(s,r);},"reject unknown selection");
  r={};r.max_error_m=-1;rejects([&]{(void)planet::build_terrain(s,r);},"reject negative error budget");
  r={};r.max_error_m=std::numeric_limits<double>::infinity();rejects([&]{(void)planet::build_terrain(s,r);},"reject infinite error budget");
  r={};r.pin_east_m=16001;rejects([&]{(void)planet::build_terrain(s,r);},"reject outside disabled pin");
  r={};r.pin_radius_m=32001;rejects([&]{(void)planet::build_terrain(s,r);},"reject excessive pin radius");
  const auto mesh=planet::build_terrain(s);
  auto corrupt=mesh;corrupt.triangles[0][0]=999999;rejects([&]{(void)planet::terrain_mesh_json(corrupt);},"reject externally mutated triangle before serialization");
  corrupt=mesh;corrupt.source.ground_z_m[0]+=1;rejects([&]{(void)planet::terrain_mesh_json(corrupt);},"reject mutated source before serialization");
  corrupt=mesh;corrupt.hierarchy[0].mask_error_m[3]=-1;rejects([&]{(void)planet::terrain_mesh_json(corrupt);},"reject mutated hierarchy bound");
  corrupt=mesh;corrupt.triangle_tiles[0]=99;rejects([&]{(void)planet::terrain_mesh_json(corrupt);},"reject mutated triangle ownership");
  corrupt=mesh;corrupt.revision_id="broken";rejects([&]{(void)planet::terrain_mesh_json(corrupt);},"reject mutated revision identity");
  corrupt=mesh;corrupt.request.max_error_m=1;rejects([&]{(void)planet::terrain_mesh_json(corrupt);},"reject mutated request even when geometry unchanged");
  corrupt=mesh;std::swap(corrupt.triangles[0][1],corrupt.triangles[0][2]);rejects([&]{(void)planet::query_terrain_surface(corrupt,0,0);},"reject wrong winding in emitted query");
}
void query_and_extraction_fixtures() {
  auto s=source();s.ground_z_m[8*17+8]=51;
  const auto fine=planet::build_terrain(s,{"finest",0,0,0,0});
  const auto coarse=planet::build_terrain(s,{"coarse",40000,0,0,0});
  for(const auto& xy:std::vector<std::array<double,2>>{{0,0},{100,200},{-16000,-16000},{16000,16000},{-8000,0},{-0.00001,0.00002}}) {
    const auto q=planet::query_terrain_source(s,xy[0],xy[1]);const auto f=planet::query_terrain_surface(fine,xy[0],xy[1]);
    near(f.position_m[2],q.position_m[2],1e-11,"finest query equals source height");
    for(unsigned k=0;k<3;++k)near(f.normal_unit[k],q.normal_unit[k],1e-12,"finest query equals source face normal");
    near(f.barycentric[0]+f.barycentric[1]+f.barycentric[2],1,1e-14,"query barycentric partition");
    check(f.source_id==fine.source_id&&f.revision_id==fine.revision_id&&!f.leaf_key.empty(),"query discloses geometry identities");
    const auto c=planet::query_terrain_surface(coarse,xy[0],xy[1]);near(c.source_height_m,q.position_m[2],1e-12,"coarse query discloses source reference");check(c.source_error_m<=coarse.max_error_m+1e-8,"query error covered by selected bound");
  }
  const auto corner=planet::query_terrain_source(s,0,0);check(corner.triangle_id==2*(7*16+7),"source shared vertex ownership retains phase-three lowest triangle");
  rejects([&]{(void)planet::query_terrain_source(s,16000+1e-8,0);},"outside query rejected without clamping");
  rejects([&]{(void)planet::query_terrain_surface(fine,std::numeric_limits<double>::quiet_NaN(),0);},"NaN query rejected");
  auto recipe=planet::catchment_preset("plane");recipe.resolution=16;recipe.steps=1;
  const auto h=planet::compile_catchment(planet::compile_global({}),recipe);const auto before=planet::catchment_history_json(h);
  const auto extracted=planet::extract_terrain_source(h,1);check(extracted.ground_z_m==h.snapshots[1].ground_z_m&&extracted.region_recipe_id==h.recipe_id,"extract exact original snapshot");
  const auto q=planet::query_terrain_source(extracted,0,0);const auto old=planet::query_catchment_surface(h,1,0,0);
  check(q.triangle_id==old.triangle_id&&q.node_ids==old.node_ids,"extracted source query retains original face identity");for(unsigned i=0;i<3;++i)near(q.normal_unit[i],old.normal_local_unit[i],1e-12,"extracted source query retains original normal");
  check(before==planet::catchment_history_json(h),"extraction preserves complete history bytes");
  auto broken=h;broken.grid.triangles[0][0]=100000;rejects([&]{(void)planet::extract_terrain_source(broken,1);},"extract rejects corrupt history triangle");
  broken=h;broken.grid.positions_xy_m[0][0]+=1;rejects([&]{(void)planet::extract_terrain_source(broken,1);},"extract rejects changed grid position");
  broken=h;broken.snapshots[1].index=0;rejects([&]{(void)planet::extract_terrain_source(broken,1);},"extract rejects snapshot identity mismatch");
  rejects([&]{(void)planet::extract_terrain_source(h,2);},"extract rejects unavailable snapshot");
}
}
int main(){try{overlay_fixtures();selection_fixtures();mask_fixtures();parser_and_invalid_fixtures();query_and_extraction_fixtures();}catch(const std::exception&e){++failures;std::cerr<<"unexpected exception: "<<e.what()<<'\n';}std::cout<<"Terrain API failures: "<<failures<<'\n';return failures ? 1:0;}
