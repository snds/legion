#include "planet/detail/number_parse.hpp"
#include "planet/terrain.hpp"
#include "planet/core.hpp"
#include "terrain_internal.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace planet {
namespace {
using Tri = std::array<unsigned, 3>;
using Point = std::array<long double, 3>;
using XY = std::array<long double, 2>;
constexpr std::string_view scope = "bounded regional source approximation; no added physical detail";
[[noreturn]] void bad(std::string_view why) { throw std::invalid_argument(std::string(why)); }
void require(bool condition, std::string_view why) { if (!condition) bad(why); }
bool bounded(double value, double low, double high) {
  return std::isfinite(value) && value >= low && value <= high;
}
void validate_source(const TerrainSource& s) {
  require(s.region_recipe_id.size() == 24 && s.region_recipe_id.starts_with("fnv1a64-"), "invalid terrain region recipe identity");
  for (std::size_t i=8;i<s.region_recipe_id.size();++i)
    require((s.region_recipe_id[i]>='0' && s.region_recipe_id[i]<='9') ||
            (s.region_recipe_id[i]>='a' && s.region_recipe_id[i]<='f'), "invalid terrain region recipe identity");
  require(s.resolution==16 || s.resolution==32 || s.resolution==64, "terrain resolution must be 16, 32 or 64");
  require(s.snapshot_index<=32 && bounded(s.time_years,0,8000), "invalid terrain snapshot/time");
  require(bounded(s.width_m,8000,64000), "terrain width must be 8000..64000 metres");
  require(s.ground_z_m.size()==static_cast<std::size_t>(s.resolution+1)*(s.resolution+1), "terrain source height count mismatch");
  for (double z:s.ground_z_m) require(bounded(z,-20000,20000), "terrain source height outside finite bounds");
}
void validate_request(const TerrainSource& s, const TerrainRequest& r) {
  if(r.selection=="partition") {
    require(r.max_error_m==0 && r.pin_east_m==0 && r.pin_north_m==0 && r.pin_radius_m==0,"partition mode requires zero preset policy fields");
    (void)detail::terrain_partition_indices(s.resolution,r.leaf_keys);
    return;
  }
  require(r.selection=="coarse" || r.selection=="mixed" || r.selection=="finest" || r.selection=="error", "unknown terrain selection");
  require(r.leaf_keys.empty(),"preset mode cannot supply partition keys");
  require(bounded(r.max_error_m,0,40000), "terrain max error must be finite and within 0..40000 metres");
  require(bounded(r.pin_east_m,-s.width_m/2,s.width_m/2) && bounded(r.pin_north_m,-s.width_m/2,s.width_m/2), "terrain pin center outside source domain");
  require(bounded(r.pin_radius_m,0,s.width_m), "terrain pin radius outside bounds");
}
std::ostringstream stream() {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::setprecision(std::numeric_limits<double>::max_digits10);
  return out;
}
std::string hash(std::string_view text) {
  auto out=stream();
  out << "fnv1a64-" << std::hex << std::setw(16) << std::setfill('0') << seed_fingerprint(text);
  return out.str();
}
std::string request_text(const TerrainRequest& r) {
  auto out=stream();
  if(r.selection=="partition") {
    out << "regional-partition-v1\n";
    for(const auto& k:r.leaf_keys)out << k << '\n';
    return out.str();
  }
  out << r.selection << '\n' << (r.max_error_m==0 ? 0:r.max_error_m) << '\n' << (r.pin_east_m==0 ? 0:r.pin_east_m) << '\n' << (r.pin_north_m==0 ? 0:r.pin_north_m) << '\n' << (r.pin_radius_m==0 ? 0:r.pin_radius_m) << '\n';
  return out.str();
}
std::string key(unsigned level, unsigned x, unsigned y) {
  return "L"+std::to_string(level)+"-X"+std::to_string(x)+"-Y"+std::to_string(y);
}
unsigned level_max(unsigned resolution) {
  unsigned result=0;
  while (resolution>4) { resolution/=2; ++result; }
  return result;
}
unsigned node(unsigned x, unsigned y, unsigned n) { return y*(n+1)+x; }
Point point(const TerrainSource& s, unsigned id) {
  return {static_cast<long double>(id%(s.resolution+1)), static_cast<long double>(id/(s.resolution+1)), s.ground_z_m.at(id)};
}
long double orient(const XY& a, const XY& b, const XY& c) {
  return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);
}
XY xy(const Point& p) { return {p[0],p[1]}; }
long double height(const std::array<Point,3>& t, const XY& p) {
  const long double area=orient(xy(t[0]),xy(t[1]),xy(t[2]));
  require(area>0, "terrain triangle is degenerate or clockwise");
  const long double u=orient(p,xy(t[1]),xy(t[2]))/area;
  const long double v=orient(xy(t[0]),p,xy(t[2]))/area;
  return u*t[0][2]+v*t[1][2]+(1-u-v)*t[2][2];
}
struct Polygon { std::array<XY,12> points{}; unsigned size{}; };
long double overlap_error(const std::array<Point,3>& a, const std::array<Point,3>& b) {
  Polygon polygon;
  polygon.size=3;
  for (unsigned i=0;i<3;++i) polygon.points[i]=xy(a[i]);
  for (unsigned edge=0;edge<3 && polygon.size;++edge) {
    Polygon clipped;
    const XY start=xy(b[edge]), end=xy(b[(edge+1)%3]);
    for (unsigned i=0;i<polygon.size;++i) {
      const XY p=polygon.points[i], q=polygon.points[(i+1)%polygon.size];
      const long double dp=orient(start,end,p), dq=orient(start,end,q);
      if (dp>=0) clipped.points[clipped.size++]=p;
      if ((dp<0 && dq>0) || (dp>0 && dq<0)) {
        const long double fraction=dp/(dp-dq);
        clipped.points[clipped.size++]={p[0]+fraction*(q[0]-p[0]),p[1]+fraction*(q[1]-p[1])};
      }
    }
    require(clipped.size<=9, "terrain overlay clipping exceeded bounded polygon size");
    polygon=clipped;
  }
  long double result=0;
  for (unsigned i=0;i<polygon.size;++i)
    result=std::max(result,std::abs(height(a,polygon.points[i])-height(b,polygon.points[i])));
  return result;
}
std::vector<Tri> cell_triangles(unsigned i, unsigned j, unsigned step, unsigned mask, unsigned n) {
  const unsigned a=node(i,j,n), b=node(i+step,j,n), c=node(i,j+step,n), d=node(i+step,j+step,n);
  if (!mask) return {{a,b,d},{a,d,c}};
  require(step>=2 && step%2==0 && mask<16, "invalid terrain stitch mask or grid step");
  std::vector<unsigned> polygon{a};
  if (mask&1) polygon.push_back(node(i+step/2,j,n));
  polygon.push_back(b);
  if (mask&2) polygon.push_back(node(i+step,j+step/2,n));
  polygon.push_back(d);
  if (mask&4) polygon.push_back(node(i+step/2,j+step,n));
  polygon.push_back(c);
  if (mask&8) polygon.push_back(node(i,j+step/2,n));
  const unsigned center=node(i+step/2,j+step/2,n);
  std::vector<Tri> result;
  for (std::size_t k=0;k<polygon.size();++k) result.push_back({center,polygon[k],polygon[(k+1)%polygon.size()]});
  return result;
}
unsigned cell_mask(unsigned cx,unsigned cy,unsigned mask) {
  return mask & ((cy==0 ? 1U:0U)|(cx==3 ? 2U:0U)|(cy==3 ? 4U:0U)|(cx==0 ? 8U:0U));
}
std::vector<Tri> tile_triangles(const TerrainHierarchyTile& t, unsigned mask, unsigned n) {
  std::vector<Tri> result;
  for (unsigned cy=0;cy<4;++cy) for (unsigned cx=0;cx<4;++cx) {
    const auto cell=cell_triangles(t.x*t.span+cx*t.step,t.y*t.span+cy*t.step,t.step,cell_mask(cx,cy,mask),n);
    result.insert(result.end(),cell.begin(),cell.end());
  }
  return result;
}
long double cell_error(const TerrainSource& s, unsigned i,unsigned j,unsigned step,unsigned mask) {
  if (step==1) return 0;
  long double result=0;
  const auto emitted=cell_triangles(i,j,step,mask,s.resolution);
  for (const auto& ids:emitted) {
    const std::array<Point,3> coarse{point(s,ids[0]),point(s,ids[1]),point(s,ids[2])};
    const auto [minx,maxx]=std::minmax({coarse[0][0],coarse[1][0],coarse[2][0]});
    const auto [miny,maxy]=std::minmax({coarse[0][1],coarse[1][1],coarse[2][1]});
    for (unsigned y=static_cast<unsigned>(miny);y<static_cast<unsigned>(maxy);++y)
      for (unsigned x=static_cast<unsigned>(minx);x<static_cast<unsigned>(maxx);++x) {
        const auto fine=cell_triangles(x,y,1,0,s.resolution);
        for (const auto& f:fine) result=std::max(result,overlap_error(coarse,{point(s,f[0]),point(s,f[1]),point(s,f[2])}));
      }
  }
  return result;
}
long double regular_height(const TerrainSource& s,const TerrainHierarchyTile& t,unsigned i,unsigned j) {
  const unsigned ix=std::min((i-t.x*t.span)/t.step,3U), iy=std::min((j-t.y*t.span)/t.step,3U);
  const unsigned startx=t.x*t.span+ix*t.step,starty=t.y*t.span+iy*t.step;
  const auto cells=cell_triangles(startx,starty,t.step,0,s.resolution);
  const auto& ids=(i-startx>=j-starty) ? cells[0] : cells[1];
  return height({point(s,ids[0]),point(s,ids[1]),point(s,ids[2])},{static_cast<long double>(i),static_cast<long double>(j)});
}
std::vector<TerrainHierarchyTile> make_hierarchy(const TerrainSource& s,unsigned max_level,double margin) {
  std::vector<TerrainHierarchyTile> tiles;
  for (unsigned l=0;l<=max_level;++l) for (unsigned y=0;y<(1U<<l);++y) for (unsigned x=0;x<(1U<<l);++x) {
    TerrainHierarchyTile t;
    t.level=l;t.x=x;t.y=y;t.span=s.resolution/(1U<<l);t.step=t.span/4;t.key=key(l,x,y);
    t.parent_key=l ? key(l-1,x/2,y/2):"";
    TerrainHierarchyTile parent;
    if (l) {parent.x=x/2;parent.y=y/2;parent.span=t.span*2;parent.step=t.step*2;}
    for (unsigned j=0;j<5;++j) for(unsigned i=0;i<5;++i) {
      const unsigned gx=x*t.span+i*t.step,gy=y*t.span+j*t.step,k=j*5+i;
      t.node_ids[k]=node(gx,gy,s.resolution);
      if (l) t.parent_residual_m[k]=static_cast<double>(static_cast<long double>(s.ground_z_m[t.node_ids[k]])-regular_height(s,parent,gx,gy));
    }
    if (t.step>1) {
      std::array<long double,16> errors{};
      // Most cells have one possible topology; corners have four. Reuse each
      // cell's overlay result across whole-tile masks instead of 16 full scans.
      for (unsigned cy=0;cy<4;++cy) for (unsigned cx=0;cx<4;++cx) {
        std::map<unsigned,long double> local;
        for (unsigned mask=0;mask<16;++mask) {
          const unsigned cm=cell_mask(cx,cy,mask);
          auto it=local.find(cm);
          if (it==local.end()) it=local.emplace(cm,cell_error(s,x*t.span+cx*t.step,y*t.span+cy*t.step,t.step,cm)).first;
          errors[mask]=std::max(errors[mask],it->second);
        }
      }
      for (unsigned mask=0;mask<16;++mask) {
        // Equality is established only when every affine overlay value agrees.
        t.mask_error_m[mask]=errors[mask]==0 ? 0 : static_cast<double>(errors[mask])+margin;
        t.max_error_m=std::max(t.max_error_m,t.mask_error_m[mask]);
      }
    }
    tiles.push_back(std::move(t));
  }
  return tiles;
}
unsigned tile_index(unsigned l,unsigned x,unsigned y) {
  unsigned offset=0;
  for (unsigned k=0;k<l;++k) offset+=(1U<<(2*k));
  return offset+y*(1U<<l)+x;
}
bool adjacent(const TerrainHierarchyTile& a,const TerrainHierarchyTile& b) {
  const unsigned ax=a.x*a.span,ay=a.y*a.span,bx=b.x*b.span,by=b.y*b.span;
  return (((ax+a.span==bx)||(bx+b.span==ax)) && std::max(ay,by)<std::min(ay+a.span,by+b.span)) ||
         (((ay+a.span==by)||(by+b.span==ay)) && std::max(ax,bx)<std::min(ax+a.span,bx+b.span));
}
bool pinned(const TerrainSource& s,const TerrainRequest& r,const TerrainHierarchyTile& t) {
  if (r.pin_radius_m==0) return false;
  const long double scale=static_cast<long double>(s.width_m)/s.resolution;
  const long double lowx=t.x*t.span*scale-s.width_m/2,lowy=t.y*t.span*scale-s.width_m/2;
  const long double highx=lowx+t.span*scale,highy=lowy+t.span*scale;
  const long double dx=std::max({lowx-r.pin_east_m,0.0L,static_cast<long double>(r.pin_east_m)-highx});
  const long double dy=std::max({lowy-r.pin_north_m,0.0L,static_cast<long double>(r.pin_north_m)-highy});
  return dx*dx+dy*dy<=static_cast<long double>(r.pin_radius_m)*r.pin_radius_m;
}
void select_recursive(const TerrainMesh& mesh,unsigned id,std::set<unsigned>& selected) {
  const auto& t=mesh.hierarchy[id];
  const bool split=t.level<mesh.max_level &&
    (mesh.request.selection=="finest" || (mesh.request.selection=="mixed" && t.x==0 && t.y==0) ||
     (mesh.request.selection=="error" && t.max_error_m>mesh.request.max_error_m) ||
     pinned(mesh.source,mesh.request,t));
  if (!split) {selected.insert(id);return;}
  for (unsigned dy=0;dy<2;++dy) for(unsigned dx=0;dx<2;++dx)
    select_recursive(mesh,tile_index(t.level+1,t.x*2+dx,t.y*2+dy),selected);
}
void split_leaf(const TerrainMesh& mesh,unsigned id,std::set<unsigned>& selected) {
  const auto& t=mesh.hierarchy[id];
  require(t.level<mesh.max_level,"cannot split finest terrain leaf");
  selected.erase(id);
  for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx)
    select_recursive(mesh,tile_index(t.level+1,t.x*2+dx,t.y*2+dy),selected);
}
std::set<unsigned> select(const TerrainMesh& mesh) {
  if(mesh.request.selection=="partition") {
    const auto ids=detail::terrain_partition_indices(mesh.source.resolution,mesh.request.leaf_keys);
    return {ids.begin(),ids.end()};
  }
  std::set<unsigned> selected;
  select_recursive(mesh,0,selected);
  for (unsigned round=0;round<=mesh.hierarchy.size();++round) {
    std::set<unsigned> to_split;
    for(unsigned a:selected) for(unsigned b:selected) {
      const auto& ta=mesh.hierarchy[a];const auto& tb=mesh.hierarchy[b];
      if(ta.level+1<tb.level && adjacent(ta,tb))to_split.insert(a);
    }
    if(to_split.empty())return selected;
    for(unsigned id:to_split)split_leaf(mesh,id,selected);
  }
  bad("terrain balance exceeded bounded hierarchy");
}
unsigned edge_mask(const TerrainHierarchyTile& t,const std::set<unsigned>& selected,const std::vector<TerrainHierarchyTile>& hierarchy) {
  unsigned mask=0;
  const unsigned tx=t.x*t.span,ty=t.y*t.span;
  for(unsigned id:selected) {
    const auto& other=hierarchy[id];
    if(other.level<=t.level || !adjacent(t,other))continue;
    require(other.level==t.level+1,"unbalanced terrain selection");
    const unsigned ox=other.x*other.span,oy=other.y*other.span;
    if(oy+other.span==ty)mask|=1;
    if(ox==tx+t.span)mask|=2;
    if(oy==ty+t.span)mask|=4;
    if(ox+other.span==tx)mask|=8;
  }
  return mask;
}
void make_geometry(TerrainMesh& mesh) {
  const auto selected=select(mesh);
  std::vector<Tri> source_triangles;
  std::set<unsigned> nodes;
  for(unsigned id:selected) {
    const auto& t=mesh.hierarchy[id];
    const unsigned mask=edge_mask(t,selected,mesh.hierarchy);
    const auto tris=tile_triangles(t,mask,mesh.source.resolution);
    TerrainLeaf leaf{t.key,t.level,t.x,t.y,t.span,t.step,mask,source_triangles.size(),tris.size(),t.mask_error_m[mask]};
    for(const auto& tri:tris) {source_triangles.push_back(tri);mesh.triangle_tiles.push_back(static_cast<unsigned>(mesh.leaves.size()));nodes.insert(tri.begin(),tri.end());}
    mesh.max_error_m=std::max(mesh.max_error_m,leaf.error_m);
    mesh.leaves.push_back(std::move(leaf));
  }
  std::vector<unsigned> indices(mesh.source.ground_z_m.size(),std::numeric_limits<unsigned>::max());
  for(unsigned id:nodes) {
    const unsigned x=id%(mesh.source.resolution+1),y=id/(mesh.source.resolution+1);
    indices[id]=static_cast<unsigned>(mesh.vertices.size());
    mesh.vertices.push_back({id,{x,y},{(static_cast<double>(x)/mesh.source.resolution-0.5)*mesh.source.width_m,
                                     (static_cast<double>(y)/mesh.source.resolution-0.5)*mesh.source.width_m,mesh.source.ground_z_m[id]}});
  }
  for(const auto& tri:source_triangles)mesh.triangles.push_back({indices[tri[0]],indices[tri[1]],indices[tri[2]]});
  require(mesh.hierarchy.size()<=341 && mesh.leaves.size()<=256 && mesh.vertices.size()<=4225 && mesh.triangles.size()<=8192,"terrain output exceeded topology bounds");
}
void validate_mesh(const TerrainMesh& mesh) {
  // Validation precedes indexing even for externally corrupted public structs.
  validate_source(mesh.source);validate_request(mesh.source,mesh.request);
  require(mesh.hierarchy.size()<=341 && mesh.leaves.size()<=256 && mesh.vertices.size()<=4225 && mesh.triangles.size()<=8192 && mesh.triangle_tiles.size()==mesh.triangles.size(),"invalid terrain mesh counts");
  require(mesh==build_terrain(mesh.source,mesh.request),"terrain mesh does not match its immutable source and complete request");
}
void validate_query(double east,double north,const TerrainSource& s) {
  require(bounded(east,-s.width_m/2,s.width_m/2) && bounded(north,-s.width_m/2,s.width_m/2),"terrain query is nonfinite or outside source domain");
}
TerrainSurfaceQuery query_triangles(const TerrainSource& s,const std::vector<Tri>& triangles,
                                    const std::vector<TerrainVertex>& vertices,double east,double north) {
  validate_query(east,north,s);
  const XY p{(static_cast<long double>(east)/s.width_m+0.5L)*s.resolution,
             (static_cast<long double>(north)/s.width_m+0.5L)*s.resolution};
  for (unsigned id=0;id<triangles.size();++id) {
    const auto& ids=triangles[id];
    const auto& va=vertices[ids[0]];const auto& vb=vertices[ids[1]];const auto& vc=vertices[ids[2]];
    const XY a{static_cast<long double>(va.grid[0]),static_cast<long double>(va.grid[1])};
    const XY b{static_cast<long double>(vb.grid[0]),static_cast<long double>(vb.grid[1])};
    const XY c{static_cast<long double>(vc.grid[0]),static_cast<long double>(vc.grid[1])};
    const long double area=orient(a,b,c);
    require(area>0,"invalid terrain query triangle");
    const long double u=orient(p,b,c)/area,v=orient(a,p,c)/area,w=1-u-v;
    if(u < -terrain_query_tolerance || v < -terrain_query_tolerance || w < -terrain_query_tolerance)continue;
    TerrainSurfaceQuery result;
    result.triangle_id=id;result.node_ids={va.node_id,vb.node_id,vc.node_id};
    result.barycentric={static_cast<double>(u),static_cast<double>(v),static_cast<double>(w)};
    result.position_m={east,north,static_cast<double>(u*va.position_m[2]+v*vb.position_m[2]+w*vc.position_m[2])};
    const auto& av=va.position_m;const auto& bv=vb.position_m;const auto& cv=vc.position_m;
    const std::array<long double,3> ab{bv[0]-av[0],bv[1]-av[1],bv[2]-av[2]},ac{cv[0]-av[0],cv[1]-av[1],cv[2]-av[2]};
    const std::array<long double,3> cross{ab[1]*ac[2]-ab[2]*ac[1],ab[2]*ac[0]-ab[0]*ac[2],ab[0]*ac[1]-ab[1]*ac[0]};
    const long double norm=std::sqrt(cross[0]*cross[0]+cross[1]*cross[1]+cross[2]*cross[2]);
    result.normal_unit={static_cast<double>(cross[0]/norm),static_cast<double>(cross[1]/norm),static_cast<double>(cross[2]/norm)};
    return result;
  }
  bad("terrain query did not intersect a valid surface triangle");
}
template<class T> void array_json(std::ostream& out,const T& values) {
  out << '[';bool first=true;
  for(const auto& v:values){if(!first)out<<',';first=false;out<<v;}out<<']';
}
std::string mesh_json_unchecked(const TerrainMesh& mesh) {
  auto out=stream();
  out << "{\"schema_version\":\"" << terrain_schema_version << "\",\"topology_version\":\"" << terrain_topology_version
      << "\",\"core_version\":\"" << version() << "\",\"source_id\":\"" << mesh.source_id << "\",\"revision_id\":\"" << mesh.revision_id
      << "\",\"scope\":\"" << scope << "\",\"source\":{\"region_recipe_id\":\"" << mesh.source.region_recipe_id
      << "\",\"snapshot_index\":" << mesh.source.snapshot_index << ",\"time_years\":" << mesh.source.time_years
      << ",\"resolution\":" << mesh.source.resolution << ",\"width_m\":" << mesh.source.width_m << ",\"ground_z_m\":";
  array_json(out,mesh.source.ground_z_m);
  out << "},\"request\":{\"selection\":\"" << mesh.request.selection << "\",\"max_error_m\":" << mesh.request.max_error_m
      << ",\"pin_east_m\":" << mesh.request.pin_east_m << ",\"pin_north_m\":" << mesh.request.pin_north_m << ",\"pin_radius_m\":" << mesh.request.pin_radius_m
      ;
  if(mesh.request.selection=="partition") {
    out << ",\"leaf_keys\":[";bool first_key=true;
    for(const auto& k:mesh.request.leaf_keys){if(!first_key)out<<',';first_key=false;out<<'"'<<k<<'"';}
    out << ']';
  }
  out << "},\"error_margin_m\":" << mesh.error_margin_m << ",\"max_error_m\":" << mesh.max_error_m << ",\"max_level\":" << mesh.max_level << ",\"hierarchy\":[";
  bool first=true;
  for(const auto& t:mesh.hierarchy) {
    if(!first)out<<',';first=false;
    out << "{\"key\":\"" << t.key << "\",\"level\":" << t.level << ",\"x\":" << t.x << ",\"y\":" << t.y << ",\"span\":" << t.span << ",\"step\":" << t.step
        << ",\"parent_key\":\"" << t.parent_key << "\",\"node_ids\":";array_json(out,t.node_ids);
    out << ",\"parent_residual_m\":";array_json(out,t.parent_residual_m);
    out << ",\"mask_error_m\":";array_json(out,t.mask_error_m);out << ",\"max_error_m\":" << t.max_error_m << '}';
  }
  out << "],\"vertices\":[";first=true;
  for(const auto& v:mesh.vertices){if(!first)out<<',';first=false;out<<"{\"node_id\":"<<v.node_id<<",\"grid\":";array_json(out,v.grid);out<<",\"position_m\":";array_json(out,v.position_m);out<<'}';}
  out << "],\"triangles\":[";first=true;
  for(const auto& t:mesh.triangles){if(!first)out<<',';first=false;array_json(out,t);}
  out << "],\"triangle_tiles\":";array_json(out,mesh.triangle_tiles);
  out << ",\"leaves\":[";first=true;
  for(const auto& t:mesh.leaves){if(!first)out<<',';first=false;out<<"{\"key\":\""<<t.key<<"\",\"level\":"<<t.level<<",\"x\":"<<t.x<<",\"y\":"<<t.y<<",\"span\":"<<t.span<<",\"step\":"<<t.step<<",\"edge_mask\":"<<t.edge_mask<<",\"first_triangle\":"<<t.first_triangle<<",\"triangle_count\":"<<t.triangle_count<<",\"error_m\":"<<t.error_m<<'}';}
  out << "]}";
  auto result=out.str();require(result.size()+1<=max_terrain_json_bytes,"terrain JSON exceeds bounded output size");return result;
}
class Tokens {
public:
  explicit Tokens(std::string_view text):remaining(text){}
  std::string_view next() {
    while(!remaining.empty() && whitespace(remaining.front()))remaining.remove_prefix(1);
    const std::size_t length=remaining.find_first_of(" \t\r\n\v\f");
    auto result=remaining.substr(0,length);
    remaining.remove_prefix(result.size());return result;
  }
  template<class T> T number() {
    const auto token=next();T value{};
    const auto parsed=planet::detail::parse_number(token.data(),token.data()+token.size(),value);
    require(!token.empty() && parsed.ec==std::errc{} && parsed.ptr==token.data()+token.size(),"terrain source requires complete numeric tokens");
    return value;
  }
private:
  static bool whitespace(char c){return c==' '||c=='\t'||c=='\r'||c=='\n'||c=='\v'||c=='\f';}
  std::string_view remaining;
};
} // namespace

