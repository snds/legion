#include "planet/scale_morph.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace planet::scale {
namespace {
struct Failure {MorphStatus status;const char* message;};
using Color=std::array<double,4>;
void cancel(std::stop_token stop){if(stop.stop_requested())throw Failure{MorphStatus::cancelled,"color interpolation cancelled"};}
void validate(const std::vector<MorphColorPatch>& patches,std::size_t maximum){
    if(patches.empty()||patches.size()>maximum)throw Failure{MorphStatus::invalid_input,"invalid endpoint color patch count"};
    std::size_t vertices=0,indices=0;
    for(const auto& p:patches){
        vertices+=p.colors.size();indices+=p.indices.size();
        if(p.colors.empty()||p.colors.size()>100000||p.indices.empty()||p.indices.size()%3||p.indices.size()>600000||vertices>200000||indices>1200000)
            throw Failure{MorphStatus::capacity,"endpoint color input exceeds geometry limits"};
        for(auto i:p.indices)if(i>=p.colors.size())throw Failure{MorphStatus::invalid_input,"invalid endpoint color index"};
    }
}
Color endpoint(const std::vector<MorphColorPatch>& patches,std::uint32_t patch,std::uint32_t triangle,const std::array<double,3>& weights){
    if(patch>=patches.size()||triangle>=patches[patch].indices.size()/3)throw Failure{MorphStatus::invalid_input,"invalid color witness triangle"};
    if(!std::all_of(weights.begin(),weights.end(),[](double w){return std::isfinite(w)&&w>=0&&w<=1;})||std::abs(std::accumulate(weights.begin(),weights.end(),0.)-1)>1e-12)
        throw Failure{MorphStatus::invalid_input,"invalid color witness weights"};
    const auto& p=patches[patch];Color out{};
    for(int k=0;k<3;++k)for(int channel=0;channel<4;++channel)out[channel]+=weights[k]*p.colors[p.indices[triangle*3+k]][channel];
    return out;
}
}
MorphColorUpload sample_colors(const std::vector<MorphColorPatch>& before,const std::vector<MorphColorPatch>& after,const MorphCorrespondence& common,const MorphUpload& upload,std::stop_token stop){
    MorphColorUpload out;
    try{
        cancel(stop);validate(before,768);validate(after,384);
        if(common.status!=MorphStatus::ready||upload.status!=MorphStatus::ready||!std::isfinite(upload.alpha)||upload.alpha<0||upload.alpha>1||common.vertices.empty()||common.vertices.size()>200000||common.triangles.empty()||common.triangles.size()>400000||upload.patches.empty()||upload.patches.size()>768||upload.patches.size()!=common.regions.size())
            throw Failure{MorphStatus::invalid_input,"invalid color correspondence or upload"};
        std::vector<std::vector<Color>> desired(upload.patches.size());std::vector<std::vector<bool>> used(upload.patches.size());std::vector<std::size_t> cursors(upload.patches.size());
        std::size_t total_vertices=0,total_indices=0;
        for(std::size_t i=0;i<upload.patches.size();++i){cancel(stop);const auto& p=upload.patches[i];total_vertices+=p.local_cm.size();total_indices+=p.indices.size();
            if(p.local_cm.empty()||p.local_cm.size()!=p.canonical_vertices.size()||p.local_cm.size()>100000||p.indices.empty()||p.indices.size()%3||p.indices.size()>600000||total_vertices>1200000||total_indices>1200000)
                throw Failure{MorphStatus::capacity,"invalid color upload storage"};
            desired[i].resize(p.local_cm.size());used[i].resize(p.local_cm.size());
        }
        for(std::size_t i=0;i<common.triangles.size();++i){
            if((i&255)==0)cancel(stop);const auto& t=common.triangles[i];
            if(t.region>=upload.patches.size())throw Failure{MorphStatus::invalid_input,"invalid color upload region"};
            const auto& p=upload.patches[t.region];auto& cursor=cursors[t.region];
            if(cursor+3>p.indices.size())throw Failure{MorphStatus::attribute_mismatch,"missing color upload triangle"};
            for(int k=0;k<3;++k){
                const auto local=p.indices[cursor++];if(local>=p.canonical_vertices.size()||t.vertices[k]>=common.vertices.size()||p.canonical_vertices[local]!=t.vertices[k])throw Failure{MorphStatus::attribute_mismatch,"color upload topology differs"};
                const auto a=endpoint(before,t.before_patch,t.before_triangle,t.before_weights[k]),b=endpoint(after,t.after_patch,t.after_triangle,t.after_weights[k]);Color color{};
                for(int c=0;c<4;++c)color[c]=a[c]+(b[c]-a[c])*upload.alpha;
                if(used[t.region][local]){for(int c=0;c<4;++c)if(std::abs(desired[t.region][local][c]-color[c])>1e-9)throw Failure{MorphStatus::attribute_mismatch,"region-local color witnesses disagree"};}
                else{used[t.region][local]=true;desired[t.region][local]=color;}
            }
        }
        out.patches.resize(upload.patches.size());
        for(std::size_t i=0;i<upload.patches.size();++i){cancel(stop);
            if(cursors[i]!=upload.patches[i].indices.size()||!std::all_of(used[i].begin(),used[i].end(),[](bool v){return v;}))throw Failure{MorphStatus::attribute_mismatch,"color upload has unused vertices or triangles"};
            auto& colors=out.patches[i];colors.reserve(desired[i].size());
            for(auto color:desired[i]){std::array<std::uint8_t,4> rounded{};for(int c=0;c<4;++c){
                rounded[c]=static_cast<std::uint8_t>(std::clamp(std::floor(color[c]+.5),0.,255.));out.maximum_channel_error=std::max(out.maximum_channel_error,std::abs(double(rounded[c])-color[c]));}
                colors.push_back(rounded);}
        }
        if(out.maximum_channel_error>.5+1e-9)throw Failure{MorphStatus::attribute_mismatch,"color rounding exceeds half a channel unit"};
        cancel(stop);out.status=MorphStatus::ready;out.message="displayed endpoint color fields preserved within half-byte rounding";
    }catch(const Failure& failure){out.status=failure.status;out.message=failure.message;}
    if(out.status!=MorphStatus::ready)std::vector<std::vector<std::array<std::uint8_t,4>>>().swap(out.patches);
    return out;
}
MorphColorPlan prepare_colors(const std::vector<MorphColorPatch>& before,const std::vector<MorphColorPatch>& after,const MorphCorrespondence& common,const MorphUpload& upload,std::stop_token stop){
    MorphColorPlan out;
    try{
        cancel(stop);validate(before,768);validate(after,384);
        if(common.status!=MorphStatus::ready||upload.status!=MorphStatus::ready||!std::isfinite(upload.alpha)||upload.alpha<0||upload.alpha>1||common.vertices.empty()||common.vertices.size()>200000||common.triangles.empty()||common.triangles.size()>400000||upload.patches.empty()||upload.patches.size()>768||upload.patches.size()!=common.regions.size())throw Failure{MorphStatus::invalid_input,"invalid color plan source"};
        std::vector<std::vector<bool>> used(upload.patches.size());std::vector<std::size_t> cursors(upload.patches.size());out.patches.resize(upload.patches.size());std::size_t vertices=0,indices=0;
        for(std::size_t i=0;i<upload.patches.size();++i){cancel(stop);const auto& p=upload.patches[i];vertices+=p.local_cm.size();indices+=p.indices.size();
            if(p.local_cm.empty()||p.local_cm.size()!=p.canonical_vertices.size()||p.local_cm.size()>100000||p.indices.empty()||p.indices.size()%3||p.indices.size()>600000||vertices>200000||indices>1200000)throw Failure{MorphStatus::capacity,"color plan storage exceeds bound"};
            auto& c=out.patches[i];c.before.resize(p.local_cm.size());c.after.resize(p.local_cm.size());c.indices=p.indices;c.canonical_vertices=p.canonical_vertices;used[i].resize(p.local_cm.size());out.storage_bytes+=p.local_cm.size()*(2*sizeof(Color)+sizeof(std::uint32_t))+p.indices.size()*sizeof(std::uint32_t);
        }
        for(std::size_t i=0;i<common.triangles.size();++i){if((i&255)==0)cancel(stop);const auto& t=common.triangles[i];if(t.region>=upload.patches.size())throw Failure{MorphStatus::invalid_input,"invalid color plan region"};
            const auto& p=upload.patches[t.region];auto& c=out.patches[t.region];auto& cursor=cursors[t.region];if(cursor+3>p.indices.size())throw Failure{MorphStatus::attribute_mismatch,"color plan triangle missing"};
            for(int k=0;k<3;++k){const auto local=p.indices[cursor++];if(local>=p.canonical_vertices.size()||t.vertices[k]>=common.vertices.size()||p.canonical_vertices[local]!=t.vertices[k])throw Failure{MorphStatus::attribute_mismatch,"color plan topology differs"};
                const auto a=endpoint(before,t.before_patch,t.before_triangle,t.before_weights[k]),b=endpoint(after,t.after_patch,t.after_triangle,t.after_weights[k]);
                if(used[t.region][local]){for(int channel=0;channel<4;++channel)if(std::abs(c.before[local][channel]-a[channel])>1e-9||std::abs(c.after[local][channel]-b[channel])>1e-9)throw Failure{MorphStatus::attribute_mismatch,"color plan endpoint fields disagree"};}
                else{used[t.region][local]=true;c.before[local]=a;c.after[local]=b;}
            }
        }
        for(std::size_t i=0;i<out.patches.size();++i)if(cursors[i]!=out.patches[i].indices.size()||!std::all_of(used[i].begin(),used[i].end(),[](bool v){return v;}))throw Failure{MorphStatus::attribute_mismatch,"unused color plan vertices or triangles"};
        cancel(stop);out.status=MorphStatus::ready;out.message="compiled displayed endpoint color fields for one topology";
    }catch(const Failure& e){out.status=e.status;out.message=e.message;}
    if(out.status!=MorphStatus::ready){std::vector<MorphColorPlanPatch>().swap(out.patches);out.storage_bytes=0;}return out;
}
MorphColorUpload sample_colors(const MorphColorPlan& plan,const MorphUpload& upload,std::stop_token stop){
    MorphColorUpload out;
    try{
        cancel(stop);if(plan.status!=MorphStatus::ready||upload.status!=MorphStatus::ready||!std::isfinite(upload.alpha)||upload.alpha<0||upload.alpha>1||plan.patches.empty()||plan.patches.size()>768||plan.patches.size()!=upload.patches.size())throw Failure{MorphStatus::invalid_input,"invalid compiled color sample"};
        std::size_t vertices=0,indices=0;out.patches.resize(plan.patches.size());
        for(std::size_t i=0;i<plan.patches.size();++i){cancel(stop);const auto& p=plan.patches[i];const auto& u=upload.patches[i];vertices+=p.before.size();indices+=p.indices.size();
            if(p.before.empty()||p.before.size()>100000||p.before.size()!=p.after.size()||p.before.size()!=u.local_cm.size()||p.before.size()!=p.canonical_vertices.size()||p.indices.empty()||p.indices.size()%3||p.indices.size()>600000||vertices>200000||indices>1200000)throw Failure{MorphStatus::capacity,"invalid compiled color storage"};
            for(auto index:p.indices)if(index>=p.before.size())throw Failure{MorphStatus::invalid_input,"invalid compiled color index"};
            if(p.indices!=u.indices||p.canonical_vertices!=u.canonical_vertices)throw Failure{MorphStatus::attribute_mismatch,"compiled color topology changed"};
            auto& result=out.patches[i];result.reserve(p.before.size());
            for(std::size_t j=0;j<p.before.size();++j){if((j&255)==0)cancel(stop);std::array<std::uint8_t,4> rounded{};
                for(int channel=0;channel<4;++channel){const double a=p.before[j][channel],b=p.after[j][channel];if(!std::isfinite(a)||!std::isfinite(b)||a< -1e-9||b< -1e-9||a>255+1e-9||b>255+1e-9)throw Failure{MorphStatus::invalid_input,"invalid compiled endpoint color"};
                    const double desired=a+(b-a)*upload.alpha;rounded[channel]=static_cast<std::uint8_t>(std::clamp(std::floor(desired+.5),0.,255.));out.maximum_channel_error=std::max(out.maximum_channel_error,std::abs(double(rounded[channel])-desired));}
                result.push_back(rounded);
            }
        }
        if(out.maximum_channel_error>.5+1e-9)throw Failure{MorphStatus::attribute_mismatch,"compiled color rounding exceeds half-byte budget"};
        cancel(stop);out.status=MorphStatus::ready;out.message="sampled compiled displayed color fields";
    }catch(const Failure& e){out.status=e.status;out.message=e.message;}
    if(out.status!=MorphStatus::ready)std::vector<std::vector<std::array<std::uint8_t,4>>>().swap(out.patches);return out;
}

}
