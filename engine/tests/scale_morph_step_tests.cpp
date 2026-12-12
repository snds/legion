#include "planet/scale_morph.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace planet::scale;
void check(bool x,const char* why){if(!x)throw std::runtime_error(why);}
MorphUpload fixture(){MorphUpload u;u.status=MorphStatus::ready;MorphUploadPatch p;p.origin_m={0,0,6371000};p.local_cm={{{-500000,-500000,0}},{{500000,-500000,0}},{{0,500000,0}}};p.canonical_vertices={0,1,2};p.indices={0,1,2};u.patches.push_back(p);return u;}
void reject(const MorphStep& x){check(x.status!=MorphStatus::ready&&x.checked_triangles==0&&x.near_triangles==0&&x.maximum_displacement_m==0&&x.maximum_near_displacement_m==0,"partial or accepted invalid measurement");}
void print(const MorphStep& x){std::cout<<"{\"maximum_displacement_m\":"<<x.maximum_displacement_m<<",\"maximum_near_displacement_m\":"<<x.maximum_near_displacement_m<<",\"checked_triangles\":"<<x.checked_triangles<<",\"near_triangles\":"<<x.near_triangles<<'}';}
int main(int argc,char** argv){try{
    std::cout<<std::setprecision(17);
    if(argc>1&&std::string(argv[1])=="--globe"){
        const std::string name=argc>2?argv[2]:"pole";Vec start=position(89.85,0,500),finish=position(89.80,20,500);
        if(name=="edge"){start=position(0,44.99,500);finish=position(0,45.01,500);}
        else if(name=="corner"){start=position(35.25,44.99,500);finish=position(35.28,45.01,500);}
        else if(name=="descent"){start=position(89.85,0,20000000);finish=position(89.85,0,500);}
        else if(name=="ascent"){start=position(89.85,0,500);finish=position(89.85,0,20000000);}
        else if(name=="opposite"){start=position(35,45,500);finish=position(-35,-135,500);}
        else if(name=="south"){start=position(-89.85,0,500);finish=position(-89.80,20,500);}
        else if(name=="unchanged")finish=start;else check(name=="pole","unknown route");
        auto lift=[](Vec p){if(length(p)-radius_m>100000)return p;const auto d=unit(p);return d*(radius_m+sample(d).height_m+500);};start=lift(start);finish=lift(finish);
        const auto common=correspond(build(start),build(finish));check(common.status==MorphStatus::ready,"globe correspondence");const auto plan=prepare_upload(common);check(plan.status==MorphStatus::ready,"globe plan");auto previous=sample_correspondence(plan,0);
        std::cout<<"{\"status\":\"pass\",\"route\":\""<<name<<"\",\"scope\":\"60 fixed-layout affine displacement steps; source and destination captured camera neighborhoods; not pixel/visual acceptance\",\"steps\":[";
        for(int i=1;i<=60;++i){auto next=sample_correspondence(plan,double(i)/60);const auto at_start=measure_step(previous,next,start),at_finish=measure_step(previous,next,finish);check(at_start.status==MorphStatus::ready&&at_finish.status==MorphStatus::ready,"globe step measurement");check(at_start.maximum_displacement_m==at_finish.maximum_displacement_m,"global camera invariance");if(name=="unchanged")check(at_start.maximum_displacement_m==0,"unchanged surface moved");if(i>1)std::cout<<',';std::cout<<"{\"index\":"<<i<<",\"source_camera\":";print(at_start);std::cout<<",\"destination_camera\":";print(at_finish);std::cout<<'}';previous=std::move(next);}
        std::cout<<"]}\n";return 0;
    }
    const auto a=fixture();auto b=a;b.patches[0].local_cm[2][0]+=300;b.patches[0].local_cm[2][1]+=400;
    const Vec camera{0,0,6371000};auto near=measure_step(a,b,camera);check(near.status==MorphStatus::ready&&near.checked_triangles==1&&near.near_triangles==1&&std::abs(near.maximum_displacement_m-5)<1e-10&&near.maximum_near_displacement_m==near.maximum_displacement_m,"large crossing triangle bound");
    // Every triangle vertex is >1 km away, yet its field crosses the near zone.
    for(auto v:a.patches[0].local_cm)check(length(Vec{v[0]*.01,v[1]*.01,v[2]*.01})>1000,"fixture must have no near vertices");
    auto far=measure_step(a,b,{100000,0,6371000});check(far.status==MorphStatus::ready&&far.near_triangles==0&&far.maximum_near_displacement_m==0&&far.maximum_displacement_m==near.maximum_displacement_m,"far camera classification");
    auto reverse=measure_step(b,a,camera);check(reverse.maximum_displacement_m==near.maximum_displacement_m&&reverse.near_triangles==near.near_triangles,"step symmetry");
    auto unchanged=measure_step(a,a,camera);check(unchanged.status==MorphStatus::ready&&unchanged.maximum_displacement_m==0,"stationary step");
    auto shifted_a=a,shifted_b=b;shifted_a.patches[0].origin_m.x=shifted_b.patches[0].origin_m.x=1e7;check(measure_step(shifted_a,shifted_b,{1e7,0,6371000}).maximum_displacement_m==near.maximum_displacement_m,"translation invariance");
    auto bad=b;bad.patches[0].indices[2]=3;reject(measure_step(a,bad,camera));bad=b;bad.patches[0].canonical_vertices[1]=99;reject(measure_step(a,bad,camera));bad=b;bad.patches[0].origin_m.z+=1;reject(measure_step(a,bad,camera));bad=b;bad.patches[0].local_cm[0][0]=std::numeric_limits<float>::quiet_NaN();reject(measure_step(a,bad,camera));reject(measure_step(a,b,{std::numeric_limits<double>::infinity(),0,0}));
    bad=a;bad.patches[0].local_cm.push_back({0,0,0});bad.patches[0].canonical_vertices.push_back(3);reject(measure_step(bad,bad,camera));bad=a;bad.patches.resize(769,a.patches[0]);reject(measure_step(bad,bad,camera));std::stop_source stopped;stopped.request_stop();auto cancelled=measure_step(a,b,camera,stopped.get_token());reject(cancelled);check(cancelled.status==MorphStatus::cancelled,"cancellation status");
    if(argc>1&&std::string(argv[1])=="--json"){
        std::cout<<"{\"status\":\"pass\",\"before_cm\":[[-500000,-500000,0],[500000,-500000,0],[0,500000,0]],\"after_cm\":[[-500000,-500000,0],[500000,-500000,0],[300,500400,0]],\"near\":";print(near);std::cout<<",\"far\":";print(far);std::cout<<",\"reverse\":";print(reverse);std::cout<<",\"unchanged\":";print(unchanged);std::cout<<"}\n";
    }else std::cout<<"surface-step bounds: crossing triangle, far/near cameras, reversal, translation, stationary and rejection checks pass\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
