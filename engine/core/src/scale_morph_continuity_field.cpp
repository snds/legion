#include "planet/scale_morph_continuity_field.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
namespace planet::scale {
namespace {
constexpr auto none=std::numeric_limits<std::uint32_t>::max();
struct Triangle {Vec low{2e9,2e9,2e9},high{-2e9,-2e9,-2e9};double maximum{};};
struct Node : Triangle {std::uint32_t count{},first{},left=none,right=none;};
struct Cancelled {};
void cancel(std::stop_token stop){if(stop.stop_requested())throw Cancelled{};}
bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
void include(Triangle& t,Vec p){t.low={std::min(t.low.x,p.x),std::min(t.low.y,p.y),std::min(t.low.z,p.z)};t.high={std::max(t.high.x,p.x),std::max(t.high.y,p.y),std::max(t.high.z,p.z)};}
bool intersects(const Triangle& t,Vec camera,double radius){const Vec nearest{std::clamp(camera.x,t.low.x,t.high.x),std::clamp(camera.y,t.low.y,t.high.y),std::clamp(camera.z,t.low.z,t.high.z)};return length(nearest-camera)<=radius;}
std::uint32_t branch(std::vector<Node>& nodes,std::uint32_t first,std::uint32_t end,std::stop_token stop){
    cancel(stop);if(end-first==1)return first;
    auto mid=first+(end-first)/2,left=branch(nodes,first,mid,stop),right=branch(nodes,mid,end,stop);Node n;n.left=left;n.right=right;
    for(auto child:{left,right}){include(n,nodes[child].low);include(n,nodes[child].high);n.maximum=std::max(n.maximum,nodes[child].maximum);n.count+=nodes[child].count;}
    auto id=std::uint32_t(nodes.size());nodes.push_back(n);return id;
}
}
struct MorphContinuityField::Data {std::vector<Triangle> triangles;std::vector<Node> nodes;std::uint32_t root{};MorphUploadLimits limits;double color_error{};};
std::uint64_t MorphContinuityField::storage_bytes()const{return data_?sizeof(Data)+data_->triangles.capacity()*sizeof(Triangle)+data_->nodes.capacity()*sizeof(Node):0;}
std::uint32_t MorphContinuityField::node_count()const{return data_?std::uint32_t(data_->nodes.size()):0;}
namespace {
// Inputs have passed the full endpoint/color assessment. Repeat its arithmetic
// order exactly; common.before/after positions are witnesses, not substitutes.
template<class Target> std::shared_ptr<const MorphContinuityField::Data> prepare(const MorphCorrespondence& common,const MorphUpload& upload,const Target& target,bool starting,MorphUploadLimits limits,double color,std::stop_token stop){
    cancel(stop);auto data=std::make_shared<MorphContinuityField::Data>();data->limits=limits;data->color_error=color;
    data->triangles.reserve(common.triangles.size());data->nodes.reserve(2*((common.triangles.size()+31)/32)-1);
    std::vector<std::size_t> cursors(upload.patches.size());Node group;
    for(const auto& triangle:common.triangles){
        if((data->triangles.size()&255)==0)cancel(stop);
        const auto& patch=target.patches[starting?triangle.before_patch:triangle.after_patch];const auto target_id=starting?triangle.before_triangle:triangle.after_triangle;
        const auto& displayed=upload.patches[triangle.region];auto& cursor=cursors[triangle.region];Triangle bound;
        for(int k=0;k<3;++k){const auto& weights=starting?triangle.before_weights[k]:triangle.after_weights[k];Vec desired{};
            for(int j=0;j<3;++j)desired=desired+patch.vertices[patch.indices[target_id*3+j]].local_m*weights[j];desired=patch.origin_m+desired;
            const auto cm=displayed.local_cm[displayed.indices[cursor++]];const Vec actual=displayed.origin_m+Vec{double(cm[0])*.01,double(cm[1])*.01,double(cm[2])*.01};
            bound.maximum=std::max(bound.maximum,length(actual-desired));include(bound,actual);include(bound,desired);
        }
        if(!group.count)group.first=std::uint32_t(data->triangles.size());data->triangles.push_back(bound);include(group,bound.low);include(group,bound.high);group.maximum=std::max(group.maximum,bound.maximum);
        if(++group.count==32){data->nodes.push_back(group);group=Node{};}
    }
    if(group.count)data->nodes.push_back(group);data->root=branch(data->nodes,0,std::uint32_t(data->nodes.size()),stop);cancel(stop);return data;
}
}
MorphContinuityFieldBuild prepare_start_field(const MorphCorrespondence& common,const MorphUpload& upload,const MorphColorUpload& colors,const MorphSnapshot& source,const std::vector<MorphColorPatch>& source_colors,Vec camera,MorphUploadLimits limits,std::stop_token stop){
    MorphContinuityFieldBuild out;out.initial=assess_start(common,upload,colors,source,source_colors,camera,limits,stop);out.status=out.initial.status;out.message=out.initial.message;if(out.status!=MorphStatus::ready)return out;
    try{out.field.data_=prepare(common,upload,source,true,limits,out.initial.maximum_channel_error,stop);}catch(const Cancelled&){out.status=MorphStatus::cancelled;out.message="starting continuity field cancelled";}return out;
}
MorphContinuityFieldBuild prepare_retirement_field(const MorphCorrespondence& common,const MorphUpload& upload,const MorphColorUpload& colors,const Mesh& target,const std::vector<MorphColorPatch>& target_colors,Vec camera,MorphUploadLimits limits,std::stop_token stop){
    MorphContinuityFieldBuild out;out.initial=assess_retirement(common,upload,colors,target,target_colors,camera,limits,stop);out.status=out.initial.status;out.message=out.initial.message;if(out.status!=MorphStatus::ready)return out;
    try{out.field.data_=prepare(common,upload,target,false,limits,out.initial.maximum_channel_error,stop);}catch(const Cancelled&){out.status=MorphStatus::cancelled;out.message="retirement continuity field cancelled";}return out;
}
MorphContinuityQuery query_continuity_field(const MorphContinuityField& field,Vec camera){
    MorphContinuityQuery out;if(!field.data_||!finite(camera)||length(camera)>2e8){out.bound.message="valid continuity field and bounded finite camera required";return out;}
    const auto& data=*field.data_;const auto& root=data.nodes[data.root];auto& b=out.bound;b.maximum_displacement_m=root.maximum;b.maximum_channel_error=data.color_error;b.checked_triangles=root.count;
    std::array<std::uint32_t,32> stack{};std::uint32_t count=1;stack[0]=data.root;
    while(count){const auto& n=data.nodes[stack[--count]];++out.visited_nodes;if(!intersects(n,camera,data.limits.near_radius_m))continue;
        if(n.left==none){for(auto i=n.first;i<n.first+n.count;++i){++out.tested_triangles;const auto& t=data.triangles[i];if(intersects(t,camera,data.limits.near_radius_m)){++b.near_triangles;b.maximum_near_displacement_m=std::max(b.maximum_near_displacement_m,t.maximum);}}}
        else{stack[count++]=n.left;stack[count++]=n.right;}
    }
    b.status=MorphStatus::ready;b.message="prepared complete triangle-field continuity assessment";
    if(b.maximum_displacement_m>data.limits.global_error_m||b.maximum_near_displacement_m>data.limits.near_error_m){b.status=MorphStatus::upload_precision;b.message="current-view continuity exceeds stored precision limits";}
    else if(b.maximum_channel_error>.5+1e-9){b.status=MorphStatus::attribute_mismatch;b.message="continuity color exceeds half-byte limit";}
    return out;
}
}
