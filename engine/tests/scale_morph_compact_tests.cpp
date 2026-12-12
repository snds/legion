#include "planet/scale_morph.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
using namespace planet::scale;
void check(bool b,const char* message){if(!b)throw std::runtime_error(message);}
using Triangle=std::array<std::uint32_t,3>;
std::vector<Triangle> triangles(const std::vector<std::uint32_t>& indices){
    std::vector<Triangle> out;
    for(std::size_t i=0;i<indices.size();i+=3){Triangle a{indices[i],indices[i+1],indices[i+2]},b{a[1],a[2],a[0]},c{a[2],a[0],a[1]};out.push_back(std::min({a,b,c}));}
    std::sort(out.begin(),out.end());return out;
}
std::vector<MorphColorPatch> colors(const Mesh& mesh){
    std::vector<MorphColorPatch> out;
    for(std::size_t i=0;i<mesh.patches.size();++i){const auto& p=mesh.patches[i];MorphColorPatch c;c.indices=p.indices;
        for(std::size_t j=0;j<p.vertices.size();++j)c.colors.push_back({std::uint8_t((i*31+j*17)%256),std::uint8_t(j%256),std::uint8_t(i%256),std::uint8_t(255-j%32)});
        out.push_back(std::move(c));}return out;
}
void failure(const MorphCompactEndpoint& r,MorphStatus status){check(r.status==status,"wrong failure status");check(r.common.vertices.empty()&&r.common.triangles.empty()&&r.common.regions.empty()&&r.upload.patches.empty(),"partial failure geometry escaped");check(r.common.status==status&&r.upload.status==status,"nested failure status");}
int main(){try{
    auto camera=[](double lat,double lon){auto d=unit(position(lat,lon,0));return d*(radius_m+sample(d).height_m+500);};
    const auto mesh=build(camera(89.75,40));const auto copy=mesh;
    const auto compact=compact_endpoint(mesh);check(compact.status==MorphStatus::ready,compact.message.c_str());
    const auto c=colors(mesh);const auto sampled=sample_colors(c,c,compact.common,compact.upload);check(sampled.status==MorphStatus::ready,sampled.message.c_str());
    std::uint64_t vertices=0;
    for(std::size_t i=0;i<compact.upload.patches.size();++i){const auto& p=compact.upload.patches[i];const auto id=compact.common.regions[i].after_patch;const auto& original=mesh.patches[id];
        check(p.origin_m.x==original.origin_m.x&&p.origin_m.y==original.origin_m.y&&p.origin_m.z==original.origin_m.z,"origin changed");
        check(p.local_cm.size()==original.vertices.size(),"original vertex count changed");vertices+=p.local_cm.size();
        for(std::size_t j=0;j<p.local_cm.size();++j){const auto v=original.vertices[j].local_m;check(p.local_cm[j]==std::array<float,3>{float(v.x*100),float(v.y*100),float(v.z*100)},"original float position changed");check(sampled.patches[i][j]==c[id].colors[j],"original color byte changed");check(v.x==copy.patches[id].vertices[j].local_m.x&&v.y==copy.patches[id].vertices[j].local_m.y&&v.z==copy.patches[id].vertices[j].local_m.z,"input position mutated");}
        check(triangles(p.indices)==triangles(original.indices),"original oriented triangles changed");check(original.indices==copy.patches[id].indices,"input topology mutated");
    }
    const auto snapshot=capture_snapshot(compact.common,compact.upload);check(snapshot.status==MorphStatus::ready,snapshot.message.c_str());
    const auto distant=correspond(snapshot,build(camera(48,-23)));check(distant.status==MorphStatus::ready,distant.message.c_str());check(distant.regions.size()==663,"distant route changed");
    const auto a=build(camera(89.85,0)),b=build(camera(89.8,20));const auto ab=correspond(a,b);const auto intermediate=sample_correspondence(ab,.2);const auto ac=correspond(capture_snapshot(ab,intermediate),mesh);const auto endpoint=sample_correspondence(ac,1);
    const auto failed=correspond(capture_snapshot(ac,endpoint),build(camera(48,-23)));check(failed.status==MorphStatus::capacity,"accumulated capacity fixture no longer fails");
    std::stop_source stop;stop.request_stop();failure(compact_endpoint(mesh,{},stop.get_token()),MorphStatus::cancelled);
    MorphLimits small;small.vertices=1;failure(compact_endpoint(mesh,small),MorphStatus::capacity);
    small.vertices=0;failure(compact_endpoint(mesh,small),MorphStatus::invalid_input);
    auto bad=mesh;bad.patches[0].indices[0]=999999;failure(compact_endpoint(bad),MorphStatus::invalid_input);
    // Reversing one input triangle must not silently normalize its winding.
    bad=mesh;std::swap(bad.patches[0].indices[0],bad.patches[0].indices[1]);failure(compact_endpoint(bad),MorphStatus::coverage);
    failure(compact_endpoint(Mesh{}),MorphStatus::invalid_input);
    std::cout<<"{\"status\":\"pass\",\"scope\":\"portable compact API; no native publication\",\"regions\":"<<compact.upload.patches.size()<<",\"vertices\":"<<vertices<<",\"triangles\":"<<compact.common.triangles.size()<<",\"exact_float_buffers\":true,\"exact_color_bytes\":true,\"original_oriented_triangles\":true,\"accumulated_route_capacity_rejected\":true,\"compact_route_regions\":"<<distant.regions.size()<<",\"failures_empty\":true}\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
