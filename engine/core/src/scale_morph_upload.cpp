#include "planet/scale_morph.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <unordered_map>

namespace planet::scale {
namespace {
bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
struct Failure {MorphStatus status;const char* message;};
void cancelled(std::stop_token stop){if(stop.stop_requested())throw Failure{MorphStatus::cancelled,"intermediate upload cancelled"};}
}
MorphUpload sample_correspondence(const MorphCorrespondence& source,double alpha,MorphUploadLimits limits,std::stop_token stop){
    MorphUpload out;out.alpha=alpha;const auto start=std::chrono::steady_clock::now();
    try{
        cancelled(stop);
        if(source.status!=MorphStatus::ready||source.vertices.empty()||source.triangles.empty()||source.regions.empty()||source.vertices.size()>200000||source.triangles.size()>400000||source.regions.size()>768||!finite(source.target_camera_m)||!std::isfinite(alpha)||alpha<0||alpha>1||!std::isfinite(limits.global_error_m)||limits.global_error_m<=0||!std::isfinite(limits.near_error_m)||limits.near_error_m<=0||!std::isfinite(limits.near_radius_m)||limits.near_radius_m<=0)
            throw Failure{MorphStatus::invalid_input,"invalid intermediate upload input or limits"};
        std::vector<Vec> positions;positions.reserve(source.vertices.size());
        for(std::size_t i=0;i<source.vertices.size();++i){
            if((i&255)==0)cancelled(stop);const auto& v=source.vertices[i];
            if(!finite(v.before_m)||!finite(v.after_m)||length(v.before_m)>4e8||length(v.after_m)>4e8)throw Failure{MorphStatus::invalid_input,"invalid endpoint position"};
            positions.push_back(alpha==0?v.before_m:alpha==1?v.after_m:v.before_m+(v.after_m-v.before_m)*alpha);
        }
        out.patches.resize(source.regions.size());
        for(std::size_t p=0;p<source.regions.size();++p){const auto o=source.regions[p].origin_m;if(!finite(o)||length(o)>2e8)throw Failure{MorphStatus::invalid_input,"invalid region origin"};
            out.patches[p].origin_m={std::round(o.x/256)*256,std::round(o.y/256)*256,std::round(o.z/256)*256};}
        std::vector<double> quantum(source.vertices.size(),0);
        std::vector<std::unordered_map<std::uint32_t,std::uint32_t>> local(source.regions.size());
        for(std::size_t i=0;i<source.triangles.size();++i){
            if((i&255)==0)cancelled(stop);const auto& t=source.triangles[i];
            if(t.region>=out.patches.size())throw Failure{MorphStatus::invalid_input,"invalid region reference"};
            auto& p=out.patches[t.region];auto& ids=local[t.region];
            for(const auto id:t.vertices){
                if(id>=positions.size())throw Failure{MorphStatus::invalid_input,"invalid canonical vertex reference"};
                auto it=ids.find(id);
                if(it==ids.end()){
                    if(p.canonical_vertices.size()==100000)throw Failure{MorphStatus::capacity,"per-region vertex budget exceeded"};
                    const auto index=static_cast<std::uint32_t>(p.canonical_vertices.size());it=ids.emplace(id,index).first;p.canonical_vertices.push_back(id);
                    const Vec delta=positions[id]-p.origin_m;const double bound=std::max({std::abs(delta.x),std::abs(delta.y),std::abs(delta.z)})*100+128;
                    const double q=std::max(std::ldexp(1.,-12),std::ldexp(1.,std::ilogb(bound)-23));
                    if(q>128)throw Failure{MorphStatus::upload_precision,"intermediate extent exceeds origin lattice precision"};
                    quantum[id]=std::max(quantum[id],q);
                }
                if(p.indices.size()==600000)throw Failure{MorphStatus::capacity,"per-region index budget exceeded"};
                p.indices.push_back(it->second);
            }
        }
        std::vector<Vec> world_cm;world_cm.reserve(positions.size());
        for(std::size_t i=0;i<positions.size();++i){
            if((i&255)==0)cancelled(stop);const auto q=quantum[i];if(q==0)throw Failure{MorphStatus::invalid_input,"unused canonical vertex"};
            const auto cm=positions[i]*100;const Vec rounded{std::round(cm.x/q)*q,std::round(cm.y/q)*q,std::round(cm.z/q)*q};world_cm.push_back(rounded);
            const double error=length(rounded*(1./100)-positions[i]);out.maximum_error_m=std::max(out.maximum_error_m,error);
            if(error>limits.global_error_m)throw Failure{MorphStatus::upload_precision,"global upload error budget exceeded"};
            if(length(positions[i]-source.target_camera_m)<=limits.near_radius_m){++out.near_vertices;out.maximum_near_error_m=std::max(out.maximum_near_error_m,error);if(error>limits.near_error_m)throw Failure{MorphStatus::upload_precision,"near-camera upload error budget exceeded"};}
        }
        for(auto& p:out.patches){
            cancelled(stop);if(p.indices.empty())throw Failure{MorphStatus::invalid_input,"unused intermediate region"};p.local_cm.reserve(p.canonical_vertices.size());
            for(auto id:p.canonical_vertices){const auto delta=world_cm[id]-p.origin_m*100;const std::array<float,3> f{float(delta.x),float(delta.y),float(delta.z)};
                if(double(f[0])!=delta.x||double(f[1])!=delta.y||double(f[2])!=delta.z)throw Failure{MorphStatus::upload_precision,"shared upload position is not exactly representable"};
                p.local_cm.push_back(f);}
            for(std::size_t i=0;i<p.indices.size();i+=3){
                const auto a=world_cm[p.canonical_vertices[p.indices[i]]],b=world_cm[p.canonical_vertices[p.indices[i+1]]],c=world_cm[p.canonical_vertices[p.indices[i+2]]];
                const auto u=b-a,v=c-a;const Vec n{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
                if(dot(n,a+b+c)<=0)throw Failure{MorphStatus::invalid_geometry,"intermediate triangle degenerates or faces inward after upload"};
            }
        }
        cancelled(stop);out.status=MorphStatus::ready;out.message="shared float uploads within declared precision budgets";
    }catch(const Failure& e){out.status=e.status;out.message=e.message;}
    if(out.status!=MorphStatus::ready)std::vector<MorphUploadPatch>().swap(out.patches);
    out.build_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();return out;
}
}
