#include "planet/scale_globe.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <numbers>
#include <set>
#include <stdexcept>
#include <tuple>

namespace planet::scale {
Vec operator+(Vec a, Vec b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
Vec operator*(Vec a, double s) { return {a.x*s,a.y*s,a.z*s}; }
double dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
double length(Vec a) { return std::sqrt(dot(a,a)); }
Vec unit(Vec a) { const auto l=length(a); if (!(l>0) || !std::isfinite(l)) throw std::invalid_argument("invalid direction"); return a*(1/l); }
Vec position(double lat, double lon, double alt) {
    if (!std::isfinite(lat)||!std::isfinite(lon)||!std::isfinite(alt)||std::abs(lat)>90||std::abs(lon)>180||alt< -10000||alt>1e8)
        throw std::invalid_argument("invalid globe pose");
    lat*=std::numbers::pi/180; lon*=std::numbers::pi/180;
    return Vec{std::cos(lat)*std::cos(lon),std::cos(lat)*std::sin(lon),std::sin(lat)}*(radius_m+alt);
}
Sample sample(Vec d) {
    d=unit(d);
    const double continent=std::sin(3*d.x+0.5)*std::cos(4*d.y-0.4)+0.45*std::sin(5*d.z+2*d.x);
    const double broad=2300*continent-450;
    const double ridge=800*std::pow(std::sin(38*d.x+19*d.y+11*d.z),2)*std::max(0.0,continent);
    // North-pole reference site: a 16 km crater and 1/5/10/25/50/100 km rings.
    const double r=radius_m*std::atan2(std::hypot(d.x,d.y),d.z);
    const double crater=900*std::exp(-std::pow((r-16000)/2600,2))-600*std::exp(-std::pow(r/11000,2));
    const double local=120*std::sin(d.x*radius_m/700)*std::cos(d.y*radius_m/1100)*std::exp(-std::pow(r/90000,2));
    const double reference_island=1800*std::exp(-std::pow(r/130000,4));
    // Global authored relief gives every face a visible flight reference, even basins.
    const double rolling=180*std::sin(1700*d.x+400*d.z)*std::cos(1500*d.y-300*d.z)
        +35*std::sin(7000*d.x)*std::cos(6000*d.y+2000*d.z);
    const double h=broad+ridge+crater+local+reference_island+rolling;
    std::array<float,3> c;
    if(h<0) c={0.018f,0.10f,0.19f};
    else if(h<180) c={0.49f,0.40f,0.22f};
    else if(h<1800) c={0.13f,0.28f,0.10f};
    else c={0.44f,0.39f,0.29f};
    if(h>2600) c={0.72f,0.74f,0.69f};
    double stripe=0.65+0.35*(0.5+0.5*std::sin(d.x*radius_m/2000)*
        std::cos(d.y*radius_m/2300)*std::cos(d.z*radius_m/2700));
    for(double ring:{1000.,5000.,10000.,25000.,50000.,100000.})
        if(std::abs(r-ring)<std::max(80.,ring*0.05)) stripe*=0.3;
    // Longitude-sector pattern makes heading and north-pole traversal recognizable.
    if (r<100000 && d.x*d.y<0) { c[0]*=1.2f; c[1]*=0.85f; }
    for(auto& v:c) v=static_cast<float>(v*stripe);
    return {h,c};
}
namespace {
constexpr int grid=8;
constexpr int Q=1<<22; // dyadic cube coordinates shared across all faces/levels
using Key=std::array<int,3>;
Key cube(int face,int u,int v) {
    switch(face) {
    case 0:return {Q,u,v}; case 1:return {-Q,-u,v};
    case 2:return {-u,Q,v}; case 3:return {u,-Q,v};
    case 4:return {u,v,Q}; default:return {u,-v,-Q};
    }
}
Vec direction(Key k) { return unit({double(k[0]),double(k[1]),double(k[2])}); }
Key node(Tile t,int i,int j) {
    const int step=(2*Q)/(grid*(1<<t.level));
    return cube(t.face,-Q+(t.x*grid+i)*step,-Q+(t.y*grid+j)*step);
}
Vec surface(Key k) { auto d=direction(k); return d*(radius_m+sample(d).height_m); }
Vec center(Tile t) { return direction(node(t,grid/2,grid/2)); }
double priority(Tile t,Vec cam) {
    const auto d=center(t);
    const auto width=2*radius_m/(1<<t.level);
    const auto dist=length(cam-d*(radius_m+sample(d).height_m));
    return width/std::max(10.,dist-width*0.8);
}
// Every cube edge line has a canonical axis and fixed coordinates. Collect all
// grid endpoints first so coarser triangle fans consume finer neighbour nodes.
using Line=std::tuple<int,int,int>;
Line line(Key a, Key b) {
    for(int axis=0;axis<3;++axis) if(a[axis]!=b[axis]) return {axis,a[(axis+1)%3],a[(axis+2)%3]};
    throw std::logic_error("zero length edge");
}
Vec cross(Vec a,Vec b) {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
}
Mesh build(Vec camera,int max_level,int max_tiles) {
    if(!std::isfinite(length(camera)) || length(camera)<radius_m-10000 || length(camera)>2e8 || max_level<0 || max_level>18 || max_tiles<6 || max_tiles>768)
        throw std::invalid_argument("outside globe build limits");
    const auto start=std::chrono::steady_clock::now();
    Mesh out; out.camera_m=camera;
    std::vector<Tile> tiles;
    for(int face=0;face<6;++face) tiles.push_back({face,0,0,0});
    while(true) {
        int best=-1; double score=0.65;
        for(int i=0;i<int(tiles.size());++i) if(tiles[i].level<max_level) {
            const auto p=tiles[i].level<2 ? 1e9 : priority(tiles[i],camera);
            if(p>score) {score=p;best=i;}
        }
        if(best<0) break;
        if(int(tiles.size())+3>max_tiles) {out.saturated=true;break;}
        const auto t=tiles[best]; tiles.erase(tiles.begin()+best);
        for(int y=0;y<2;++y) for(int x=0;x<2;++x) tiles.push_back({t.face,t.level+1,t.x*2+x,t.y*2+y});
    }
    std::sort(tiles.begin(),tiles.end());
    std::map<Line,std::set<int>> lines;
    auto add=[&](Key a,Key b){auto l=line(a,b);int axis=std::get<0>(l);lines[l].insert(a[axis]);lines[l].insert(b[axis]);};
    for(auto t:tiles) for(int j=0;j<=grid;++j) for(int i=0;i<=grid;++i) {
        if(i<grid)add(node(t,i,j),node(t,i+1,j));
        if(j<grid)add(node(t,i,j),node(t,i,j+1));
    }
    struct UploadPoint { Vec world_cm; double quantum_cm=0; };
    std::map<Key,UploadPoint> upload;
    for(auto t:tiles) {
        Patch patch;patch.tile=t;
        const auto origin=surface(node(t,4,4));
        // Integer-metre origins on a 256 m lattice remain exact in native cm.
        // The modest origin offset still permits micrometre local precision.
        patch.origin_m={std::round(origin.x/256)*256,std::round(origin.y/256)*256,std::round(origin.z/256)*256};
        std::map<Key,std::uint32_t> ids;
        auto vertex=[&](Key k)->std::uint32_t {
            if(auto it=ids.find(k);it!=ids.end())return it->second;
            const auto d=direction(k); const auto s=sample(d);const auto p=d*(radius_m+s.height_m);
            const Vec delta=p-patch.origin_m;
            const auto cm=p*100;
            auto [shared,inserted]=upload.try_emplace(k,UploadPoint{cm});
            (void)inserted;
            const double bound=std::max({std::abs(delta.x),std::abs(delta.y),std::abs(delta.z)})*100+128;
            // A float has 24 significant binary digits. The margin covers the
            // later rounding; 2^-12 cm bounds global-double cancellation too.
            const double quantum=std::max(std::ldexp(1.0,-12),std::ldexp(1.0,std::ilogb(bound)-23));
            if(quantum>128)throw std::logic_error("upload extent exceeds exact origin lattice");
            shared->second.quantum_cm=std::max(shared->second.quantum_cm,quantum);
            const Vec local=delta;
            const auto id=static_cast<std::uint32_t>(patch.vertices.size());
            const auto tangent=unit(std::abs(d.z)<0.9?cross(d,{0,0,1}):cross(d,{0,1,0}));
            const auto bitangent=cross(d,tangent);
            const auto du=unit(d+tangent*(1.0/radius_m)),dv=unit(d+bitangent*(1.0/radius_m));
            const auto pu=du*(radius_m+sample(du).height_m),pv=dv*(radius_m+sample(dv).height_m);
            auto normal=unit(cross(pu-p,pv-p));if(dot(normal,d)<0)normal=normal*(-1);
            patch.vertices.push_back({local,normal,s.color,k}); ids[k]=id;return id;
        };
        auto edge=[&](Key a,Key b,std::vector<std::uint32_t>& ring) {
            const auto l=line(a,b);const int axis=std::get<0>(l);
            const auto& values=lines.at(l);std::vector<int> vals;
            for(auto it=values.lower_bound(std::min(a[axis],b[axis]));it!=values.end()&&*it<=std::max(a[axis],b[axis]);++it) vals.push_back(*it);
            if(a[axis]>b[axis])std::reverse(vals.begin(),vals.end());
            vals.pop_back();for(auto v:vals){auto k=a;k[axis]=v;ring.push_back(vertex(k));}
        };
        for(int j=0;j<grid;++j)for(int i=0;i<grid;++i) {
            const auto a=node(t,i,j),b=node(t,i+1,j),c=node(t,i+1,j+1),d=node(t,i,j+1);
            Key middle;for(int n=0;n<3;++n)middle[n]=(a[n]+c[n])/2;
            const auto mid=vertex(middle);std::vector<std::uint32_t> ring;
            edge(a,b,ring);edge(b,c,ring);edge(c,d,ring);edge(d,a,ring);
            for(std::size_t n=0;n<ring.size();++n) {
                auto x=ring[n],y=ring[(n+1)%ring.size()];
                // Explicit outward orientation, independent of face winding.
                if(dot(cross(patch.vertices[x].local_m-patch.vertices[mid].local_m,patch.vertices[y].local_m-patch.vertices[mid].local_m),patch.vertices[mid].normal)<0) std::swap(x,y);
                patch.indices.insert(patch.indices.end(),{mid,x,y});
            }
        }
        out.vertices+=patch.vertices.size();out.triangles+=patch.indices.size()/3;
        out.patches.push_back(std::move(patch));
    }
    // The coarsest incident upload decides a vertex's shared grid. Construct
    // each local float from the SAME snapped world cm, not independent deltas.
    for(auto& patch:out.patches)for(auto& vertex:patch.vertices){
        const auto& point=upload.at(vertex.cube_key);const double q=point.quantum_cm;
        const Vec world={std::round(point.world_cm.x/q)*q,std::round(point.world_cm.y/q)*q,std::round(point.world_cm.z/q)*q};
        const Vec local_cm=world-patch.origin_m*100;
        const Vec exact={double(float(local_cm.x)),double(float(local_cm.y)),double(float(local_cm.z))};
        if(exact.x!=local_cm.x||exact.y!=local_cm.y||exact.z!=local_cm.z)
            throw std::logic_error("shared upload position is not representable");
        vertex.local_m=exact*(1.0/100);
        out.max_upload_error_m=std::max(out.max_upload_error_m,length(world-point.world_cm)/100);
    }
    out.build_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    return out;
}
std::vector<int> reusable_patches(const Mesh& previous,const Mesh& next) {
    auto same_vec=[](Vec a,Vec b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
    std::map<Tile,int> prior;
    for(std::size_t i=0;i<previous.patches.size();++i)prior.emplace(previous.patches[i].tile,int(i));
    std::vector<int> result(next.patches.size(),-1);
    for(std::size_t i=0;i<next.patches.size();++i){
        auto it=prior.find(next.patches[i].tile);if(it==prior.end())continue;
        const auto& a=previous.patches[it->second];const auto& b=next.patches[i];
        if(!same_vec(a.origin_m,b.origin_m)||a.indices!=b.indices||a.vertices.size()!=b.vertices.size())continue;
        bool same=true;
        for(std::size_t v=0;v<a.vertices.size();++v){
            const auto& x=a.vertices[v];const auto& y=b.vertices[v];
            if(!same_vec(x.local_m,y.local_m)||!same_vec(x.normal,y.normal)||x.color!=y.color||x.cube_key!=y.cube_key){same=false;break;}
        }
        if(same)result[i]=it->second;
    }
    return result;
}

}
