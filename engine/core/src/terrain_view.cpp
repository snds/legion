#include "planet/detail/number_parse.hpp"
#include "planet/terrain_view.hpp"
#include "planet/core.hpp"
#include "terrain_internal.hpp"

#include <algorithm>
#include <cfenv>
#include <charconv>
#include <cmath>
#include <functional>
#include <iomanip>
#include <limits>
#include <locale>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

#ifdef __FAST_MATH__
#error Terrain view bounds require ordinary IEEE arithmetic, not fast-math
#endif

namespace planet {
struct TerrainViewCatalog::Data {
  TerrainSource source;
  std::string source_id;
  unsigned max_level{};
  std::vector<TerrainHierarchyTile> hierarchy;
  std::vector<TerrainViewCatalogTile> tiles;
};
namespace {
using V3=std::array<double,3>;
constexpr double inf=std::numeric_limits<double>::infinity();
[[noreturn]] void bad(std::string_view why){throw std::invalid_argument(std::string(why));}
void require(bool value,std::string_view why){if(!value)bad(why);}
void numeric_profile(){
  static_assert(std::numeric_limits<float>::is_iec559 && sizeof(float)==4 && std::numeric_limits<float>::digits==24);
  static_assert(std::numeric_limits<double>::is_iec559 && sizeof(double)==8 && std::numeric_limits<double>::digits==53);
  require(std::fegetround()==FE_TONEAREST,"terrain view requires FE_TONEAREST");
}
bool finite_range(double x,double low,double high){return std::isfinite(x)&&x>=low&&x<=high;}
double dot(const V3& a,const V3& b){return (a[0]*b[0]+a[1]*b[1])+a[2]*b[2];}
V3 cross(const V3&a,const V3&b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
V3 camera_point(const TerrainView& v,const V3& p){V3 delta{p[0]-v.position_m[0],p[1]-v.position_m[1],p[2]-v.position_m[2]};return {dot(v.right,delta),dot(v.up,delta),dot(v.forward,delta)};}
void validate_view(const TerrainView& v){
  numeric_profile();
  for(double x:v.position_m)require(finite_range(x,-1e8,1e8),"view position outside finite bounds");
  for(const auto& a:{v.right,v.up,v.forward}){
    for(double x:a)require(std::isfinite(x),"nonfinite view basis");
    require(std::abs(std::sqrt(dot(a,a))-1)<=1e-6,"view basis is not unit length");
  }
  require(std::abs(dot(v.right,v.up))<=1e-6&&std::abs(dot(v.right,v.forward))<=1e-6&&std::abs(dot(v.up,v.forward))<=1e-6,"view basis is not orthogonal");
  const auto c=cross(v.right,v.up);for(unsigned j=0;j<3;++j)require(std::abs(c[j]+v.forward[j])<=1e-6,"view basis has wrong handedness");
  require(v.viewport_width>=64&&v.viewport_width<=8192&&v.viewport_height>=64&&v.viewport_height<=8192,"view dimensions outside bounds");
  require(finite_range(v.focal_x_px,1,1e7)&&finite_range(v.focal_y_px,1,1e7),"invalid view focal pixels");
  require(finite_range(v.principal_x_px,-16384,16384)&&finite_range(v.principal_y_px,-16384,16384),"invalid view principal point");
  require(finite_range(v.near_m,1e-4,1e4),"invalid view near plane");
}
std::vector<unsigned> validate_request(const TerrainViewCatalog& c,const TerrainViewRequest& r){
  validate_view(r.view);require(r.source_id==c.source_id(),"view source ID does not match immutable source");
  const auto& p=r.policy;
  require(finite_range(p.target_error_px,.01,64)&&finite_range(p.merge_ratio,.1,.95)&&finite_range(p.pin_radius_m,0,c.source().width_m),"invalid view selection policy");
  if(p.previous_leaf_keys.empty()){require(p.previous_source_id.empty(),"empty history requires empty previous source ID");return {};}
  require(p.previous_source_id==c.source_id(),"previous partition source does not match");
  return detail::terrain_partition_indices(c.source().resolution,p.previous_leaf_keys);
}
unsigned tile_index(unsigned l,unsigned x,unsigned y){unsigned base=0,count=1;for(unsigned i=0;i<l;++i){base+=count;count*=4;}return base+y*(1U<<l)+x;}
bool adjacent(const TerrainHierarchyTile&a,const TerrainHierarchyTile&b){
  const unsigned ax=a.x*a.span,ay=a.y*a.span,bx=b.x*b.span,by=b.y*b.span;
  return ((ax+a.span==bx||bx+b.span==ax)&&std::max(ay,by)<std::min(ay+a.span,by+b.span))||
         ((ay+a.span==by||by+b.span==ay)&&std::max(ax,bx)<std::min(ax+a.span,bx+b.span));
}
bool pinned(const TerrainViewRequest&r,const TerrainViewCatalogTile&t){
  if(r.policy.pin_radius_m==0)return false;
  const long double dx=std::max({static_cast<long double>(t.source_min_m[0])-r.view.position_m[0],0.0L,static_cast<long double>(r.view.position_m[0])-t.source_max_m[0]});
  const long double dy=std::max({static_cast<long double>(t.source_min_m[1])-r.view.position_m[1],0.0L,static_cast<long double>(r.view.position_m[1])-t.source_max_m[1]});
  return dx*dx+dy*dy<=static_cast<long double>(r.policy.pin_radius_m)*r.policy.pin_radius_m;
}
TerrainViewBound bound(const TerrainViewCatalog& c,const TerrainViewRequest&r,unsigned id,double error){
  const auto&t=c.tiles()[id];const auto&v=r.view;TerrainViewBound b;b.key=t.key;b.approximation_error_m=error;
  double scale=1,min_depth=inf,max_depth=-inf;std::array<V3,8> corners;
  for(double x:v.position_m)scale=std::max(scale,std::abs(x));
  for(unsigned j=0;j<3;++j){scale=std::max(scale,std::abs(t.expanded_min_m[j]));scale=std::max(scale,std::abs(t.expanded_max_m[j]));}
  for(unsigned k=0;k<8;++k){
    V3 p;for(unsigned j=0;j<3;++j)p[j]=(k&(1U<<j))?t.expanded_max_m[j]:t.expanded_min_m[j];
    corners[k]=camera_point(v,p);for(double x:corners[k])scale=std::max(scale,std::abs(x));
    min_depth=std::min(min_depth,corners[k][2]);max_depth=std::max(max_depth,corners[k][2]);
  }
  b.depth_pad_m=1e-8+1e-12*scale;b.depth_min_m=std::nextafter(min_depth-b.depth_pad_m,-inf);b.depth_max_m=std::nextafter(max_depth+b.depth_pad_m,inf);
  if(b.depth_max_m<v.near_m){b.bound_px=0;b.reason="behind_near";}
  else if(b.depth_min_m<=v.near_m){b.reason="near_intersection";}
  else {
    double max_slope=0;
    for(const auto&q:corners){
      const double sx=q[0]/q[2],sy=q[1]/q[2];max_slope=std::max({max_slope,std::abs(sx),std::abs(sy)});
      for(unsigned j=0;j<3;++j)b.projection_factors_px[j]=std::max(b.projection_factors_px[j],std::hypot(v.focal_x_px*(v.right[j]-v.forward[j]*sx),v.focal_y_px*(v.up[j]-v.forward[j]*sy)));
    }
    b.projection_pad_px=1e-10*(1+std::max(v.focal_x_px,v.focal_y_px))*(1+max_slope);
    for(auto&k:b.projection_factors_px)k=std::nextafter(k+b.projection_pad_px,inf);
    const auto&q=t.upload_bound_m;const auto&k=b.projection_factors_px;
    const double B=(q[0]*k[0]+q[1]*k[1]+(error+q[2])*k[2])/b.depth_min_m;
    b.bound_px=std::nextafter(B*(1+1e-12)+1e-9,inf);require(std::isfinite(*b.bound_px),"view bound overflow");b.reason="finite";
  }
  b.within_budget=b.bound_px&&*b.bound_px<=r.policy.target_error_px;
  b.resolution_limited=!b.within_budget&&c.hierarchy()[id].level==c.max_level();return b;
}
unsigned edge_mask(const std::vector<TerrainHierarchyTile>&h,unsigned id,const std::vector<unsigned>&ids){
  const auto&t=h[id];const unsigned x=t.x*t.span,y=t.y*t.span;unsigned mask=0;
  for(unsigned n:ids){const auto&o=h[n];if(o.level<=t.level||!adjacent(t,o))continue;
    require(o.level==t.level+1,"view partition is unbalanced");const unsigned ox=o.x*o.span,oy=o.y*o.span;
    if(oy+o.span==y)mask|=1;if(ox==x+t.span)mask|=2;if(oy==y+t.span)mask|=4;if(ox+o.span==x)mask|=8;
  }return mask;
}
TerrainViewEvaluation evaluate(const TerrainViewCatalog&c,const TerrainViewRequest&r,const std::vector<unsigned>&ids){
  TerrainViewEvaluation e;e.bound_px=0;e.within_budget=true;e.pin_satisfied=true;
  for(unsigned id:ids){
    const auto&t=c.hierarchy()[id];auto b=bound(c,r,id,t.mask_error_m[edge_mask(c.hierarchy(),id,ids)]);
    e.leaf_keys.push_back(t.key);
    if(!b.bound_px){if(e.bound_px){e.bound_px.reset();e.worst_leaf=t.key;}}
    else if(e.bound_px&&(e.worst_leaf.empty()||*b.bound_px>*e.bound_px)){e.bound_px=b.bound_px;e.worst_leaf=t.key;}
    e.within_budget=e.within_budget&&b.within_budget;e.resolution_limited=e.resolution_limited||b.resolution_limited;
    if(t.level<c.max_level()&&pinned(r,c.tiles()[id]))e.pin_satisfied=false;
    e.leaves.push_back(std::move(b));
  }return e;
}
std::ostringstream stream(){std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(17);return o;}
std::string hash(std::string_view s){auto o=stream();o<<"fnv1a64-"<<std::hex<<std::setw(16)<<std::setfill('0')<<seed_fingerprint(s);return o.str();}
double real(double x){return x==0?0:x;}
void text_vec(std::ostream&o,const V3&a){o<<real(a[0])<<' '<<real(a[1])<<' '<<real(a[2])<<'\n';}
std::string request_body(const TerrainViewRequest&r){
  auto o=stream();const auto&v=r.view;const auto&p=r.policy;text_vec(o,v.position_m);text_vec(o,v.right);text_vec(o,v.up);text_vec(o,v.forward);
  o<<v.viewport_width<<' '<<v.viewport_height<<' '<<real(v.focal_x_px)<<' '<<real(v.focal_y_px)<<' '<<real(v.principal_x_px)<<' '<<real(v.principal_y_px)<<' '<<real(v.near_m)<<'\n';
  o<<real(p.target_error_px)<<' '<<real(p.merge_ratio)<<' '<<real(p.pin_radius_m)<<'\n'<<(p.previous_source_id.empty()?"none":p.previous_source_id)<<'\n'<<p.previous_leaf_keys.size()<<'\n';for(const auto&k:p.previous_leaf_keys)o<<k<<'\n';return o.str();
}
std::string plan_id(const TerrainViewRequest&r){return hash(r.source_id+"\nregional-view-v1\n"+request_body(r));}
std::string geometry_id(const TerrainViewCatalog&c,const std::vector<std::string>&keys){std::string s=c.source_id()+"\n"+std::string(terrain_topology_version)+"\nregional-partition-v1\n";for(const auto&k:keys)s+=k+'\n';return hash(s);}
void vec_json(std::ostream&o,const V3&a){o<<'['<<real(a[0])<<','<<real(a[1])<<','<<real(a[2])<<']';}
void keys_json(std::ostream&o,const std::vector<std::string>&keys){o<<'[';bool first=true;for(const auto&k:keys){if(!first)o<<',';first=false;o<<'"'<<k<<'"';}o<<']';}
void optional_json(std::ostream&o,const std::optional<double>&x){if(x)o<<real(*x);else o<<"null";}
void bool_json(std::ostream&o,bool x){o<<(x?"true":"false");}
void evaluation_json(std::ostream&o,const TerrainViewEvaluation&e){
  o<<"{\"leaf_keys\":";keys_json(o,e.leaf_keys);o<<",\"leaves\":[";bool first=true;
  for(const auto&b:e.leaves){if(!first)o<<',';first=false;
    o<<"{\"key\":\""<<b.key<<"\",\"approximation_error_m\":"<<real(b.approximation_error_m)<<",\"depth_pad_m\":"<<b.depth_pad_m<<",\"depth_min_m\":"<<real(b.depth_min_m)<<",\"depth_max_m\":"<<real(b.depth_max_m)<<",\"projection_factors_px\":";vec_json(o,b.projection_factors_px);
    o<<",\"projection_pad_px\":"<<b.projection_pad_px<<",\"bound_px\":";optional_json(o,b.bound_px);o<<",\"reason\":\""<<b.reason<<"\",\"within_budget\":";bool_json(o,b.within_budget);o<<",\"resolution_limited\":";bool_json(o,b.resolution_limited);o<<'}';
  }
  o<<"],\"bound_px\":";optional_json(o,e.bound_px);o<<",\"worst_leaf\":\""<<e.worst_leaf<<"\",\"within_budget\":";bool_json(o,e.within_budget);o<<",\"resolution_limited\":";bool_json(o,e.resolution_limited);o<<",\"pin_satisfied\":";bool_json(o,e.pin_satisfied);o<<'}';
}
class Tokens {
  std::string_view s;std::size_t at{};
  static bool white(char c){return c==' '||c=='\n'||c=='\r'||c=='\t'||c=='\v'||c=='\f';}
public:
  explicit Tokens(std::string_view in):s(in){}
  std::string_view next(){while(at<s.size()&&white(s[at]))++at;auto begin=at;while(at<s.size()&&!white(s[at]))++at;return s.substr(begin,at-begin);}
  template<class T>T number(){auto token=next();require(!token.empty(),"view transfer is truncated");T x{};auto p=planet::detail::parse_number(token.data(),token.data()+token.size(),x);require(p.ec==std::errc{}&&p.ptr==token.data()+token.size(),"view transfer requires a complete number");return x;}
  V3 vector(){return {number<double>(),number<double>(),number<double>()};}
};
} // namespace

const TerrainSource& TerrainViewCatalog::source()const{require(bool(data_),"moved-from catalog");return data_->source;}
const std::string& TerrainViewCatalog::source_id()const{require(bool(data_),"moved-from catalog");return data_->source_id;}
const std::vector<TerrainViewCatalogTile>& TerrainViewCatalog::tiles()const{require(bool(data_),"moved-from catalog");return data_->tiles;}
const std::vector<TerrainHierarchyTile>& TerrainViewCatalog::hierarchy()const{require(bool(data_),"moved-from catalog");return data_->hierarchy;}
unsigned TerrainViewCatalog::max_level()const{require(bool(data_),"moved-from catalog");return data_->max_level;}

TerrainViewCatalog prepare_terrain_view_catalog(const TerrainSource&s){
  numeric_profile();TerrainRequest r;r.selection="coarse";auto mesh=build_terrain(s,r);
  TerrainViewCatalog::Data data;data.source=s;data.source_id=mesh.source_id;data.max_level=mesh.max_level;data.hierarchy=std::move(mesh.hierarchy);
  for(const auto&t:data.hierarchy){
    TerrainViewCatalogTile item;item.key=t.key;item.source_min_m.fill(inf);item.source_max_m.fill(-inf);V3 max_abs{};
    for(unsigned y=t.y*t.span;y<=(t.y+1)*t.span;++y)for(unsigned x=t.x*t.span;x<=(t.x+1)*t.span;++x){
      const V3 p{(static_cast<double>(x)/s.resolution-.5)*s.width_m,(static_cast<double>(y)/s.resolution-.5)*s.width_m,s.ground_z_m[y*(s.resolution+1)+x]};
      for(unsigned j=0;j<3;++j){item.source_min_m[j]=std::min(item.source_min_m[j],p[j]);item.source_max_m[j]=std::max(item.source_max_m[j],p[j]);max_abs[j]=std::max(max_abs[j],std::abs(p[j]));
        const double uploaded=static_cast<double>(static_cast<float>(100*p[j]))/100;item.upload_error_m[j]=std::max(item.upload_error_m[j],std::abs(uploaded-p[j]));}
    }
    for(unsigned j=0;j<3;++j){item.quantization_pad_m[j]=1e-10+1e-12*std::max(1.0,max_abs[j]);item.upload_bound_m[j]=std::nextafter(item.upload_error_m[j]+item.quantization_pad_m[j],inf);item.expanded_min_m[j]=std::nextafter(item.source_min_m[j]-item.upload_bound_m[j],-inf);item.expanded_max_m[j]=std::nextafter(item.source_max_m[j]+item.upload_bound_m[j],inf);}
    data.tiles.push_back(std::move(item));
  }
  return TerrainViewCatalog(std::make_shared<const TerrainViewCatalog::Data>(std::move(data)));
}
TerrainViewDecision select_terrain_view(const TerrainViewCatalog&c,const TerrainViewRequest&r){
  const auto previous=validate_request(c,r);const auto&h=c.hierarchy();std::vector<bool> was_split(h.size(),false);
  for(unsigned id:previous){auto t=h[id];while(t.level){--t.level;t.x/=2;t.y/=2;was_split[tile_index(t.level,t.x,t.y)]=true;}}
  std::vector<std::optional<TerrainViewBound>> bounds(h.size());std::set<unsigned> chosen;
  std::function<void(unsigned)> choose=[&](unsigned id){const auto&t=h[id];
    if(!bounds[id])bounds[id]=bound(c,r,id,t.max_error_m);const auto&b=*bounds[id];
    const bool split=t.level<c.max_level()&&(pinned(r,c.tiles()[id])||!b.bound_px||*b.bound_px>r.policy.target_error_px||(was_split[id]&&*b.bound_px>r.policy.merge_ratio*r.policy.target_error_px));
    if(!split){chosen.insert(id);return;}for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x)choose(tile_index(t.level+1,t.x*2+x,t.y*2+y));
  };
  choose(0);bool complete=false;
  for(std::size_t round=0;round<=h.size();++round){std::set<unsigned> split;
    for(unsigned a:chosen)for(unsigned b:chosen)if(h[a].level+1<h[b].level&&adjacent(h[a],h[b]))split.insert(a);
    if(split.empty()){complete=true;break;}
    for(unsigned id:split){chosen.erase(id);const auto&t=h[id];for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x)choose(tile_index(t.level+1,t.x*2+x,t.y*2+y));}
  }
  require(complete,"view selection exceeded bounded balance work");std::vector<unsigned> ids(chosen.begin(),chosen.end());TerrainViewDecision decision;
  decision.plan_id=plan_id(r);decision.selection=evaluate(c,r,ids);decision.geometry_revision_id=geometry_id(c,decision.selection.leaf_keys);return decision;
}
TerrainViewEvaluation evaluate_terrain_view(const TerrainViewCatalog&c,const TerrainViewRequest&r,const std::vector<std::string>&keys){(void)validate_request(c,r);return evaluate(c,r,detail::terrain_partition_indices(c.source().resolution,keys));}
std::string terrain_view_request_text(const TerrainViewCatalog&c,const TerrainViewRequest&r){(void)validate_request(c,r);return "planet-terrain-view-v1\n"+r.source_id+'\n'+request_body(r);}
TerrainViewRequest parse_terrain_view_request(const TerrainViewCatalog&c,std::string_view text){
  numeric_profile();require(text.size()<=max_terrain_view_bytes,"view transfer exceeds 64 KiB");Tokens t(text);require(t.next()==terrain_view_schema_version,"wrong view transfer magic");TerrainViewRequest r;r.source_id=t.next();
  auto&v=r.view;auto&p=r.policy;v.position_m=t.vector();v.right=t.vector();v.up=t.vector();v.forward=t.vector();v.viewport_width=t.number<unsigned>();v.viewport_height=t.number<unsigned>();v.focal_x_px=t.number<double>();v.focal_y_px=t.number<double>();v.principal_x_px=t.number<double>();v.principal_y_px=t.number<double>();v.near_m=t.number<double>();
  p.target_error_px=t.number<double>();p.merge_ratio=t.number<double>();p.pin_radius_m=t.number<double>();const auto prev=t.next();p.previous_source_id=prev=="none"?"":std::string(prev);const auto count=t.number<unsigned>();require(count<=256,"too many previous leaves");require((count==0)==(prev=="none"),"invalid empty previous source marker");
  for(unsigned i=0;i<count;++i)p.previous_leaf_keys.emplace_back(t.next());require(t.next().empty(),"view transfer contains trailing token");(void)validate_request(c,r);return r;
}
std::string terrain_view_evaluation_json(const TerrainViewCatalog&c,const TerrainViewRequest&r,const TerrainViewEvaluation&e){require(e==evaluate_terrain_view(c,r,e.leaf_keys),"view evaluation was mutated");auto o=stream();evaluation_json(o,e);return o.str();}
TerrainViewPlan build_terrain_view(const TerrainViewCatalog&c,const TerrainViewRequest&r){
  const auto decision=select_terrain_view(c,r);TerrainRequest partition;partition.selection="partition";partition.max_error_m=0;partition.leaf_keys=decision.selection.leaf_keys;
  TerrainViewPlan p;p.source_id=c.source_id();p.plan_id=decision.plan_id;p.request=r;p.catalog=c.tiles();p.selection=decision.selection;p.terrain=build_terrain(c.source(),partition);require(p.terrain.revision_id==decision.geometry_revision_id,"partition geometry identity mismatch");return p;
}
TerrainViewPlan build_terrain_view(const TerrainSource&s,const TerrainViewRequest&r){return build_terrain_view(prepare_terrain_view_catalog(s),r);}
std::string terrain_view_plan_json(const TerrainViewPlan&p){
  const auto expected=build_terrain_view(p.terrain.source,p.request);require(p==expected,"view plan fields do not match immutable source and request");
  const auto&v=p.request.view;const auto&policy=p.request.policy;auto o=stream();
  o<<"{\"schema_version\":\""<<terrain_view_schema_version<<"\",\"view_version\":\""<<terrain_view_version<<"\",\"core_version\":\""<<version()<<"\",\"source_id\":\""<<p.source_id<<"\",\"plan_id\":\""<<p.plan_id<<"\",\"scope\":\"bounded regional projected correspondence; no added physical detail or raster-image guarantee\",\"view\":{\"position_m\":";vec_json(o,v.position_m);o<<",\"right\":";vec_json(o,v.right);o<<",\"up\":";vec_json(o,v.up);o<<",\"forward\":";vec_json(o,v.forward);
  o<<",\"viewport_width\":"<<v.viewport_width<<",\"viewport_height\":"<<v.viewport_height<<",\"focal_x_px\":"<<real(v.focal_x_px)<<",\"focal_y_px\":"<<real(v.focal_y_px)<<",\"principal_x_px\":"<<real(v.principal_x_px)<<",\"principal_y_px\":"<<real(v.principal_y_px)<<",\"near_m\":"<<real(v.near_m)<<"},\"policy\":{\"target_error_px\":"<<real(policy.target_error_px)<<",\"merge_ratio\":"<<real(policy.merge_ratio)<<",\"pin_radius_m\":"<<real(policy.pin_radius_m)<<",\"previous_source_id\":\""<<policy.previous_source_id<<"\",\"previous_leaf_keys\":";keys_json(o,policy.previous_leaf_keys);o<<"},\"catalog\":[";
  bool first=true;for(const auto&t:p.catalog){if(!first)o<<',';first=false;o<<"{\"key\":\""<<t.key<<"\",\"source_min_m\":";vec_json(o,t.source_min_m);o<<",\"source_max_m\":";vec_json(o,t.source_max_m);o<<",\"upload_error_m\":";vec_json(o,t.upload_error_m);o<<",\"quantization_pad_m\":";vec_json(o,t.quantization_pad_m);o<<",\"upload_bound_m\":";vec_json(o,t.upload_bound_m);o<<",\"expanded_min_m\":";vec_json(o,t.expanded_min_m);o<<",\"expanded_max_m\":";vec_json(o,t.expanded_max_m);o<<'}';}
  o<<"],\"selection\":";evaluation_json(o,p.selection);o<<",\"terrain\":"<<terrain_mesh_json(p.terrain)<<'}';auto text=o.str();require(text.size()+1<=max_terrain_json_bytes,"view JSON exceeds 8 MiB");return text;
}
std::optional<std::array<double,2>> project_terrain_point(const TerrainView&v,const V3&p){
  validate_view(v);for(double x:p)require(std::isfinite(x),"nonfinite projected point");const auto q=camera_point(v,p);for(double x:q)require(std::isfinite(x),"point projection overflow");if(q[2]<=v.near_m)return std::nullopt;
  std::array<double,2> result{v.principal_x_px+v.focal_x_px*q[0]/q[2],v.principal_y_px-v.focal_y_px*q[1]/q[2]};for(double x:result)require(std::isfinite(x),"pixel projection overflow");return result;
}
} // namespace planet
