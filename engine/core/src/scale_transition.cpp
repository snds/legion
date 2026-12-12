#include "planet/scale_globe.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
namespace planet::scale {
namespace {
Vec cross(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
struct Bounds {Vec lo,hi;};
bool finite(Vec p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
std::vector<Bounds> bounds(const Mesh& mesh){
    if(mesh.patches.size()>384)throw std::invalid_argument("transition mesh exceeds 384 patches");
    std::vector<Bounds> result;
    for(const auto& p:mesh.patches){
        if(p.vertices.empty()||p.vertices.size()>100000||p.indices.size()>600000||p.indices.size()%3||!finite(p.origin_m))throw std::invalid_argument("invalid transition patch");
        Bounds b{p.vertices[0].local_m,p.vertices[0].local_m};
        for(const auto& v:p.vertices){
            if(!finite(v.local_m))throw std::invalid_argument("nonfinite transition vertex");
            b.lo={std::min(b.lo.x,v.local_m.x),std::min(b.lo.y,v.local_m.y),std::min(b.lo.z,v.local_m.z)};
            b.hi={std::max(b.hi.x,v.local_m.x),std::max(b.hi.y,v.local_m.y),std::max(b.hi.z,v.local_m.z)};
        }
        for(auto i:p.indices)if(i>=p.vertices.size())throw std::invalid_argument("invalid transition index");
        result.push_back(b);
    }
    return result;
}
bool intersects(Bounds b,Vec o,Vec d,double limit){
    double low=0,high=limit;
    const double lo[3]={b.lo.x,b.lo.y,b.lo.z},hi[3]={b.hi.x,b.hi.y,b.hi.z},a[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z};
    for(int i=0;i<3;++i){
        if(std::abs(v[i])<1e-15){if(a[i]<lo[i]-1e-7||a[i]>hi[i]+1e-7)return false;continue;}
        double x=(lo[i]-1e-7-a[i])/v[i],y=(hi[i]+1e-7-a[i])/v[i];if(x>y)std::swap(x,y);
        low=std::max(low,x);high=std::min(high,y);if(low>high)return false;
    }
    return true;
}
SurfaceHit trace(const Mesh& mesh,const std::vector<Bounds>& boxes,Vec origin,Vec direction,double limit){
    SurfaceHit result;double closest=limit;
    for(std::size_t p=0;p<mesh.patches.size();++p){
        const auto& patch=mesh.patches[p];const Vec o=origin-patch.origin_m;
        if(!intersects(boxes[p],o,direction,closest))continue;
        for(std::size_t t=0;t<patch.indices.size();t+=3){
            const Vec a=patch.vertices[patch.indices[t]].local_m,b=patch.vertices[patch.indices[t+1]].local_m,c=patch.vertices[patch.indices[t+2]].local_m;
            const Vec e1=b-a,e2=c-a,q=cross(direction,e2);const double det=dot(e1,q);
            const double area=length(cross(e1,e2));if(area==0||std::abs(det)<=area*1e-14)continue;
            const Vec s=o-a;const double u=dot(s,q)/det;if(u< -1e-10||u>1+1e-10)continue;
            const Vec v=cross(s,e1);const double w=dot(direction,v)/det;if(w< -1e-10||u+w>1+1e-10)continue;
            const double distance=dot(e2,v)/det;if(distance<0||distance>closest)continue;
            closest=distance;result.hit=true;result.distance_m=distance;
            result.triangle_m={a+patch.origin_m,b+patch.origin_m,c+patch.origin_m};
        }
    }
    return result;
}
std::vector<Vec> validate_rays(Vec origin,const std::vector<Vec>& directions,double max_distance_m){
    if(!finite(origin)||std::max({std::abs(origin.x),std::abs(origin.y),std::abs(origin.z)})>1e9||directions.empty()||directions.size()>45||!std::isfinite(max_distance_m)||max_distance_m<=0||max_distance_m>1e9)throw std::invalid_argument("invalid transition rays");
    std::vector<Vec> unit_directions;for(auto d:directions){if(!finite(d)||length(d)<1e-12||length(d)>1e12)throw std::invalid_argument("invalid transition direction");unit_directions.push_back(unit(d));}
    return unit_directions;
}
}
std::vector<SurfaceHit> query_surface(const Mesh& mesh,Vec origin,const std::vector<Vec>& directions,double max_distance_m){
    const auto rays=validate_rays(origin,directions,max_distance_m);const auto boxes=bounds(mesh);
    std::vector<SurfaceHit> result;result.reserve(rays.size());
    for(auto d:rays)result.push_back(trace(mesh,boxes,origin,d,max_distance_m));
    return result;
}
std::vector<TransitionRay> probe_transition(const Mesh& previous,const Mesh& next,Vec origin,const std::vector<Vec>& directions,double max_distance_m){
    const auto unit_directions=validate_rays(origin,directions,max_distance_m);
    auto a=bounds(previous),b=bounds(next);std::vector<TransitionRay> result;
    for(auto d:unit_directions)result.push_back({trace(previous,a,origin,d,max_distance_m),trace(next,b,origin,d,max_distance_m)});
    return result;
}
}
