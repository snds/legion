#include "planet/scale_morph.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>


namespace planet::scale {
namespace {
bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
struct Failure {MorphStatus status;const char* message;};
void cancelled(std::stop_token stop){if(stop.stop_requested())throw Failure{MorphStatus::cancelled,"intermediate upload cancelled"};}
}
MorphUploadPlan prepare_upload(const MorphCorrespondence& common,MorphUploadLimits limits,std::stop_token stop){
    MorphUploadPlan out;
    try{
        cancelled(stop);auto reference=sample_correspondence(common,0,limits,stop);
        if(reference.status!=MorphStatus::ready){out.status=reference.status;out.message=reference.message;return out;}
        out.target_camera_m=common.target_camera_m;out.vertices.reserve(common.vertices.size());
        for(const auto& v:common.vertices){if((out.vertices.size()&255)==0)cancelled(stop);out.vertices.push_back({v.before_m,v.after_m});}
        out.storage_bytes=out.vertices.size()*sizeof(MorphUploadPlanVertex);std::uint64_t local_vertices=0,indices=0;
        for(auto& p:reference.patches){cancelled(stop);local_vertices+=p.canonical_vertices.size();indices+=p.indices.size();if(local_vertices>200000||indices>1200000)throw Failure{MorphStatus::capacity,"compiled upload storage exceeds bound"};
            out.storage_bytes+=sizeof(Vec)+(p.canonical_vertices.size()+p.indices.size())*sizeof(std::uint32_t);out.patches.push_back({p.origin_m,std::move(p.canonical_vertices),std::move(p.indices)});}
        cancelled(stop);out.status=MorphStatus::ready;out.message="compiled fixed upload topology; dynamic shared rounding preserved";
    }catch(const Failure& e){out.status=e.status;out.message=e.message;}
    if(out.status!=MorphStatus::ready){std::vector<MorphUploadPlanVertex>().swap(out.vertices);std::vector<MorphUploadPlanPatch>().swap(out.patches);out.storage_bytes=0;}return out;
}
MorphUpload sample_correspondence(const MorphUploadPlan& source,double alpha,MorphUploadLimits limits,std::stop_token stop){
    MorphUpload out;out.alpha=alpha;const auto start=std::chrono::steady_clock::now();
    try{
        cancelled(stop);
        if(source.status!=MorphStatus::ready||source.vertices.empty()||source.patches.empty()||source.vertices.size()>200000||source.patches.size()>768||!finite(source.target_camera_m)||!std::isfinite(alpha)||alpha<0||alpha>1||!std::isfinite(limits.global_error_m)||limits.global_error_m<=0||!std::isfinite(limits.near_error_m)||limits.near_error_m<=0||!std::isfinite(limits.near_radius_m)||limits.near_radius_m<=0)
            throw Failure{MorphStatus::invalid_input,"invalid intermediate upload input or limits"};
        std::vector<Vec> positions;positions.reserve(source.vertices.size());
        for(std::size_t i=0;i<source.vertices.size();++i){
            if((i&255)==0)cancelled(stop);const auto& v=source.vertices[i];
            if(!finite(v.before_m)||!finite(v.after_m)||length(v.before_m)>4e8||length(v.after_m)>4e8)throw Failure{MorphStatus::invalid_input,"invalid endpoint position"};
            positions.push_back(alpha==0?v.before_m:alpha==1?v.after_m:v.before_m+(v.after_m-v.before_m)*alpha);
        }
        out.patches.resize(source.patches.size());std::vector<double> quantum(source.vertices.size(),0);std::uint64_t local_vertices=0,indices=0;
        for(std::size_t region=0;region<source.patches.size();++region){
            cancelled(stop);const auto& s=source.patches[region];auto& p=out.patches[region];const auto o=s.origin_m;
            if(!finite(o)||length(o)>2e8||std::round(o.x/256)*256!=o.x||std::round(o.y/256)*256!=o.y||std::round(o.z/256)*256!=o.z)throw Failure{MorphStatus::invalid_input,"invalid compiled upload origin"};
            local_vertices+=s.canonical_vertices.size();indices+=s.indices.size();
            if(s.canonical_vertices.empty()||s.canonical_vertices.size()>100000||s.indices.empty()||s.indices.size()%3||s.indices.size()>600000||local_vertices>200000||indices>1200000)throw Failure{MorphStatus::capacity,"compiled upload exceeds storage bounds"};
            p.origin_m=o;p.canonical_vertices=s.canonical_vertices;p.indices=s.indices;std::vector<bool> used(p.canonical_vertices.size());
            for(auto index:p.indices){if(index>=used.size())throw Failure{MorphStatus::invalid_input,"invalid compiled upload triangle index"};used[index]=true;}
            if(!std::all_of(used.begin(),used.end(),[](bool b){return b;}))throw Failure{MorphStatus::invalid_input,"unused compiled upload vertex"};
            for(auto id:p.canonical_vertices){
                if(id>=positions.size())throw Failure{MorphStatus::invalid_input,"invalid compiled canonical vertex reference"};
                const Vec delta=positions[id]-p.origin_m;const double bound=std::max({std::abs(delta.x),std::abs(delta.y),std::abs(delta.z)})*100+128;
                const double q=std::max(std::ldexp(1.,-12),std::ldexp(1.,std::ilogb(bound)-23));
                if(q>128)throw Failure{MorphStatus::upload_precision,"intermediate extent exceeds origin lattice precision"};quantum[id]=std::max(quantum[id],q);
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
