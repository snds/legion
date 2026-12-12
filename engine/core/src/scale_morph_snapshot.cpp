#include "planet/scale_morph.hpp"
#include <algorithm>
#include <cmath>
namespace planet::scale {
namespace {
struct Failure {MorphStatus status;const char* message;};
bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
void cancel(std::stop_token stop){if(stop.stop_requested())throw Failure{MorphStatus::cancelled,"snapshot capture cancelled"};}
}
MorphSnapshot capture_snapshot(const MorphCorrespondence& common,const MorphUpload& upload,std::stop_token stop){
    MorphSnapshot out;
    try{
        cancel(stop);
        if(common.status!=MorphStatus::ready||upload.status!=MorphStatus::ready||common.vertices.empty()||common.vertices.size()>200000||common.triangles.empty()||common.triangles.size()>400000||upload.patches.empty()||upload.patches.size()>768||upload.patches.size()!=common.regions.size())throw Failure{MorphStatus::invalid_input,"invalid snapshot source"};
        std::vector<std::size_t> cursors(upload.patches.size());std::vector<Vec> shared_cm(common.vertices.size());std::vector<bool> shared_used(common.vertices.size());std::vector<std::vector<bool>> local_used(upload.patches.size());
        for(std::size_t i=0;i<upload.patches.size();++i){cancel(stop);const auto& p=upload.patches[i];const auto& region=common.regions[i];
            out.vertices+=p.local_cm.size();out.triangles+=p.indices.size()/3;
            if(out.vertices>200000||out.triangles>400000)throw Failure{MorphStatus::capacity,"snapshot geometry capacity exceeded"};
            if(region.face<0||region.face>5||region.level<0||region.level>18||!finite(p.origin_m)||length(p.origin_m)>2e8||p.local_cm.empty()||p.local_cm.size()>100000||p.local_cm.size()!=p.canonical_vertices.size()||p.indices.empty()||p.indices.size()%3||p.indices.size()>600000)throw Failure{MorphStatus::invalid_input,"invalid snapshot region"};
            MorphSnapshotPatch patch;patch.face=region.face;patch.level=region.level;patch.origin_m=p.origin_m;patch.indices=p.indices;patch.vertices.reserve(p.local_cm.size());local_used[i].resize(p.local_cm.size());
            for(std::size_t j=0;j<p.local_cm.size();++j){if((j&255)==0)cancel(stop);const auto id=p.canonical_vertices[j];const auto f=p.local_cm[j];const Vec local{f[0],f[1],f[2]};
                if(id>=common.vertices.size()||!finite(local)||length(local)>2e10)throw Failure{MorphStatus::invalid_input,"invalid snapshot vertex"};
                const Vec world=p.origin_m*100+local;
                if(shared_used[id]&&(shared_cm[id].x!=world.x||shared_cm[id].y!=world.y||shared_cm[id].z!=world.z))throw Failure{MorphStatus::endpoint_mismatch,"snapshot shared upload positions differ"};
                for(const auto& coordinate:common.vertices[id].cube)if(coordinate.empty()||coordinate.size()>320)throw Failure{MorphStatus::invalid_input,"invalid snapshot parameter identity length"};
                shared_used[id]=true;shared_cm[id]=world;patch.vertices.push_back({common.vertices[id].cube,local*.01});
            }
            out.patches.push_back(std::move(patch));
        }
        for(std::size_t i=0;i<common.triangles.size();++i){if((i&255)==0)cancel(stop);const auto& t=common.triangles[i];
            if(t.region>=upload.patches.size())throw Failure{MorphStatus::invalid_input,"invalid snapshot triangle region"};
            const auto& p=upload.patches[t.region];auto& cursor=cursors[t.region];
            if(cursor+3>p.indices.size())throw Failure{MorphStatus::invalid_input,"snapshot is missing triangles"};
            for(auto expected:t.vertices){auto id=p.indices[cursor++];if(id>=p.canonical_vertices.size()||p.canonical_vertices[id]!=expected)throw Failure{MorphStatus::invalid_input,"snapshot topology differs from correspondence"};local_used[t.region][id]=true;}
        }
        for(std::size_t i=0;i<upload.patches.size();++i)if(cursors[i]!=upload.patches[i].indices.size()||!std::all_of(local_used[i].begin(),local_used[i].end(),[](bool b){return b;}))throw Failure{MorphStatus::invalid_input,"snapshot contains unused vertices or triangles"};
        if(!std::all_of(shared_used.begin(),shared_used.end(),[](bool b){return b;}))throw Failure{MorphStatus::invalid_input,"snapshot omits canonical vertices"};
        cancel(stop);out.status=MorphStatus::ready;out.message="captured actual float positions with rational parameter identities";
    }catch(const Failure& f){out.status=f.status;out.message=f.message;}
    if(out.status!=MorphStatus::ready){std::vector<MorphSnapshotPatch>().swap(out.patches);out.vertices=out.triangles=0;}
    return out;
}
}
