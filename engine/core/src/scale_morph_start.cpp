#include "planet/scale_morph.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
namespace planet::scale {
namespace {
struct Failure {MorphStatus status;const char* message;};
bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
void cancel(std::stop_token stop){if(stop.stop_requested())throw Failure{MorphStatus::cancelled,"starting-surface assessment cancelled"};}
}
MorphContinuity assess_start(const MorphCorrespondence& common,const MorphUpload& upload,const MorphColorUpload& colors,const MorphSnapshot& target,const std::vector<MorphColorPatch>& target_colors,Vec camera,MorphUploadLimits limits,std::stop_token stop){
    MorphContinuity out;
    try{
        cancel(stop);
        if(upload.alpha!=0||target.status!=MorphStatus::ready||colors.status!=MorphStatus::ready||!finite(camera)||length(camera)>2e8||target.patches.empty()||target.patches.size()>768||target_colors.size()!=target.patches.size()||colors.patches.size()!=upload.patches.size()||!std::isfinite(limits.global_error_m)||limits.global_error_m<=0||limits.global_error_m>.15||!std::isfinite(limits.near_error_m)||limits.near_error_m<=0||limits.near_error_m>.005||!std::isfinite(limits.near_radius_m)||limits.near_radius_m<1000)
            throw Failure{MorphStatus::invalid_input,"starting-surface requires a captured source and bounded precision limits"};
        const auto snapshot=capture_snapshot(common,upload,stop);if(snapshot.status!=MorphStatus::ready)throw Failure{snapshot.status,"starting-surface snapshot is invalid"};
        std::uint64_t target_vertices=0,target_indices=0;
        for(std::size_t i=0;i<target.patches.size();++i){cancel(stop);const auto& p=target.patches[i];const auto& c=target_colors[i];target_vertices+=p.vertices.size();target_indices+=p.indices.size();
            if(!finite(p.origin_m)||length(p.origin_m)>2e8||p.vertices.empty()||p.vertices.size()>100000||p.indices.empty()||p.indices.size()%3||p.indices.size()>600000||target_vertices>200000||target_indices>1200000||c.colors.size()!=p.vertices.size()||c.indices!=p.indices)throw Failure{MorphStatus::invalid_input,"starting-surface target geometry/color mismatch"};
            for(auto id:p.indices)if(id>=p.vertices.size())throw Failure{MorphStatus::invalid_input,"invalid starting-surface target index"};
        }
        for(std::size_t i=0;i<snapshot.patches.size();++i)if(colors.patches[i].size()!=snapshot.patches[i].vertices.size())throw Failure{MorphStatus::invalid_input,"starting-surface displayed color count differs"};
        std::vector<std::size_t> cursors(snapshot.patches.size());
        for(const auto& triangle:common.triangles){
            if((out.checked_triangles&255)==0)cancel(stop);
            if(triangle.before_patch>=target.patches.size())throw Failure{MorphStatus::invalid_input,"starting-surface witness patch unavailable"};
            const auto& target_patch=target.patches[triangle.before_patch];const auto& target_color=target_colors[triangle.before_patch];
            if(triangle.before_triangle>=target_patch.indices.size()/3)throw Failure{MorphStatus::invalid_input,"starting-surface witness triangle unavailable"};
            const auto& displayed=snapshot.patches[triangle.region];auto& cursor=cursors[triangle.region];
            double displacement=0;Vec low{2e9,2e9,2e9},high{-2e9,-2e9,-2e9};
            for(int k=0;k<3;++k){
                const auto& w=triangle.before_weights[k];if(!std::all_of(w.begin(),w.end(),[](double x){return std::isfinite(x)&&x>=0&&x<=1;})||std::abs(std::accumulate(w.begin(),w.end(),0.)-1)>1e-12)throw Failure{MorphStatus::invalid_input,"invalid starting-surface target witness"};
                Vec desired{};std::array<double,4> desired_color{};
                for(int j=0;j<3;++j){const auto id=target_patch.indices[triangle.before_triangle*3+j];const auto v=target_patch.vertices[id].local_m;if(!finite(v)||length(v)>2e8)throw Failure{MorphStatus::invalid_input,"invalid starting-surface target position"};desired=desired+v*w[j];for(int channel=0;channel<4;++channel)desired_color[channel]+=target_color.colors[id][channel]*w[j];}
                desired=target_patch.origin_m+desired;
                if(!finite(common.vertices[triangle.vertices[k]].before_m)||length(desired-common.vertices[triangle.vertices[k]].before_m)>1e-7)throw Failure{MorphStatus::endpoint_mismatch,"starting-surface target differs from correspondence"};
                const auto local=displayed.indices[cursor++];const Vec actual=displayed.origin_m+displayed.vertices[local].local_m;displacement=std::max(displacement,length(actual-desired));
                for(const Vec p:{actual,desired}){low={std::min(low.x,p.x),std::min(low.y,p.y),std::min(low.z,p.z)};high={std::max(high.x,p.x),std::max(high.y,p.y),std::max(high.z,p.z)};}
                for(int channel=0;channel<4;++channel)out.maximum_channel_error=std::max(out.maximum_channel_error,std::abs(double(colors.patches[triangle.region][local][channel])-desired_color[channel]));
            }
            ++out.checked_triangles;out.maximum_displacement_m=std::max(out.maximum_displacement_m,displacement);
            const Vec nearest{std::clamp(camera.x,low.x,high.x),std::clamp(camera.y,low.y,high.y),std::clamp(camera.z,low.z,high.z)};
            if(length(nearest-camera)<=limits.near_radius_m){++out.near_triangles;out.maximum_near_displacement_m=std::max(out.maximum_near_displacement_m,displacement);}
        }
        cancel(stop);
        if(out.maximum_displacement_m>limits.global_error_m||out.maximum_near_displacement_m>limits.near_error_m)throw Failure{MorphStatus::upload_precision,"starting-surface displacement exceeds triangle-field precision budget"};
        if(out.maximum_channel_error>.5+1e-9)throw Failure{MorphStatus::attribute_mismatch,"starting-surface color field exceeds half-byte budget"};
        out.status=MorphStatus::ready;out.message="candidate starts within measured source affine-field budgets";
    }catch(const Failure& e){out.status=e.status;out.message=e.message;}
    return out;
}
}