std::vector<unsigned> detail::terrain_partition_indices(unsigned resolution,const std::vector<std::string>& keys) {
  require(resolution==16 || resolution==32 || resolution==64,"invalid partition resolution");
  require(!keys.empty() && keys.size()<=256,"partition requires 1..256 leaves");
  const unsigned last_level=level_max(resolution),side=1U<<last_level;
  std::array<int,256> owner;owner.fill(-1);
  std::vector<unsigned> ids,levels;
  for(const auto& text:keys) {
    require(text.size()<=12 && text.starts_with('L'),"malformed partition key");
    std::size_t at=1;
    auto number=[&]() {
      unsigned v{};const auto p=planet::detail::parse_number(text.data()+at,text.data()+text.size(),v);
      require(p.ec==std::errc{} && p.ptr!=text.data()+at,"malformed partition number");
      at=static_cast<std::size_t>(p.ptr-text.data());return v;
    };
    const unsigned l=number();require(at+2<=text.size() && text.substr(at,2)=="-X","malformed partition key");at+=2;
    const unsigned x=number();require(at+2<=text.size() && text.substr(at,2)=="-Y","malformed partition key");at+=2;
    const unsigned y=number();require(at==text.size() && l<=last_level && x<(1U<<l) && y<(1U<<l) && text==key(l,x,y),"invalid canonical partition key");
    const unsigned id=tile_index(l,x,y);require(ids.empty() || id>ids.back(),"partition keys must be unique and canonical");
    const unsigned span=1U<<(last_level-l),index=static_cast<unsigned>(ids.size());
    for(unsigned j=y*span;j<(y+1)*span;++j)for(unsigned i=x*span;i<(x+1)*span;++i) {
      require(owner[j*side+i]<0,"partition leaves overlap");owner[j*side+i]=static_cast<int>(index);
    }
    ids.push_back(id);levels.push_back(l);
  }
  for(unsigned j=0;j<side;++j)for(unsigned i=0;i<side;++i) {
    const int a=owner[j*side+i];require(a>=0,"partition leaves leave a hole");
    for(const auto offset:std::array<std::array<unsigned,2>,2>{{{1,0},{0,1}}}) {
      if(i+offset[0]>=side || j+offset[1]>=side)continue;
      const int b=owner[(j+offset[1])*side+i+offset[0]];require(b>=0,"partition leaves leave a hole");
      require(std::abs(static_cast<int>(levels[a])-static_cast<int>(levels[b]))<=1,"partition is not 2:1 balanced");
    }
  }
  return ids;
}

