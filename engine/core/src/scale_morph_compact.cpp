#include "planet/scale_morph.hpp"
#include <algorithm>
#include <map>
#include <limits>

namespace planet::scale {
namespace {
using Key=std::array<std::string,3>;
using Triangle=std::array<std::uint32_t,3>;
struct Failure { MorphStatus status; std::string message; };
void cancel(std::stop_token stop) {
    if(stop.stop_requested())throw Failure{MorphStatus::cancelled,"compact endpoint cancelled"};
}
Key key(const Vertex& v) {
    return {std::to_string(v.cube_key[0]),std::to_string(v.cube_key[1]),std::to_string(v.cube_key[2])};
}
Triangle cyclic(Triangle t) {
    return std::min({t,Triangle{t[1],t[2],t[0]},Triangle{t[2],t[0],t[1]}});
}
}
MorphCompactEndpoint compact_endpoint(const Mesh& mesh,MorphLimits limits,std::stop_token stop) {
    MorphCompactEndpoint out;
    try {
        cancel(stop);
        out.common=correspond(mesh,mesh,limits,stop);
        if(out.common.status!=MorphStatus::ready)throw Failure{out.common.status,out.common.message};
        if(out.common.regions.size()!=mesh.patches.size())
            throw Failure{MorphStatus::coverage,"compact endpoint requires one region per original patch"};
        std::map<Key,std::uint32_t> canonical;
        for(std::uint32_t i=0;i<out.common.vertices.size();++i) {
            if((i&255)==0)cancel(stop);
            canonical.emplace(out.common.vertices[i].cube,i);
        }
        std::vector<bool> seen(mesh.patches.size());
        std::vector<std::map<std::uint32_t,std::uint32_t>> local;
        std::vector<std::vector<Triangle>> expected,actual;
        std::uint64_t local_count=0;
        for(const auto& region:out.common.regions) {
            cancel(stop);
            const auto id=region.after_patch;
            if(id>=mesh.patches.size()||region.before_patch!=id||seen[id])
                throw Failure{MorphStatus::coverage,"compact region identity is not unique"};
            seen[id]=true;
            const auto& original=mesh.patches[id];
            local_count+=original.vertices.size();
            if(local_count>200000)throw Failure{MorphStatus::capacity,"compact local vertex capacity exceeded"};
            MorphUploadPatch patch;patch.origin_m=original.origin_m;
            local.emplace_back();expected.emplace_back();actual.emplace_back();
            for(std::uint32_t j=0;j<original.vertices.size();++j) {
                if((j&255)==0)cancel(stop);
                const auto& v=original.vertices[j];const auto found=canonical.find(key(v));
                if(found==canonical.end()||!local.back().emplace(found->second,j).second)
                    throw Failure{MorphStatus::coverage,"compact vertex missing or duplicated"};
                patch.canonical_vertices.push_back(found->second);
                patch.local_cm.push_back({float(v.local_m.x*100),float(v.local_m.y*100),float(v.local_m.z*100)});
            }
            for(std::size_t j=0;j<original.indices.size();j+=3) {
                if((j&255)==0)cancel(stop);
                expected.back().push_back(cyclic({original.indices[j],original.indices[j+1],original.indices[j+2]}));
            }
            out.upload.patches.push_back(std::move(patch));
        }
        for(std::size_t i=0;i<out.common.triangles.size();++i) {
            if((i&255)==0)cancel(stop);
            const auto& t=out.common.triangles[i];Triangle indices;
            for(int k=0;k<3;++k) {
                const auto found=local[t.region].find(t.vertices[k]);
                if(found==local[t.region].end())throw Failure{MorphStatus::coverage,"compact triangle added a vertex"};
                indices[k]=found->second;
                out.upload.patches[t.region].indices.push_back(indices[k]);
            }
            actual[t.region].push_back(cyclic(indices));
        }
        for(std::size_t i=0;i<actual.size();++i) {
            cancel(stop);
            std::sort(expected[i].begin(),expected[i].end());std::sort(actual[i].begin(),actual[i].end());
            if(expected[i]!=actual[i])throw Failure{MorphStatus::coverage,"compact original oriented triangles changed"};
        }
        out.upload.alpha=1;out.upload.status=MorphStatus::ready;
        const auto snapshot=capture_snapshot(out.common,out.upload,stop);
        if(snapshot.status!=MorphStatus::ready)throw Failure{snapshot.status,snapshot.message};
        cancel(stop);
        out.status=MorphStatus::ready;
        out.message=out.upload.message="exact compact endpoint; no native publication";
    }catch(const Failure& failure) {
        out={};out.status=failure.status;out.message=failure.message;
        out.common.status=out.upload.status=failure.status;
        out.common.message=out.upload.message=failure.message;
    }
    return out;
}
}
