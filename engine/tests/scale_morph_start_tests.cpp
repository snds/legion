#include "planet/scale_morph.hpp"
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <limits>
using namespace planet::scale;
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
std::vector<MorphColorPatch> colors(const Mesh& mesh){std::vector<MorphColorPatch> out;for(const auto& p:mesh.patches){MorphColorPatch c;c.indices=p.indices;c.colors.resize(p.vertices.size(),{80,120,160,255});out.push_back(std::move(c));}return out;}
int main(){try{
    Mesh mesh;Patch p;p.tile.face=4;p.origin_m={0,0,6371000};
    for(auto k:std::array<std::array<int,3>,3>{{{-5000,-5000,1<<22},{5000,-5000,1<<22},{0,5000,1<<22}}}){Vertex v{};v.cube_key=k;v.local_m={double(k[0]),double(k[1]),0};p.vertices.push_back(v);}p.indices={0,1,2};mesh.patches.push_back(p);
    const auto common=correspond(mesh,mesh);check(common.status==MorphStatus::ready,"wide common");
    const auto upload=sample_correspondence(common,0);check(upload.status==MorphStatus::ready,"wide upload");
    const auto source=capture_snapshot(common,upload);const auto c=colors(mesh);const auto native=sample_colors(c,c,common,upload);
    const Vec near{0,0,6371000};
    auto exact=assess_start(common,upload,native,source,c,near);check(exact.status==MorphStatus::ready&&exact.maximum_displacement_m==0&&exact.near_triangles==1,"unchanged source rejected");
    auto shifted=upload;shifted.patches[0].local_cm[2][2]+=1; // one cm, no vertex within one km
    auto crossing=assess_start(common,shifted,native,source,c,near);
    check(crossing.status==MorphStatus::upload_precision&&crossing.near_triangles==1&&crossing.maximum_near_displacement_m>.0099,"near-crossing one-centimetre change accepted");
    auto far=assess_start(common,shifted,native,source,c,{100000,0,6371000});check(far.status==MorphStatus::ready&&far.near_triangles==0,"far global budget");
    auto wrong=native;wrong.patches[0][0][0]+=1;check(assess_start(common,upload,wrong,source,c,near).status==MorphStatus::attribute_mismatch,"wrong starting color accepted");
    auto moved_source=source;moved_source.patches[0].vertices[0].local_m.x+=1;check(assess_start(common,upload,native,moved_source,c,near).status==MorphStatus::endpoint_mismatch,"obsolete snapshot accepted");
    auto bad=upload;bad.alpha=.5;check(assess_start(common,bad,native,source,c,near).status==MorphStatus::invalid_input,"non-start frame accepted");
    check(assess_start(common,upload,native,source,c,{std::numeric_limits<double>::infinity(),0,0}).status==MorphStatus::invalid_input,"nonfinite camera accepted");
    std::stop_source stop;stop.request_stop();check(assess_start(common,upload,native,source,c,near,{},stop.get_token()).status==MorphStatus::cancelled,"cancellation ignored");
    auto camera=[](double lat,double lon){const auto d=unit(position(lat,lon,0));return d*(radius_m+sample(d).height_m+500);};
    auto a=build(camera(89.85,0)),b=build(camera(89.80,20));const auto transition=correspond(a,b);const auto frame=sample_correspondence(transition,11./60);
    const auto frame_colors=sample_colors(colors(a),colors(b),transition,frame);const auto snapshot=capture_snapshot(transition,frame);std::vector<MorphColorPatch> displayed;
    for(std::size_t i=0;i<snapshot.patches.size();++i)displayed.push_back({frame_colors.patches[i],snapshot.patches[i].indices});
    const auto reversed=correspond(snapshot,a);const auto initial=sample_correspondence(reversed,0);const auto initial_colors=sample_colors(displayed,colors(a),reversed,initial);
    const auto assessed=assess_start(reversed,initial,initial_colors,snapshot,displayed,a.camera_m);
    check(assessed.status==MorphStatus::ready,assessed.message.c_str());
    check(assessed.checked_triangles==reversed.triangles.size()&&assessed.near_triangles>0,"planetary coverage");
    std::cout<<std::setprecision(17)<<"{\"status\":\"pass\",\"crossing\":{\"near_rejected\":true,\"global_m\":"<<crossing.maximum_displacement_m<<",\"near_m\":"<<crossing.maximum_near_displacement_m<<",\"near_triangles\":"<<crossing.near_triangles<<"},\"far\":{\"accepted\":true,\"near_triangles\":"<<far.near_triangles<<"},\"planetary\":{\"global_m\":"<<assessed.maximum_displacement_m<<",\"near_m\":"<<assessed.maximum_near_displacement_m<<",\"color_error\":"<<assessed.maximum_channel_error<<",\"triangles\":"<<assessed.checked_triangles<<",\"near_triangles\":"<<assessed.near_triangles<<"}}\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