std::string terrain_source_text(const TerrainSource& s) {
  validate_source(s);auto out=stream();
  out << "planet-terrain-source-v1\n" << s.region_recipe_id << '\n' << s.snapshot_index << ' ' << (s.time_years==0 ? 0:s.time_years) << ' ' << s.resolution << ' ' << s.width_m << '\n';
  for(double z:s.ground_z_m)out<<(z==0 ? 0:z)<<'\n';
  auto text=out.str();require(text.size()<=max_terrain_source_bytes,"terrain source text exceeds bounded size");return text;
}
TerrainSource parse_terrain_source(std::string_view text) {
  require(text.size()<=max_terrain_source_bytes,"terrain source input exceeds 512 KiB");
  Tokens tokens(text);require(tokens.next()=="planet-terrain-source-v1","invalid terrain source version");
  TerrainSource s;s.region_recipe_id=tokens.next();s.snapshot_index=tokens.number<unsigned>();s.time_years=tokens.number<double>();s.resolution=tokens.number<unsigned>();s.width_m=tokens.number<double>();
  require(s.resolution==16 || s.resolution==32 || s.resolution==64,"invalid terrain source resolution");
  for(unsigned i=0;i<(s.resolution+1)*(s.resolution+1);++i)s.ground_z_m.push_back(tokens.number<double>());
  require(tokens.next().empty(),"terrain source contains trailing tokens");validate_source(s);return s;
}
TerrainSource extract_terrain_source(const CatchmentHistory& history,unsigned snapshot) {
  require(snapshot<history.snapshots.size(),"terrain snapshot index outside catchment history");
  const auto& state=history.snapshots[snapshot];
  TerrainSource s{history.recipe_id,state.index,state.time_years,history.recipe.resolution,history.recipe.width_m,state.ground_z_m};
  validate_source(s);
  require(state.index==snapshot && history.grid.resolution==s.resolution,"catchment snapshot/grid identity mismatch");
  require(history.grid.positions_xy_m.size()==s.ground_z_m.size() && history.grid.triangles.size()==static_cast<std::size_t>(s.resolution)*s.resolution*2,"catchment source topology count mismatch");
  for(unsigned j=0;j<=s.resolution;++j)for(unsigned i=0;i<=s.resolution;++i) {
    const auto& xy=history.grid.positions_xy_m[node(i,j,s.resolution)];
    const std::array<double,2> expected{(static_cast<double>(i)/s.resolution-0.5)*s.width_m,(static_cast<double>(j)/s.resolution-0.5)*s.width_m};
    require(xy==expected,"catchment source coordinates differ from canonical terrain grid");
  }
  for(unsigned j=0;j<s.resolution;++j)for(unsigned i=0;i<s.resolution;++i) {
    const auto expected=cell_triangles(i,j,1,0,s.resolution);const unsigned offset=(j*s.resolution+i)*2;
    require(history.grid.triangles[offset]==expected[0] && history.grid.triangles[offset+1]==expected[1],"catchment source triangles differ from canonical terrain topology");
  }
  return s;
}
TerrainMesh build_terrain(const TerrainSource& s,const TerrainRequest& r) {
  validate_source(s);validate_request(s,r);
  TerrainMesh result;result.source=s;result.request=r;result.source_id=hash(terrain_source_text(s));
  result.revision_id=hash(result.source_id+"\n"+std::string(terrain_topology_version)+"\n"+request_text(r));
  result.max_level=level_max(s.resolution);
  double max_height=0;for(double z:s.ground_z_m)max_height=std::max(max_height,std::abs(z));
  result.error_margin_m=1e-8+1e-12*max_height;
  result.hierarchy=make_hierarchy(s,result.max_level,result.error_margin_m);make_geometry(result);return result;
}
std::string terrain_mesh_json(const TerrainMesh& mesh) {validate_mesh(mesh);return mesh_json_unchecked(mesh);}
TerrainSurfaceQuery query_terrain_source(const TerrainSource& s,double east,double north) {
  validate_source(s);validate_query(east,north,s);
  std::vector<TerrainVertex> vertices;vertices.reserve(s.ground_z_m.size());
  for(unsigned j=0;j<=s.resolution;++j)for(unsigned i=0;i<=s.resolution;++i) {
    const unsigned id=node(i,j,s.resolution);
    vertices.push_back({id,{i,j},{(static_cast<double>(i)/s.resolution-0.5)*s.width_m,(static_cast<double>(j)/s.resolution-0.5)*s.width_m,s.ground_z_m[id]}});
  }
  std::vector<Tri> triangles;triangles.reserve(s.resolution*s.resolution*2);
  for(unsigned j=0;j<s.resolution;++j)for(unsigned i=0;i<s.resolution;++i){const auto cell=cell_triangles(i,j,1,0,s.resolution);triangles.insert(triangles.end(),cell.begin(),cell.end());}
  auto result=query_triangles(s,triangles,vertices,east,north);result.source_id=hash(terrain_source_text(s));result.source_height_m=result.position_m[2];return result;
}
TerrainSurfaceQuery query_terrain_surface(const TerrainMesh& mesh,double east,double north) {
  validate_query(east,north,mesh.source);validate_mesh(mesh);
  auto result=query_triangles(mesh.source,mesh.triangles,mesh.vertices,east,north);
  result.source_id=mesh.source_id;result.revision_id=mesh.revision_id;result.leaf_key=mesh.leaves[mesh.triangle_tiles[result.triangle_id]].key;
  result.source_height_m=query_terrain_source(mesh.source,east,north).position_m[2];result.source_error_m=std::abs(result.position_m[2]-result.source_height_m);return result;
}

