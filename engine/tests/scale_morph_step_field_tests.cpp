#include "planet/scale_morph_step_field.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <limits>
#include <stdexcept>
using namespace planet::scale;
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
void empty(const MorphStepFieldBuild& b,MorphStatus expected){check(b.status==expected&&!b.field.valid()&&b.field.node_count()==0&&b.field.storage_bytes()==0,"failure returned usable field");}
MorphUpload fixture(){MorphUpload a;a.status=MorphStatus::ready;MorphUploadPatch p;p.local_cm={{{-500000,-500000,0}},{{500000,-500000,0}},{{0,500000,0}}};p.canonical_vertices={0,1,2};p.indices={0,1,2};a.patches.push_back(p);return a;}
int main(){try{
    auto a=fixture(),b=a;b.patches[0].local_cm[2][2]=1;
    auto prepared=prepare_step_field(a,b);check(prepared.status==MorphStatus::ready,prepared.message.c_str());
    auto crossing=query_step_field(prepared.field,{0,0,0});check(crossing.bound.status==MorphStatus::ready&&crossing.bound.near_triangles==1&&crossing.bound.maximum_near_displacement_m==.01,"large triangle crossing omitted");
    check(query_step_field(prepared.field,{6000,0,0}).bound.near_triangles==1,"tangent omitted");
    check(query_step_field(prepared.field,{std::nextafter(6000.,INFINITY),0,0}).bound.near_triangles==0,"outside tangent included");
    check(query_step_field(prepared.field,{100000,0,0}).bound.near_triangles==0,"distant fixture included");
    auto handle=prepared.field;b.patches.clear();a.patches[0].indices.clear();check(query_step_field(handle,{0,0,0}).bound.maximum_near_displacement_m==.01,"caller mutation changed prepared field");
    auto moved=std::move(handle);check(!handle.valid()&&moved.valid(),"move did not transfer immutable handle");
    check(query_step_field(handle,{}).bound.status==MorphStatus::invalid_input,"empty handle accepted");
    check(query_step_field(moved,{NAN,0,0}).bound.status==MorphStatus::invalid_input,"nonfinite camera accepted");
    check(query_step_field(moved,{2e8+1,0,0}).bound.status==MorphStatus::invalid_input,"unbounded camera accepted");
    a=fixture();b=a;std::stop_source stop;stop.request_stop();empty(prepare_step_field(a,b,stop.get_token()),MorphStatus::cancelled);
    auto bad=b;bad.patches[0].indices[0]=99;empty(prepare_step_field(a,bad),MorphStatus::invalid_input);
    bad=b;bad.patches[0].origin_m.x=1;empty(prepare_step_field(a,bad),MorphStatus::invalid_input);
    bad=b;bad.patches[0].local_cm[0][0]=INFINITY;empty(prepare_step_field(a,bad),MorphStatus::invalid_input);
    bad=b;bad.patches[0].canonical_vertices[0]=200000;empty(prepare_step_field(bad,bad),MorphStatus::invalid_input);
    bad=b;bad.patches[0].local_cm.push_back({0,0,0});bad.patches[0].canonical_vertices.push_back(3);empty(prepare_step_field(bad,bad),MorphStatus::invalid_input);
    empty(prepare_step_field(MorphUpload{},MorphUpload{}),MorphStatus::invalid_input);
    // Intersecting groups are refined so unrelated triangles cannot inflate the bound.
    a=fixture();auto& p=a.patches[0];p.local_cm.clear();p.canonical_vertices.clear();p.indices.clear();
    for(unsigned i=0;i<33;++i)for(unsigned k=0;k<3;++k){p.local_cm.push_back({float(i*1000000+(k==1?100:0)),float(k==2?100:-100),0});p.canonical_vertices.push_back(i*3+k);p.indices.push_back(i*3+k);}
    b=a;for(unsigned i=0;i<33;++i)for(unsigned k=0;k<3;++k)b.patches[0].local_cm[i*3+k][2]=float(i*100);
    auto grouped=prepare_step_field(a,b);check(grouped.status==MorphStatus::ready&&grouped.field.node_count()==3,"group boundary layout");
    auto exact=measure_step(a,b,{});auto conservative=query_step_field(grouped.field,{});check(exact.near_triangles==1&&conservative.bound.near_triangles==1&&conservative.tested_triangles==32&&conservative.bound.maximum_near_displacement_m==exact.maximum_near_displacement_m,"group underbounded");
    check(query_step_field(grouped.field,{320000,0,0}).bound.near_triangles==1,"last partial group");
    // Maximum declared triangle count, including a deliberately pessimistic query.
    auto maximum=fixture();maximum.patches[0].indices.clear();maximum.patches[0].indices.reserve(600000);
    for(unsigned i=0;i<200000;++i)maximum.patches[0].indices.insert(maximum.patches[0].indices.end(),{0,1,2});
    maximum.patches.push_back(maximum.patches[0]);auto maximum_field=prepare_step_field(maximum,maximum);check(maximum_field.status==MorphStatus::ready,"maximum triangle field rejected");
    const auto maximum_query=query_step_field(maximum_field.field,{});check(maximum_query.bound.checked_triangles==400000&&maximum_query.bound.near_triangles==400000&&maximum_query.tested_triangles==400000&&maximum_field.field.node_count()<=26535&&maximum_field.field.storage_bytes()<25000000,"maximum query/storage bound");
    maximum.patches.push_back(fixture().patches[0]);empty(prepare_step_field(maximum,maximum),MorphStatus::invalid_input);
    bad=fixture();bad.patches[0].indices[0]=99;empty(prepare_step_field(bad,bad),MorphStatus::invalid_input);
    auto camera=[](double lat,double lon){auto d=unit(position(lat,lon,0));return d*(radius_m+sample(d).height_m+500);};
    const auto source=build(camera(89.85,0)),target=build(camera(48,-23));const auto common=correspond(source,target);check(common.status==MorphStatus::ready,common.message.c_str());
    const auto first=sample_correspondence(common,.5),second=sample_correspondence(common,.5+1./60);check(first.status==MorphStatus::ready&&second.status==MorphStatus::ready,"planetary fixture");
    using Clock=std::chrono::steady_clock;auto now=Clock::now();auto field=prepare_step_field(first,second);double prep_ms=std::chrono::duration<double,std::milli>(Clock::now()-now).count();check(field.status==MorphStatus::ready,field.message.c_str());
    std::vector<Vec> cameras{source.camera_m,target.camera_m,{0,0,0},{0,0,20000000}};for(double lat:{-89.,-45.,0.,45.,89.})for(double lon:{-170.,-90.,0.,90.,170.})cameras.push_back(camera(lat,lon));
    std::uint32_t visited=0,tested=0;Vec worst_camera=cameras.front();double largest_overestimate=0;now=Clock::now();
    for(auto cam:cameras){const auto reference=measure_step(first,second,cam);const auto query=query_step_field(field.field,cam);check(reference.status==MorphStatus::ready&&query.bound.status==MorphStatus::ready,"planetary query failed");check(query.bound.checked_triangles==reference.checked_triangles&&query.bound.maximum_displacement_m==reference.maximum_displacement_m,"global field changed");check(query.bound.near_triangles==reference.near_triangles&&query.bound.maximum_near_displacement_m==reference.maximum_near_displacement_m,"planetary near field underbounded");check(query.visited_nodes<=field.field.node_count()&&field.field.node_count()<=26535,"query/node bound");visited=std::max(visited,query.visited_nodes);if(query.tested_triangles>tested){tested=query.tested_triangles;worst_camera=cam;}largest_overestimate=std::max(largest_overestimate,query.bound.maximum_near_displacement_m-reference.maximum_near_displacement_m);}
    const double reference_ms=std::chrono::duration<double,std::milli>(Clock::now()-now).count();
    now=Clock::now();double witness=0;for(int i=0;i<1000;++i)witness+=query_step_field(field.field,worst_camera).bound.maximum_near_displacement_m;
    const double queries_ms=std::chrono::duration<double,std::milli>(Clock::now()-now).count();check(std::isfinite(witness),"query witness");
    std::cout<<std::setprecision(17)<<"{\"status\":\"pass\",\"scope\":\"Portable conservative current-camera step queries; no native/GPU or smoothness acceptance\",\"cameras\":"<<cameras.size()<<",\"triangles\":"<<common.triangles.size()<<",\"nodes\":"<<field.field.node_count()<<",\"storage_bytes\":"<<field.field.storage_bytes()<<",\"maximum_visited_nodes\":"<<visited<<",\"maximum_tested_triangles\":"<<tested<<",\"maximum_near_overestimate_m\":"<<largest_overestimate<<",\"preparation_ms\":"<<prep_ms<<",\"reference_and_query_ms\":"<<reference_ms<<",\"1000_worst_candidate_queries_ms\":"<<queries_ms<<",\"maximum_capacity_checked\":true,\"large_crossing_and_tangency\":true,\"failures_empty\":true,\"caller_mutation_isolated\":true}\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
