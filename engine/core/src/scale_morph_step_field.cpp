#include "planet/scale_morph_step_field.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace planet::scale {
namespace {
constexpr std::uint32_t none=std::numeric_limits<std::uint32_t>::max();
struct TriangleBound {Vec low{2e9,2e9,2e9},high{-2e9,-2e9,-2e9};double maximum{};};
struct Node {
    Vec low{2e9,2e9,2e9},high{-2e9,-2e9,-2e9};
    double maximum{};
    std::uint32_t triangles{},left=none,right=none,first{};
};
struct Failure {MorphStatus status;const char* message;};
bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
Vec local(const std::array<float,3>& v){return {double(v[0])*.01,double(v[1])*.01,double(v[2])*.01};}
void cancel(std::stop_token stop){if(stop.stop_requested())throw Failure{MorphStatus::cancelled,"step field preparation cancelled"};}
template<class Bound> void include(Bound& n,Vec p){n.low={std::min(n.low.x,p.x),std::min(n.low.y,p.y),std::min(n.low.z,p.z)};n.high={std::max(n.high.x,p.x),std::max(n.high.y,p.y),std::max(n.high.z,p.z)};}
std::uint32_t branch(std::vector<Node>& nodes,std::uint32_t first,std::uint32_t end,std::stop_token stop){
    cancel(stop);if(end-first==1)return first;
    const auto middle=first+(end-first)/2,left=branch(nodes,first,middle,stop),right=branch(nodes,middle,end,stop);
    Node parent;parent.left=left;parent.right=right;
    for(auto child:{left,right}){include(parent,nodes[child].low);include(parent,nodes[child].high);parent.maximum=std::max(parent.maximum,nodes[child].maximum);parent.triangles+=nodes[child].triangles;}
    const auto id=std::uint32_t(nodes.size());nodes.push_back(parent);return id;
}
}
struct MorphStepField::Data {std::vector<Node> nodes;std::vector<TriangleBound> triangles;std::uint32_t root{};};
std::uint64_t MorphStepField::storage_bytes()const{return data_?sizeof(Data)+data_->nodes.capacity()*sizeof(Node)+data_->triangles.capacity()*sizeof(TriangleBound):0;}
std::uint32_t MorphStepField::node_count()const{return data_?std::uint32_t(data_->nodes.size()):0;}
MorphStepFieldBuild prepare_step_field(const MorphUpload& before,const MorphUpload& after,std::stop_token stop){
    MorphStepFieldBuild out;
    try{
        cancel(stop);
        if(before.status!=MorphStatus::ready||after.status!=MorphStatus::ready||before.patches.empty()||before.patches.size()>768||before.patches.size()!=after.patches.size())throw Failure{MorphStatus::invalid_input,"step field requires bounded matching uploads"};
        std::uint64_t vertices=0,indices=0,leaves=0;
        for(std::size_t i=0;i<before.patches.size();++i){
            cancel(stop);const auto& a=before.patches[i];const auto& b=after.patches[i];vertices+=a.local_cm.size();indices+=a.indices.size();leaves+=(a.indices.size()/3+31)/32;
            if(a.origin_m.x!=b.origin_m.x||a.origin_m.y!=b.origin_m.y||a.origin_m.z!=b.origin_m.z||!finite(a.origin_m)||length(a.origin_m)>2e8||a.local_cm.empty()||a.local_cm.size()>100000||a.local_cm.size()!=b.local_cm.size()||a.canonical_vertices.size()!=a.local_cm.size()||a.canonical_vertices!=b.canonical_vertices||a.indices.empty()||a.indices.size()%3||a.indices.size()>600000||a.indices!=b.indices||vertices>200000||indices>1200000)throw Failure{MorphStatus::invalid_input,"step field topology, origin or size mismatch"};
            for(std::size_t j=0;j<a.local_cm.size();++j){if((j&255)==0)cancel(stop);const auto x=a.origin_m+local(a.local_cm[j]),y=b.origin_m+local(b.local_cm[j]);if(a.canonical_vertices[j]>=200000||!finite(x)||!finite(y)||length(x)>2e8||length(y)>2e8)throw Failure{MorphStatus::invalid_input,"invalid step field position or identity"};}
        }
        auto data=std::make_shared<MorphStepField::Data>();
        data->nodes.reserve(2*leaves-1);data->triangles.reserve(indices/3);Node leaf;
        for(std::size_t i=0;i<before.patches.size();++i){
            const auto& a=before.patches[i];const auto& b=after.patches[i];std::vector<bool> used(a.local_cm.size());
            for(std::size_t j=0;j<a.indices.size();j+=3){
                if((j&255)==0)cancel(stop);TriangleBound triangle;
                for(int k=0;k<3;++k){const auto id=a.indices[j+k];if(id>=a.local_cm.size())throw Failure{MorphStatus::invalid_input,"step field index out of range"};used[id]=true;
                    const auto u=a.local_cm[id],v=b.local_cm[id];const Vec delta{(double(v[0])-u[0])*.01,(double(v[1])-u[1])*.01,(double(v[2])-u[2])*.01};
                    triangle.maximum=std::max(triangle.maximum,length(delta));include(triangle,a.origin_m+local(u));include(triangle,b.origin_m+local(v));
                }
                if(!leaf.triangles)leaf.first=std::uint32_t(data->triangles.size());data->triangles.push_back(triangle);
                leaf.maximum=std::max(leaf.maximum,triangle.maximum);include(leaf,triangle.low);include(leaf,triangle.high);
                if(++leaf.triangles==32){data->nodes.push_back(leaf);leaf=Node{};}
            }
            if(std::find(used.begin(),used.end(),false)!=used.end())throw Failure{MorphStatus::invalid_input,"unused step field vertex"};
            if(leaf.triangles){data->nodes.push_back(leaf);leaf=Node{};}
        }
        if(leaf.triangles)data->nodes.push_back(leaf);
        data->root=branch(data->nodes,0,std::uint32_t(data->nodes.size()),stop);cancel(stop);
        out.field.data_=std::move(data);out.status=MorphStatus::ready;out.message="prepared immutable conservative grouped triangle bounds";
    }catch(const Failure& f){out={};out.status=f.status;out.message=f.message;}
    return out;
}
MorphStepQuery query_step_field(const MorphStepField& field,Vec camera){
    MorphStepQuery out;
    if(!field.data_||!finite(camera)||length(camera)>2e8){out.bound.message="valid step field and bounded finite camera required";return out;}
    const auto& data=*field.data_;const auto& root=data.nodes[data.root];out.bound.maximum_displacement_m=root.maximum;out.bound.checked_triangles=root.triangles;
    // Balanced tree depth is <=15 under the fixed node cap; no dynamic stack.
    std::array<std::uint32_t,32> stack{};std::uint32_t count=1;stack[0]=data.root;
    while(count){const auto& n=data.nodes[stack[--count]];++out.visited_nodes;
        const Vec nearest{std::clamp(camera.x,n.low.x,n.high.x),std::clamp(camera.y,n.low.y,n.high.y),std::clamp(camera.z,n.low.z,n.high.z)};
        if(length(nearest-camera)>1000)continue;
        if(n.left==none){for(std::uint32_t i=n.first;i<n.first+n.triangles;++i){++out.tested_triangles;const auto& t=data.triangles[i];const Vec point{std::clamp(camera.x,t.low.x,t.high.x),std::clamp(camera.y,t.low.y,t.high.y),std::clamp(camera.z,t.low.z,t.high.z)};if(length(point-camera)<=1000){++out.bound.near_triangles;out.bound.maximum_near_displacement_m=std::max(out.bound.maximum_near_displacement_m,t.maximum);}}}
        else{stack[count++]=n.left;stack[count++]=n.right;}
    }
    out.bound.status=MorphStatus::ready;out.bound.message="complete swept-triangle AABB query; no visual acceptance";return out;
}
}