double terrain_overlay_error(const std::vector<std::array<double,3>>& vertices,const std::vector<Tri>& emitted,const std::vector<Tri>& source) {
  require(vertices.size()>=3 && vertices.size()<=4225 && !emitted.empty() && !source.empty() && emitted.size()<=8192 && source.size()<=8192,"terrain overlay fixture exceeds geometry bounds");
  require(emitted.size()*source.size()<=4'000'000,"terrain overlay fixture exceeds pair-work bound");
  std::vector<Point> points;points.reserve(vertices.size());
  for(const auto& v:vertices){require(bounded(v[0],-64,64)&&bounded(v[1],-64,64)&&bounded(v[2],-20000,20000),"invalid terrain overlay vertex");points.push_back({v[0],v[1],v[2]});}
  auto validate=[&](const std::vector<Tri>& tris) {
    std::map<std::pair<unsigned,unsigned>,std::pair<unsigned,int>> edges;
    long double minx=64,miny=64,maxx=-64,maxy=-64,area=0;
    for(const auto& tri:tris) {
      for(unsigned i:tri)require(i<points.size(),"terrain overlay triangle index outside vertices");
      const long double a=orient(xy(points[tri[0]]),xy(points[tri[1]]),xy(points[tri[2]]));require(a>0,"terrain overlay has degenerate or clockwise triangle");area+=a/2;
      for(unsigned i=0;i<3;++i){const unsigned p=tri[i],q=tri[(i+1)%3];auto& e=edges[{std::min(p,q),std::max(p,q)}];++e.first;e.second+=p<q ? 1:-1;minx=std::min(minx,points[p][0]);maxx=std::max(maxx,points[p][0]);miny=std::min(miny,points[p][1]);maxy=std::max(maxy,points[p][1]);}
    }
    require(maxx>minx&&maxy>miny&&std::abs(area-(maxx-minx)*(maxy-miny))<=1e-10L,"terrain overlay surface does not cover its rectangle");
    for(const auto& [ids,e]:edges) {
      require(e.first<=2 && (e.first==1 || e.second==0),"terrain overlay edge incidence is inconsistent");
      if(e.first==1){const auto& a=points[ids.first];const auto& b=points[ids.second];require((a[0]==b[0]&&(a[0]==minx||a[0]==maxx))||(a[1]==b[1]&&(a[1]==miny||a[1]==maxy)),"terrain overlay has an interior boundary or T-junction");}
    }
    return std::array<long double,4>{minx,miny,maxx,maxy};
  };
  require(validate(emitted)==validate(source),"terrain overlay surfaces have different domains");
  long double result=0;
  for(const auto& e:emitted)for(const auto& s:source)result=std::max(result,overlap_error({points[e[0]],points[e[1]],points[e[2]]},{points[s[0]],points[s[1]],points[s[2]]}));
  return static_cast<double>(result);
}
} // namespace planet
