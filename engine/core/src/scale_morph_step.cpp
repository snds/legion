#include "planet/scale_morph.hpp"
#include <algorithm>
#include <cmath>
namespace planet::scale {
namespace {
struct Failure {MorphStatus status;const char* message;};
bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
Vec local(const std::array<float,3>& v){return {double(v[0])*.01,double(v[1])*.01,double(v[2])*.01};}
void cancel(std::stop_token stop){if(stop.stop_requested())throw Failure{MorphStatus::cancelled,"surface-step measurement cancelled"};}
}
MorphStep measure_step(const MorphUpload& before,const MorphUpload& after,Vec camera,std::stop_token stop){
    MorphStep out;
    try{
        cancel(stop);
        if(before.status!=MorphStatus::ready||after.status!=MorphStatus::ready||!finite(camera)||length(camera)>2e8||before.patches.empty()||before.patches.size()>768||before.patches.size()!=after.patches.size())throw Failure{MorphStatus::invalid_input,"step requires bounded matching uploaded surfaces and camera"};
        std::uint64_t vertices=0,indices=0;
        for(std::size_t i=0;i<before.patches.size();++i){
            cancel(stop);const auto& a=before.patches[i];const auto& b=after.patches[i];vertices+=a.local_cm.size();indices+=a.indices.size();
            if(a.origin_m.x!=b.origin_m.x||a.origin_m.y!=b.origin_m.y||a.origin_m.z!=b.origin_m.z||!finite(a.origin_m)||length(a.origin_m)>2e8||a.local_cm.empty()||a.local_cm.size()>100000||a.local_cm.size()!=b.local_cm.size()||a.canonical_vertices.size()!=a.local_cm.size()||a.canonical_vertices!=b.canonical_vertices||a.indices.empty()||a.indices.size()%3||a.indices.size()>600000||a.indices!=b.indices||vertices>200000||indices>1200000)throw Failure{MorphStatus::invalid_input,"step topology, origin or size mismatch"};
            for(std::size_t j=0;j<a.local_cm.size();++j){if((j&255)==0)cancel(stop);const auto x=a.origin_m+local(a.local_cm[j]),y=b.origin_m+local(b.local_cm[j]);if(a.canonical_vertices[j]>=200000||!finite(x)||!finite(y)||length(x)>2e8||length(y)>2e8)throw Failure{MorphStatus::invalid_input,"invalid step position or vertex identity"};}
            std::vector<bool> used(a.local_cm.size());
            for(std::size_t j=0;j<a.indices.size();j+=3){
                if((j&255)==0)cancel(stop);Vec low{2e9,2e9,2e9},high{-2e9,-2e9,-2e9};double displacement=0;
                for(int k=0;k<3;++k){const auto id=a.indices[j+k];if(id>=a.local_cm.size())throw Failure{MorphStatus::invalid_input,"step index out of range"};used[id]=true;
                    const auto x=local(a.local_cm[id]),y=local(b.local_cm[id]);const auto u=a.local_cm[id],v=b.local_cm[id];const Vec delta{(double(v[0])-u[0])*.01,(double(v[1])-u[1])*.01,(double(v[2])-u[2])*.01};displacement=std::max(displacement,length(delta));
                    for(const Vec p:{a.origin_m+x,b.origin_m+y}){low={std::min(low.x,p.x),std::min(low.y,p.y),std::min(low.z,p.z)};high={std::max(high.x,p.x),std::max(high.y,p.y),std::max(high.z,p.z)};}}
                ++out.checked_triangles;out.maximum_displacement_m=std::max(out.maximum_displacement_m,displacement);
                const Vec nearest{std::clamp(camera.x,low.x,high.x),std::clamp(camera.y,low.y,high.y),std::clamp(camera.z,low.z,high.z)};
                if(length(nearest-camera)<=1000){++out.near_triangles;out.maximum_near_displacement_m=std::max(out.maximum_near_displacement_m,displacement);}
            }
            if(std::find(used.begin(),used.end(),false)!=used.end())throw Failure{MorphStatus::invalid_input,"unused step vertex"};
        }
        cancel(stop);out.status=MorphStatus::ready;out.message="measured affine triangle-field step; no visual or pixel-error acceptance";
    }catch(const Failure& failure){out={};out.status=failure.status;out.message=failure.message;}
    return out;
}
}
