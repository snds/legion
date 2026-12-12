#include "planet/scale_morph.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <thread>
using namespace planet::scale;
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
Mesh fixture(bool flip=false){
    Mesh m;Patch p;p.tile.face=4;p.origin_m={0,0,6371000};
    for(auto k:std::array<std::array<int,3>,4>{{{0,0,1<<22},{2,0,1<<22},{2,2,1<<22},{0,2,1<<22}}}){
        Vertex v{};v.cube_key=k;v.local_m={double(k[0]),double(k[1]),k[0]==k[1]?0.:10.};p.vertices.push_back(v);
    }
    p.indices=flip?std::vector<std::uint32_t>{0,1,3,1,2,3}:std::vector<std::uint32_t>{0,1,2,0,2,3};m.patches.push_back(p);return m;
}
Mesh fan(bool moved){
    Mesh m;Patch p;p.tile.face=4;p.origin_m={0,0,6371000};
    const std::array<std::array<int,2>,5> keys{{{0,0},{4,0},{4,4},{0,4},{moved?1:2,2}}};
    for(std::size_t i=0;i<keys.size();++i){Vertex v{};v.cube_key={keys[i][0],keys[i][1],1<<22};v.local_m={double(keys[i][0]),double(keys[i][1]),i==4?(moved?3.:5.):0.};p.vertices.push_back(v);}
    p.indices={0,1,4,1,2,4,2,3,4,3,0,4};m.patches.push_back(p);return m;
}
template<class Source> void witnesses(const Source& a,const Mesh& b,const MorphCorrespondence& r){
    check(r.status==MorphStatus::ready,r.message.c_str());
    for(const auto& t:r.triangles)for(int side=0;side<2;++side){
        auto verify=[&](const auto& p,std::uint32_t tri){
        for(int k=0;k<3;++k){const auto& w=side?t.after_weights[k]:t.before_weights[k];const auto& v=r.vertices[t.vertices[k]];const auto expected=side?v.after_m:v.before_m;
            check(std::abs(w[0]+w[1]+w[2]-1)<1e-14&&w[0]>=0&&w[1]>=0&&w[2]>=0,"invalid witness weights");
            const Vec local=p.vertices[p.indices[tri*3]].local_m*w[0]+p.vertices[p.indices[tri*3+1]].local_m*w[1]+p.vertices[p.indices[tri*3+2]].local_m*w[2];
            check(length(p.origin_m+local-expected)<1e-7,"endpoint witness mismatch");
        }};if(side)verify(b.patches[t.after_patch],t.after_triangle);else verify(a.patches[t.before_patch],t.before_triangle);
    }
}
void closed_surface(const MorphCorrespondence& r){
    std::map<std::pair<std::uint32_t,std::uint32_t>,std::pair<int,int>> edges;
    for(const auto& t:r.triangles){
        for(int k=0;k<3;++k){auto a=t.vertices[k],b=t.vertices[(k+1)%3];auto& e=edges[std::minmax(a,b)];++e.first;e.second+=a<b?1:-1;}
        for(int side=0;side<2;++side){const Vec a=side?r.vertices[t.vertices[0]].after_m:r.vertices[t.vertices[0]].before_m,b=side?r.vertices[t.vertices[1]].after_m:r.vertices[t.vertices[1]].before_m,c=side?r.vertices[t.vertices[2]].after_m:r.vertices[t.vertices[2]].before_m;
            const auto u=b-a,v=c-a;const Vec n{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
            check(dot(n,a+b+c)>0,"endpoint triangle is degenerate or faces inward");}
    }
    for(const auto& [key,e]:edges){(void)key;check(e.first==2&&e.second==0,"overlay contains an open edge, T-junction or wrong winding");}
    check(static_cast<long long>(r.vertices.size())-static_cast<long long>(edges.size())+static_cast<long long>(r.triangles.size())==2,"overlay is not a closed sphere topology");
}
void uploads(const MorphCorrespondence& r,const MorphUpload& upload,double alpha){
    check(upload.status==MorphStatus::ready,upload.message.c_str());check(upload.patches.size()==r.regions.size(),"missing upload region");
    std::vector<Vec> seen(r.vertices.size());std::vector<bool> used(r.vertices.size());std::vector<std::vector<std::uint32_t>> expected(r.regions.size());
    for(const auto& t:r.triangles)expected[t.region].insert(expected[t.region].end(),t.vertices.begin(),t.vertices.end());
    double maximum=0,near_maximum=0;std::uint32_t near_count=0;
    for(std::size_t region=0;region<upload.patches.size();++region){const auto& p=upload.patches[region];
        check(p.local_cm.size()==p.canonical_vertices.size()&&p.indices.size()==expected[region].size(),"upload topology counts changed");
        for(std::size_t i=0;i<p.indices.size();++i)check(p.canonical_vertices.at(p.indices[i])==expected[region][i],"upload topology changed");
        for(std::size_t i=0;i<p.local_cm.size();++i){const auto id=p.canonical_vertices[i];const auto f=p.local_cm[i];const Vec cm=p.origin_m*100+Vec{double(f[0]),double(f[1]),double(f[2])};
            if(used[id])check(seen[id].x==cm.x&&seen[id].y==cm.y&&seen[id].z==cm.z,"actual float upload seam is not exact");
            else{seen[id]=cm;used[id]=true;const auto& v=r.vertices[id];const auto desired=alpha==0?v.before_m:alpha==1?v.after_m:v.before_m+(v.after_m-v.before_m)*alpha;
                const double error=length(cm*(1./100)-desired);maximum=std::max(maximum,error);check(error<=.15,"global precision budget exceeded");
                if(length(desired-r.target_camera_m)<=1000){++near_count;near_maximum=std::max(near_maximum,error);check(error<=.005,"near-camera precision budget exceeded");}}
        }
    }
    check(std::all_of(used.begin(),used.end(),[](bool x){return x;}),"upload omitted a canonical vertex");
    check(maximum==upload.maximum_error_m&&near_maximum==upload.maximum_near_error_m&&near_count==upload.near_vertices,"upload precision report does not replay");
}
void same_upload(const MorphUpload& a,const MorphUpload& b){
    check(a.status==MorphStatus::ready&&b.status==MorphStatus::ready,"upload comparison requires ready samples");check(a.alpha==b.alpha&&a.patches.size()==b.patches.size()&&a.maximum_error_m==b.maximum_error_m&&a.maximum_near_error_m==b.maximum_near_error_m&&a.near_vertices==b.near_vertices,"compiled upload precision report differs");
    for(std::size_t i=0;i<a.patches.size();++i){const auto& x=a.patches[i];const auto& y=b.patches[i];check(length(x.origin_m-y.origin_m)==0&&x.indices==y.indices&&x.canonical_vertices==y.canonical_vertices&&x.local_cm==y.local_cm,"compiled upload float coordinates or topology differ");}
}
void print(const MorphCorrespondence& r){
    std::cout<<std::setprecision(17)<<"{\"status\":\"ready\",\"vertices\":[";
    for(std::size_t i=0;i<r.vertices.size();++i){if(i)std::cout<<',';const auto& v=r.vertices[i];
        std::cout<<"{\"cube\":[\""<<v.cube[0]<<"\",\""<<v.cube[1]<<"\",\""<<v.cube[2]<<"\"],\"before_m\":["<<v.before_m.x<<','<<v.before_m.y<<','<<v.before_m.z<<"],\"after_m\":["<<v.after_m.x<<','<<v.after_m.y<<','<<v.after_m.z<<"]}";
    }
    std::cout<<"],\"triangles\":[";
    for(std::size_t i=0;i<r.triangles.size();++i){if(i)std::cout<<',';const auto& t=r.triangles[i];std::cout<<'['<<t.vertices[0]<<','<<t.vertices[1]<<','<<t.vertices[2]<<']';}
    std::cout<<"],\"build_ms\":"<<r.build_ms<<"}\n";
}
std::vector<MorphColorPatch> fixture_colors(const Mesh& mesh){
    std::vector<MorphColorPatch> out;for(const auto& p:mesh.patches){MorphColorPatch c;c.indices=p.indices;for(std::size_t i=0;i<p.vertices.size();++i)c.colors.push_back({std::uint8_t((i*43)%256),std::uint8_t((i*71+13)%256),std::uint8_t((i*29+7)%256),255});out.push_back(c);}return out;
}
void print_retirement(const MorphCorrespondence& common,const MorphUpload& upload,const MorphColorUpload& colors,const Mesh& target,const std::vector<MorphColorPatch>& target_colors,Vec camera){
    const auto result=assess_retirement(common,upload,colors,target,target_colors,camera);
    auto vec=[](Vec v){std::cout<<'['<<v.x<<','<<v.y<<','<<v.z<<']';};auto bytes=[](auto c){std::cout<<'['<<int(c[0])<<','<<int(c[1])<<','<<int(c[2])<<','<<int(c[3])<<']';};
    std::cout<<std::setprecision(17)<<"{\"ready\":"<<(result.status==MorphStatus::ready?"true":"false")<<",\"maximum_displacement_m\":"<<result.maximum_displacement_m<<",\"maximum_near_displacement_m\":"<<result.maximum_near_displacement_m<<",\"maximum_channel_error\":"<<result.maximum_channel_error<<",\"near_triangles\":"<<result.near_triangles<<",\"triangles\":"<<result.checked_triangles<<",\"camera_m\":";vec(camera);std::cout<<",\"correspondence\":";print(common);
    const auto& p=upload.patches[0];std::cout<<",\"origin_m\":";vec(p.origin_m);std::cout<<",\"displayed\":[";for(std::size_t i=0;i<p.local_cm.size();++i){if(i)std::cout<<',';std::cout<<"{\"id\":"<<p.canonical_vertices[i]<<",\"local_cm\":";const auto f=p.local_cm[i];vec({f[0],f[1],f[2]});std::cout<<",\"color\":";bytes(colors.patches[0][i]);std::cout<<'}';}
    std::cout<<"],\"target\":[";for(std::size_t i=0;i<target.patches[0].vertices.size();++i){if(i)std::cout<<',';const auto& v=target.patches[0].vertices[i];std::cout<<"{\"cube\":["<<v.cube_key[0]<<','<<v.cube_key[1]<<','<<v.cube_key[2]<<"],\"world_m\":";vec(target.patches[0].origin_m+v.local_m);std::cout<<",\"color\":";bytes(target_colors[0].colors[i]);std::cout<<'}';}
    std::cout<<"],\"target_indices\":[";for(std::size_t i=0;i<target.patches[0].indices.size();++i){if(i)std::cout<<',';std::cout<<target.patches[0].indices[i];}std::cout<<"]}";
}

int main(int argc,char** argv){try{
    if(argc>1&&std::string(argv[1])=="--cancel"){
        const auto a=build(position(0,45,500)),b=build(position(89.8,0,500));std::stop_source source;
        std::jthread cancel([&]{std::this_thread::sleep_for(std::chrono::milliseconds(20));source.request_stop();});
        const auto r=correspond(a,b,{},source.get_token());check(r.status==MorphStatus::cancelled&&r.vertices.empty()&&r.triangles.empty(),"in-flight cancellation leaked partial geometry");
        std::cout<<"{\"status\":\"cancelled\",\"partial_vertices\":0,\"partial_triangles\":0,\"build_ms\":"<<r.build_ms<<"}\n";return 0;
    }
    if(argc>1&&(std::string(argv[1])=="--globe"||std::string(argv[1])=="--globe-topology"||std::string(argv[1])=="--upload-globe"||std::string(argv[1])=="--upload-near-globe"||std::string(argv[1])=="--retirement-recovery-globe"||std::string(argv[1])=="--retirement-globe"||std::string(argv[1])=="--retarget-third-globe"||std::string(argv[1])=="--retarget-globe"||std::string(argv[1])=="--upload-plan-globe"||std::string(argv[1])=="--color-plan-globe"||std::string(argv[1])=="--color-globe")){
        const std::string name=argc>2?argv[2]:"pole";Vec start=position(89.85,0,500),finish=position(89.80,20,500);
        if(name=="edge"){start=position(0,44.9,500);finish=position(0,45.1,500);}
        else if(name=="corner"){start=position(35.2,44.9,500);finish=position(35.3,45.1,500);}
        else if(name=="descent"){start=position(89.85,0,20000000);finish=position(89.85,0,500);}
        else if(name=="ascent"){start=position(89.85,0,500);finish=position(89.85,0,20000000);}
        else if(name=="opposite"){start=position(35,45,500);finish=position(-35,-135,500);}
        else if(name=="south"){start=position(-89.85,0,500);finish=position(-89.80,20,500);}
        else if(name=="unchanged")finish=start;
        else check(name=="pole","unknown globe fixture");
        const bool terrain_relative=std::string(argv[1])=="--upload-near-globe"||std::string(argv[1])=="--retirement-recovery-globe"||std::string(argv[1])=="--retirement-globe"||std::string(argv[1])=="--retarget-third-globe"||std::string(argv[1])=="--retarget-globe"||std::string(argv[1])=="--upload-plan-globe"||std::string(argv[1])=="--color-plan-globe"||std::string(argv[1])=="--color-globe";
        if(terrain_relative){auto lift=[](Vec p){if(length(p)<7000000){const auto direction=p*(1./length(p));return direction*(6371000+sample(direction).height_m+500);}return p;};start=lift(start);finish=lift(finish);}
        const auto a=build(start),b=build(finish);const auto r=correspond(a,b);witnesses(a,b,r);closed_surface(r);
        if(std::string(argv[1])=="--retirement-globe"){
            const auto upload=sample_correspondence(r,1);uploads(r,upload,1);const auto colors=sample_colors(fixture_colors(a),fixture_colors(b),r,upload);check(colors.status==MorphStatus::ready,colors.message.c_str());
            const auto retired=assess_retirement(r,upload,colors,b,fixture_colors(b),finish);check(retired.status==MorphStatus::ready,retired.message.c_str());check(retired.checked_triangles==r.triangles.size(),"retirement omitted triangle fields");
            std::cout<<std::setprecision(17)<<"{\"status\":\"ready\",\"triangles\":"<<retired.checked_triangles<<",\"near_triangles\":"<<retired.near_triangles<<",\"maximum_displacement_m\":"<<retired.maximum_displacement_m<<",\"maximum_near_displacement_m\":"<<retired.maximum_near_displacement_m<<",\"maximum_channel_error\":"<<retired.maximum_channel_error<<",\"source_regions\":"<<r.regions.size()<<",\"target_patches\":"<<b.patches.size()<<"}\n";return 0;
        }
        if(std::string(argv[1])=="--retarget-globe"||std::string(argv[1])=="--retarget-third-globe"||std::string(argv[1])=="--retirement-recovery-globe"){
            const auto upload=sample_correspondence(r,.5);uploads(r,upload,.5);const auto snapshot=capture_snapshot(r,upload);check(snapshot.status==MorphStatus::ready,snapshot.message.c_str());
            const bool third_target=std::string(argv[1])=="--retarget-third-globe"||std::string(argv[1])=="--retirement-recovery-globe";auto third_camera=position(48,-23,500);const auto direction=third_camera*(1./length(third_camera));third_camera=direction*(6371000+sample(direction).height_m+500);const auto target=third_target?build(third_camera):a;
            const auto next=correspond(snapshot,target);
            if(third_target&&(name=="edge"||name=="opposite")){
                check(next.status==MorphStatus::capacity&&next.message=="intermediate region budget exceeded"&&next.vertices.empty()&&next.triangles.empty()&&next.regions.empty(),"expected bounded third-target region rejection");
                // The immutable displayed snapshot remains usable after rejection.
                const auto recovery=correspond(snapshot,a);witnesses(snapshot,a,recovery);closed_surface(recovery);
                if(std::string(argv[1])=="--retirement-recovery-globe"){
                    const auto completed=sample_correspondence(r,1);const auto endpoint_colors=fixture_colors(b);const auto completed_colors=sample_colors(fixture_colors(a),endpoint_colors,r,completed);
                    const auto retirement=assess_retirement(r,completed,completed_colors,b,endpoint_colors,third_camera);check(retirement.status==MorphStatus::ready,retirement.message.c_str());
                    // A host can now publish the compact endpoint, then prepare
                    // the retained latest destination without accumulating old cells.
                    const auto resumed=correspond(b,target);witnesses(b,target,resumed);closed_surface(resumed);
                    for(double alpha:{0.,.25,.5,.75,1.}){const auto frame=sample_correspondence(resumed,alpha);uploads(resumed,frame,alpha);check(sample_colors(endpoint_colors,fixture_colors(target),resumed,frame).status==MorphStatus::ready,"recovery colors rejected");}
                    std::cout<<std::setprecision(17)<<"{\"status\":\"ready\",\"initial_retarget\":\"capacity\",\"held_snapshot_reusable\":true,\"retired_regions\":"<<r.regions.size()<<",\"compact_patches\":"<<b.patches.size()<<",\"new_regions\":"<<resumed.regions.size()<<",\"retirement_camera\":\"latest third destination\",\"maximum_retirement_displacement_m\":"<<retirement.maximum_displacement_m<<",\"maximum_near_retirement_displacement_m\":"<<retirement.maximum_near_displacement_m<<",\"near_retirement_triangles\":"<<retirement.near_triangles<<",\"maximum_retirement_color_error\":"<<retirement.maximum_channel_error<<",\"resumed_samples\":5}\n";return 0;
                }
                std::cout<<"{\"status\":\"capacity\",\"reason\":\"intermediate region budget exceeded\",\"partial_vertices\":0,\"partial_triangles\":0,\"partial_regions\":0,\"displayed_snapshot_reusable\":true,\"snapshot_regions\":"<<snapshot.patches.size()<<",\"snapshot_vertices\":"<<snapshot.vertices<<",\"build_ms\":"<<next.build_ms<<"}\n";return 0;
            }
            witnesses(snapshot,target,next);closed_surface(next);
            const auto current=sample_colors(fixture_colors(a),fixture_colors(b),r,upload);check(current.status==MorphStatus::ready,current.message.c_str());std::vector<MorphColorPatch> displayed;for(std::size_t i=0;i<snapshot.patches.size();++i)displayed.push_back({current.patches[i],snapshot.patches[i].indices});
            std::ostringstream report;report<<std::setprecision(17)<<"{\"status\":\"ready\",\"snapshot_regions\":"<<snapshot.patches.size()<<",\"snapshot_vertices\":"<<snapshot.vertices<<",\"regions\":"<<next.regions.size()<<",\"vertices\":"<<next.vertices.size()<<",\"triangles\":"<<next.triangles.size()<<",\"pair_tests\":"<<next.pair_tests<<",\"intersections\":"<<next.intersections<<",\"maximum_shared_endpoint_difference_m\":"<<next.maximum_shared_endpoint_difference_m<<",\"build_ms\":"<<next.build_ms<<",\"samples\":[";
            bool first=true;for(double alpha:{0.,.25,.5,.75,1.}){const auto u=sample_correspondence(next,alpha);uploads(next,u,alpha);const auto colors=sample_colors(displayed,fixture_colors(target),next,u);check(colors.status==MorphStatus::ready,colors.message.c_str());if(!first)report<<',';first=false;report<<"{\"alpha\":"<<alpha<<",\"maximum_error_m\":"<<u.maximum_error_m<<",\"maximum_near_error_m\":"<<u.maximum_near_error_m<<",\"near_vertices\":"<<u.near_vertices<<",\"maximum_channel_error\":"<<colors.maximum_channel_error<<'}';}report<<"]}\n";std::cout<<report.str();return 0;
        }
        if(std::string(argv[1])=="--upload-plan-globe"){
            const auto plan=prepare_upload(r);check(plan.status==MorphStatus::ready,plan.message.c_str());check(plan.storage_bytes<=15218432,"compiled upload storage bound");const auto initial=sample_correspondence(plan,0);const auto color_plan=prepare_colors(fixture_colors(a),fixture_colors(b),r,initial);check(color_plan.status==MorphStatus::ready,"combined geometry/color plan rejected");
            std::cout<<std::setprecision(17)<<"{\"status\":\"ready\",\"regions\":"<<r.regions.size()<<",\"plan_storage_bytes\":"<<plan.storage_bytes<<",\"float_reference_matches\":true,\"samples\":[";
            for(int step=0;step<=60;++step){const double alpha=double(step)/60;const auto reference=sample_correspondence(r,alpha),compiled=sample_correspondence(plan,alpha);same_upload(reference,compiled);uploads(r,compiled,alpha);check(sample_colors(color_plan,compiled).status==MorphStatus::ready,"combined planned frame rejected");if(step)std::cout<<',';std::cout<<"{\"alpha\":"<<alpha<<",\"maximum_error_m\":"<<compiled.maximum_error_m<<",\"maximum_near_error_m\":"<<compiled.maximum_near_error_m<<",\"near_vertices\":"<<compiled.near_vertices<<'}';}std::cout<<"]}\n";return 0;
        }
        if(std::string(argv[1])=="--color-plan-globe"){
            const auto ca=fixture_colors(a),cb=fixture_colors(b);const auto initial=sample_correspondence(r,0);const auto plan=prepare_colors(ca,cb,r,initial);check(plan.status==MorphStatus::ready,plan.message.c_str());check(plan.storage_bytes<=18400000,"compiled color storage bound");
            std::cout<<std::setprecision(17)<<"{\"status\":\"ready\",\"regions\":"<<r.regions.size()<<",\"plan_storage_bytes\":"<<plan.storage_bytes<<",\"byte_reference_matches\":true,\"samples\":[";
            bool first=true;for(int step=0;step<=60;++step){const double alpha=double(step)/60;const auto u=sample_correspondence(r,alpha);uploads(r,u,alpha);const auto reference=sample_colors(ca,cb,r,u),compiled=sample_colors(plan,u);check(reference.status==MorphStatus::ready&&compiled.status==MorphStatus::ready&&reference.patches==compiled.patches&&reference.maximum_channel_error==compiled.maximum_channel_error,"compiled planetary color differs byte-for-byte from reference");if(!first)std::cout<<',';first=false;std::cout<<"{\"alpha\":"<<alpha<<",\"maximum_channel_error\":"<<compiled.maximum_channel_error<<'}';}std::cout<<"]}\n";return 0;
        }
        if(std::string(argv[1])=="--color-globe"){
            const auto before_colors=fixture_colors(a),after_colors=fixture_colors(b);std::ostringstream report;report<<std::setprecision(17)<<"{\"status\":\"ready\",\"regions\":"<<r.regions.size()<<",\"samples\":[";
            bool first=true;for(double alpha:{0.,.25,.5,.75,1.}){const auto upload=sample_correspondence(r,alpha);uploads(r,upload,alpha);const auto color=sample_colors(before_colors,after_colors,r,upload);check(color.status==MorphStatus::ready,color.message.c_str());check(color.patches.size()==upload.patches.size(),"missing colored region");for(std::size_t i=0;i<color.patches.size();++i)check(color.patches[i].size()==upload.patches[i].local_cm.size(),"missing colored vertex");
                if(!first)report<<',';first=false;report<<"{\"alpha\":"<<alpha<<",\"maximum_channel_error\":"<<color.maximum_channel_error<<'}';}
            report<<"]}\n";std::cout<<report.str();return 0;
        }
        if(std::string(argv[1])=="--upload-globe"||terrain_relative){
            std::ostringstream report;report<<std::setprecision(17)<<"{\"status\":\"ready\",\"regions\":"<<r.regions.size()<<",\"vertices\":"<<r.vertices.size()<<",\"triangles\":"<<r.triangles.size()<<",\"samples\":[";
            bool first=true;for(double alpha:{0.,.25,.5,.75,1.}){const auto u=sample_correspondence(r,alpha);if(u.status!=MorphStatus::ready)std::cerr<<"alpha "<<alpha<<": ";uploads(r,u,alpha);
                if(terrain_relative&&name!="ascent"&&alpha==1)check(u.near_vertices>0,"terrain-relative target has no nearby upload witnesses");
                if(!first)report<<',';first=false;report<<"{\"alpha\":"<<alpha<<",\"maximum_error_m\":"<<u.maximum_error_m<<",\"maximum_near_error_m\":"<<u.maximum_near_error_m<<",\"near_vertices\":"<<u.near_vertices<<",\"build_ms\":"<<u.build_ms<<'}';}
            report<<"]}\n";std::cout<<report.str();return 0;
        }
        std::cout<<std::setprecision(17)<<"{\"status\":\"ready\",\"vertices\":"<<r.vertices.size()<<",\"triangles\":"<<r.triangles.size()<<",\"pair_tests\":"<<r.pair_tests<<",\"intersections\":"<<r.intersections<<",\"maximum_shared_endpoint_difference_m\":"<<r.maximum_shared_endpoint_difference_m<<",\"build_ms\":"<<r.build_ms<<"}\n";return 0;
    }
    const auto a=fixture(),b=fixture(true);const auto r=correspond(a,b);witnesses(a,b,r);
    const auto fa=fan(false),fb=fan(true);
    const auto fr=correspond(fa,fb);witnesses(fa,fb,fr);check(fr.triangles.size()==10&&fr.vertices.size()==8,"rational fan intersection coverage");
    bool fifth=false;for(const auto& v:fr.vertices)if(v.cube[0]=="8/5")fifth=true;check(fifth,"non-dyadic intersection retained exactly");
    check(r.vertices.size()==5&&r.triangles.size()==4,"opposite diagonals require common subdivision");
    bool centre=false;for(const auto& v:r.vertices)if(v.cube[0]=="1"&&v.cube[1]=="1"){centre=true;check(v.before_m.z==6371000&&v.after_m.z==6371010,"naive projected endpoints miss 10 m centre");}
    check(centre,"missing common centre");
    const auto reverse=correspond(b,a);witnesses(b,a,reverse);check(reverse.vertices.size()==r.vertices.size(),"reverse coverage");
    for(const auto& v:r.vertices){bool found=false;for(const auto& u:reverse.vertices)if(u.cube==v.cube){found=true;check(length(v.before_m-u.after_m)<1e-8&&length(v.after_m-u.before_m)<1e-8,"reverse endpoints");}check(found,"reverse missing vertex");}
    const auto same=correspond(a,a);witnesses(a,a,same);check(same.vertices.size()==4&&same.triangles.size()==2,"unchanged topology");
    const auto repeat=correspond(a,b);for(std::size_t i=0;i<r.vertices.size();++i){check(r.vertices[i].cube==repeat.vertices[i].cube&&length(r.vertices[i].before_m-repeat.vertices[i].before_m)==0&&length(r.vertices[i].after_m-repeat.vertices[i].after_m)==0,"deterministic correspondence");}
    auto reject=[](const MorphCorrespondence& result,MorphStatus status){check(result.status==status,"wrong rejection category");check(result.vertices.empty()&&result.triangles.empty(),"partial failure geometry escaped");};
    MorphLimits limit;limit.triangles=3;reject(correspond(a,b,limit),MorphStatus::capacity);
    limit={};limit.vertices=4;reject(correspond(a,b,limit),MorphStatus::capacity);
    limit={};limit.pair_tests=1;reject(correspond(a,b,limit),MorphStatus::capacity);
    limit={};limit.intersections=1;reject(correspond(a,b,limit),MorphStatus::capacity);
    limit={};limit.vertices=0;reject(correspond(a,b,limit),MorphStatus::invalid_input);
    auto bad=b;bad.patches[0].indices.resize(3);reject(correspond(a,bad),MorphStatus::coverage);
    bad=b;bad.patches[0].indices[1]=0;reject(correspond(a,bad),MorphStatus::invalid_input);
    bad=b;bad.patches[0].indices[0]=100;reject(correspond(a,bad),MorphStatus::invalid_input);
    bad=b;bad.patches[0].vertices[0].local_m.x=std::numeric_limits<double>::quiet_NaN();reject(correspond(a,bad),MorphStatus::invalid_input);
    bad=b;bad.patches[0].vertices[0].cube_key[2]=0;reject(correspond(a,bad),MorphStatus::invalid_input);
    reject(correspond(a,{}),MorphStatus::invalid_input);
    std::stop_source cancel;cancel.request_stop();reject(correspond(a,b,{},cancel.get_token()),MorphStatus::cancelled);
    auto torn=a;torn.patches.push_back(torn.patches[0]);torn.patches[0].indices={0,1,2};torn.patches[1].indices={0,2,3};torn.patches[1].vertices[0].local_m.z+=1;
    reject(correspond(torn,torn),MorphStatus::endpoint_mismatch);
    if(argc>1&&std::string(argv[1])=="--upload-plan-tests"){
        const auto plan=prepare_upload(fr);check(plan.status==MorphStatus::ready,"compiled upload plan");
        for(int step=0;step<=60;++step){const double alpha=double(step)/60;const auto u=sample_correspondence(plan,alpha);same_upload(sample_correspondence(fr,alpha),u);uploads(fr,u,alpha);}
        auto crossing=fr;for(auto& v:crossing.vertices){v.before_m.x-=200;v.after_m.x+=200;}const auto crossed=prepare_upload(crossing);check(crossed.status==MorphStatus::ready,"quantum-crossing plan");for(int step=0;step<=60;++step){const double alpha=double(step)/60;same_upload(sample_correspondence(crossing,alpha),sample_correspondence(crossed,alpha));}
        const auto snapshot=capture_snapshot(fr,sample_correspondence(plan,.5));const auto reversed=correspond(snapshot,fa);const auto retargeted=prepare_upload(reversed);check(retargeted.status==MorphStatus::ready,"retarget upload plan");for(double alpha:{0.,.5,1.})same_upload(sample_correspondence(reversed,alpha),sample_correspondence(retargeted,alpha));
        auto reject_plan=[](const MorphUploadPlan& p){check(p.status!=MorphStatus::ready&&p.vertices.empty()&&p.patches.empty()&&p.storage_bytes==0,"partial upload plan escaped");};auto reject_sample=[](const MorphUpload& u){check(u.status!=MorphStatus::ready&&u.patches.empty(),"partial planned upload escaped");};
        reject_plan(prepare_upload(fr,{},cancel.get_token()));reject_sample(sample_correspondence(plan,.5,{},cancel.get_token()));
        reject_sample(sample_correspondence(plan,std::numeric_limits<double>::quiet_NaN()));reject_sample(sample_correspondence(plan,1.1));
        auto bad=plan;bad.patches[0].indices[0]=999;reject_sample(sample_correspondence(bad,.5));
        bad=plan;bad.patches[0].canonical_vertices[0]=999;reject_sample(sample_correspondence(bad,.5));
        bad=plan;bad.patches[0].origin_m.x+=1;reject_sample(sample_correspondence(bad,.5));
        bad=plan;bad.patches[0].canonical_vertices.push_back(0);reject_sample(sample_correspondence(bad,.5));
        bad=plan;bad.vertices[0].after_m.x=std::numeric_limits<double>::quiet_NaN();reject_sample(sample_correspondence(bad,.5));
        auto broken=fr;broken.vertices[0].before_m.x=std::numeric_limits<double>::infinity();reject_plan(prepare_upload(broken));
        broken=fr;for(auto& v:broken.vertices){v.after_m=v.before_m;v.after_m.x=-v.before_m.x;}const auto fold=prepare_upload(broken);check(fold.status==MorphStatus::ready,"fold fixture starts valid");check(sample_correspondence(fold,.5).status==MorphStatus::invalid_geometry,"compiled midpoint fold was accepted");
        MorphUploadLimits strict;strict.global_error_m=1e-20;check(sample_correspondence(plan,.37,strict).status==sample_correspondence(fr,.37,strict).status&&sample_correspondence(plan,.37,strict).status==MorphStatus::upload_precision,"compiled precision rejection differs");
        std::cout<<"compiled uploads: 122 fractional/dynamic-quantum samples, retargets, precise reference agreement and failure contracts pass\n";return 0;
    }
    if(argc>1&&std::string(argv[1])=="--color-plan-tests"){
        const auto ca=fixture_colors(fa),cb=fixture_colors(fb);const auto initial=sample_correspondence(fr,0);const auto plan=prepare_colors(ca,cb,fr,initial);check(plan.status==MorphStatus::ready,"compiled fractional colors");
        for(int i=0;i<=60;++i){const auto u=sample_correspondence(fr,double(i)/60);const auto expected=sample_colors(ca,cb,fr,u),actual=sample_colors(plan,u);check(actual.status==MorphStatus::ready&&expected.patches==actual.patches&&expected.maximum_channel_error==actual.maximum_channel_error,"compiled fractional output differs from reference");}
        const auto midpoint=sample_correspondence(fr,.5);const auto snapshot=capture_snapshot(fr,midpoint);const auto midcolors=sample_colors(plan,midpoint);std::vector<MorphColorPatch> source;for(std::size_t i=0;i<snapshot.patches.size();++i)source.push_back({midcolors.patches[i],snapshot.patches[i].indices});const auto reversed=correspond(snapshot,fa);const auto back=sample_correspondence(reversed,0);const auto retarget_plan=prepare_colors(source,ca,reversed,back);check(retarget_plan.status==MorphStatus::ready,"compiled retarget color plan");
        for(double alpha:{0.,.5,1.}){const auto u=sample_correspondence(reversed,alpha);check(sample_colors(source,ca,reversed,u).patches==sample_colors(retarget_plan,u).patches,"compiled retarget colors changed");}
        auto reject_plan=[](const MorphColorPlan& p){check(p.status!=MorphStatus::ready&&p.patches.empty()&&p.storage_bytes==0,"partial color plan escaped");};
        auto reject_sample=[](const MorphColorUpload& p){check(p.status!=MorphStatus::ready&&p.patches.empty(),"partial compiled colors escaped");};
        reject_plan(prepare_colors(ca,cb,fr,initial,cancel.get_token()));reject_sample(sample_colors(plan,initial,cancel.get_token()));
        auto bad=plan;bad.patches[0].before[0][0]=std::numeric_limits<double>::quiet_NaN();reject_sample(sample_colors(bad,initial));
        bad=plan;bad.patches[0].after.pop_back();reject_sample(sample_colors(bad,initial));
        bad=plan;bad.patches[0].before[0][0]=256;reject_sample(sample_colors(bad,initial));
        auto wrong=initial;wrong.patches[0].indices[0]=999;reject_sample(sample_colors(plan,wrong));reject_plan(prepare_colors(ca,cb,fr,wrong));
        wrong=initial;wrong.patches[0].canonical_vertices[0]=999;reject_sample(sample_colors(plan,wrong));
        wrong=initial;wrong.alpha=2;reject_sample(sample_colors(plan,wrong));
        auto broken=fr;broken.triangles[0].after_weights[0][0]=std::numeric_limits<double>::infinity();reject_plan(prepare_colors(ca,cb,broken,initial));
        std::cout<<"compiled colors: 61 byte-exact fractional samples, retarget samples, bounded storage and rejection contracts pass\n";return 0;
    }
    if(argc>1&&(std::string(argv[1])=="--retirement-tests"||std::string(argv[1])=="--retirement-json")){
        const auto u=sample_correspondence(fr,1);const auto fc=fixture_colors(fb);const auto c=sample_colors(fixture_colors(fa),fc,fr,u);const Vec camera{2,2,6371500};
        const auto result=assess_retirement(fr,u,c,fb,fc,camera);check(result.status==MorphStatus::ready&&result.checked_triangles==10&&result.near_triangles==10,"completed fractional field retirement");
        auto rejected=[](const MorphRetirement& r,MorphStatus expected){check(r.status==expected,"wrong retirement rejection category");};
        auto wrong=u;wrong.alpha=.5;rejected(assess_retirement(fr,wrong,c,fb,fc,camera),MorphStatus::invalid_input);
        auto broken=fb;broken.patches[0].vertices[0].local_m.z+=1;rejected(assess_retirement(fr,u,c,broken,fc,camera),MorphStatus::endpoint_mismatch);
        auto bad_color=c;bad_color.patches[0][0][0]+=2;rejected(assess_retirement(fr,u,bad_color,fb,fc,camera),MorphStatus::attribute_mismatch);
        bad_color=c;bad_color.patches[0].pop_back();rejected(assess_retirement(fr,u,bad_color,fb,fc,camera),MorphStatus::invalid_input);
        auto bad_target_colors=fc;bad_target_colors[0].indices[0]=99;rejected(assess_retirement(fr,u,c,fb,bad_target_colors,camera),MorphStatus::invalid_input);
        rejected(assess_retirement(fr,u,c,fb,fc,camera,{},cancel.get_token()),MorphStatus::cancelled);
        rejected(assess_retirement(fr,u,c,fb,fc,{0,0,std::numeric_limits<double>::quiet_NaN()}),MorphStatus::invalid_input);
        auto wrong_common=fr;wrong_common.triangles[0].after_weights[0]={-1,1,1};rejected(assess_retirement(wrong_common,u,c,fb,fc,camera),MorphStatus::invalid_input);
        wrong_common=fr;wrong_common.vertices[0].after_m.x=std::numeric_limits<double>::quiet_NaN();rejected(assess_retirement(wrong_common,u,c,fb,fc,camera),MorphStatus::endpoint_mismatch);
        // No vertex is near the camera, but both large triangle fields cross its
        // neighborhood. A vertex-only near test would incorrectly accept 1 cm.
        auto wide=a;for(auto& v:wide.patches[0].vertices){v.local_m.x=(v.cube_key[0]-1)*5000.;v.local_m.y=(v.cube_key[1]-1)*5000.;v.local_m.z=0;}
        const auto common=correspond(wide,wide);auto wide_upload=sample_correspondence(common,1);check(wide_upload.status==MorphStatus::ready,"wide triangle upload");const auto wc=fixture_colors(wide);const auto wide_colors=sample_colors(wc,wc,common,wide_upload);
        wide_upload.patches[0].local_cm[0][2]+=1;const Vec eye{0,0,6371500};
        for(const auto& v:wide.patches[0].vertices)check(length(wide.patches[0].origin_m+v.local_m-eye)>1000,"near witness fixture unexpectedly has nearby vertex");
        const auto near=assess_retirement(common,wide_upload,wide_colors,wide,wc,eye);rejected(near,MorphStatus::upload_precision);check(near.near_triangles==2&&near.maximum_near_displacement_m>.009,"near triangle interior was ignored");
        const auto far=assess_retirement(common,wide_upload,wide_colors,wide,wc,{0,0,20000000});check(far.status==MorphStatus::ready&&far.near_triangles==0&&far.maximum_displacement_m>.009,"global displacement assessment");
        if(std::string(argv[1])=="--retirement-json"){
            std::cout<<"{\"fractional\":";print_retirement(fr,u,c,fb,fc,camera);std::cout<<",\"near_interior\":";print_retirement(common,wide_upload,wide_colors,wide,wc,eye);std::cout<<",\"far_control\":";print_retirement(common,wide_upload,wide_colors,wide,wc,{0,0,20000000});std::cout<<"}\n";return 0;
        }
        wide_upload.patches[0].local_cm[0][2]+=20;rejected(assess_retirement(common,wide_upload,wide_colors,wide,wc,{0,0,20000000}),MorphStatus::upload_precision);
        std::cout<<"retirement: fractional endpoint, full triangle-field bounds, near interior without nearby vertices, color bounds and failure contracts pass\n";return 0;
    }
    if(argc>1&&(std::string(argv[1])=="--retarget-tests"||std::string(argv[1])=="--retarget-json")){
        const auto upload=sample_correspondence(fr,.5);const auto snapshot=capture_snapshot(fr,upload);check(snapshot.status==MorphStatus::ready,snapshot.message.c_str());
        check(snapshot.patches[0].face==4,"snapshot lost face metadata");
        for(std::size_t i=0;i<upload.patches.size();++i)for(std::size_t j=0;j<upload.patches[i].local_cm.size();++j){const auto f=upload.patches[i].local_cm[j];check(length(snapshot.patches[i].vertices[j].local_m-Vec{f[0]*.01,f[1]*.01,f[2]*.01})==0,"snapshot recomputed instead of capturing actual float");}
        auto third=fa;third.patches[0].vertices[4].cube_key={3,1,1<<22};third.patches[0].vertices[4].local_m={3,1,8};
        const auto reverse=correspond(snapshot,fa),next=correspond(snapshot,third);witnesses(snapshot,fa,reverse);witnesses(snapshot,third,next);
        check(reverse.triangles.size()==10&&reverse.vertices.size()==8,"reverse snapshot overlay counts");check(next.triangles.size()==14&&next.vertices.size()==10,"third-target snapshot overlay counts");
        std::vector<MorphColorPatch> displayed;const auto current_color=sample_colors(fixture_colors(fa),fixture_colors(fb),fr,upload);check(current_color.status==MorphStatus::ready,"snapshot color source");
        for(std::size_t i=0;i<snapshot.patches.size();++i)displayed.push_back({current_color.patches[i],snapshot.patches[i].indices});
        for(double alpha:{0.,.25,.5,.75,1.}){const auto u=sample_correspondence(next,alpha);uploads(next,u,alpha);check(sample_colors(displayed,fixture_colors(third),next,u).status==MorphStatus::ready,"retarget display colors");}
        auto bad=snapshot;bad.patches[0].vertices[0].cube[0]="1/0";reject(correspond(bad,fa),MorphStatus::invalid_input);
        for(const auto* text:{"01","08","2/2","0/1","-0","1e2"," 1","1/-2","1/","x"}){bad=snapshot;bad.patches[0].vertices[0].cube[0]=text;reject(correspond(bad,fa),MorphStatus::invalid_input);}
        bad=snapshot;bad.patches[0].vertices[0].cube[0]=std::string(160,'9');reject(correspond(bad,fa),MorphStatus::arithmetic_capacity);
        bad=snapshot;bad.patches[0].face=6;reject(correspond(bad,fa),MorphStatus::invalid_input);
        bad=snapshot;bad.vertices++;reject(correspond(bad,fa),MorphStatus::invalid_input);
        bad=snapshot;bad.patches[0].indices[0]=999;reject(correspond(bad,fa),MorphStatus::invalid_input);
        bad=snapshot;bad.patches[0].vertices[0].local_m.x=std::numeric_limits<double>::quiet_NaN();reject(correspond(bad,fa),MorphStatus::invalid_input);
        limit={};limit.triangles=1;reject(correspond(snapshot,third,limit),MorphStatus::capacity);reject(correspond(snapshot,fa,{},cancel.get_token()),MorphStatus::cancelled);
        auto capture_reject=[](const MorphSnapshot& s){check(s.status!=MorphStatus::ready&&s.patches.empty()&&s.vertices==0&&s.triangles==0,"partial snapshot escaped");};
        auto wrong=upload;wrong.patches[0].indices[0]=999;capture_reject(capture_snapshot(fr,wrong));
        wrong=upload;wrong.patches[0].local_cm[0][0]=std::numeric_limits<float>::quiet_NaN();capture_reject(capture_snapshot(fr,wrong));
        wrong=upload;wrong.patches[0].indices.insert(wrong.patches[0].indices.end(),{0,1,2});capture_reject(capture_snapshot(fr,wrong));
        auto broken=fr;broken.regions[0].face=6;capture_reject(capture_snapshot(broken,upload));capture_reject(capture_snapshot(fr,upload,cancel.get_token()));
        // A second retarget uses another displayed state, including its rounding.
        const auto second_upload=sample_correspondence(next,.37);const auto second_snapshot=capture_snapshot(next,second_upload);check(second_snapshot.status==MorphStatus::ready,"second snapshot");const auto second=correspond(second_snapshot,fb);witnesses(second_snapshot,fb,second);
        if(std::string(argv[1])=="--retarget-tests"){std::cout<<"retarget: actual float snapshot, rational reverse/third-target overlay, repeated retarget, color continuity and rejection contracts pass\n";return 0;}
        std::cout<<"{\"reverse\":";print(reverse);std::cout<<",\"third_target\":";print(next);std::cout<<"}\n";return 0;
    }
    if(argc>1&&(std::string(argv[1])=="--color-tests"||std::string(argv[1])=="--color-json"||std::string(argv[1])=="--color-plan-json")){
        auto colors=fixture_colors;
        auto ca=colors(a),cb=colors(b);const std::array<std::uint8_t,4> red{10,200,30,220};for(int i=0;i<4;++i)ca[0].colors[i]=cb[0].colors[i]={red[i],0,0,255};
        for(double alpha:{0.,.25,.5,.75,1.}){const auto u=sample_correspondence(r,alpha);const auto c=sample_colors(ca,cb,r,u);check(c.status==MorphStatus::ready,c.message.c_str());
            for(std::size_t j=0;j<u.patches[0].canonical_vertices.size();++j){const auto& v=r.vertices[u.patches[0].canonical_vertices[j]];if(v.cube[0]=="1"&&v.cube[1]=="1")check(c.patches[0][j][0]==std::floor(20+190*alpha+.5),"displayed centre color must follow both original triangle fields");}}
        auto split=a;split.patches.push_back(split.patches[0]);split.patches[0].indices={0,1,2};split.patches[1].indices={0,2,3};auto discontinuous=colors(split);for(auto& c:discontinuous[0].colors)c={0,0,0,255};for(auto& c:discontinuous[1].colors)c={255,0,0,255};
        const auto sr=correspond(split,split);const auto su=sample_correspondence(sr,.5);const auto sc=sample_colors(discontinuous,discontinuous,sr,su);check(sc.status==MorphStatus::ready&&sc.patches.size()==2,"region-local attributes remain independent of shared geometry");
        for(std::size_t i=0;i<sc.patches.size();++i)for(auto c:sc.patches[i])check(c[0]==(sr.regions[i].before_patch?255:0),"existing patch color boundary changed");
        auto rejected=[](const MorphColorUpload& c,MorphStatus status){check(c.status==status,"wrong color rejection category");check(c.patches.empty(),"partial color data escaped failure");};
        const auto u=sample_correspondence(r,0);auto broken=r;broken.triangles[0].before_weights[0][0]=std::numeric_limits<double>::quiet_NaN();rejected(sample_colors(ca,cb,broken,u),MorphStatus::invalid_input);
        auto bad=ca;bad[0].colors.pop_back();rejected(sample_colors(bad,cb,r,u),MorphStatus::invalid_input);
        auto wrong=u;wrong.patches[0].indices.pop_back();rejected(sample_colors(ca,cb,r,wrong),MorphStatus::capacity);
        wrong=u;wrong.patches[0].indices[0]=999;rejected(sample_colors(ca,cb,r,wrong),MorphStatus::attribute_mismatch);
        wrong=u;wrong.alpha=std::numeric_limits<double>::quiet_NaN();rejected(sample_colors(ca,cb,r,wrong),MorphStatus::invalid_input);
        broken=r;broken.triangles[0].before_triangle=999;rejected(sample_colors(ca,cb,broken,u),MorphStatus::invalid_input);
        broken=r;bool changed=false;for(auto& t:broken.triangles){for(int k=0;k<3;++k)if(!changed&&r.vertices[t.vertices[k]].cube[0]=="1"&&r.vertices[t.vertices[k]].cube[1]=="1"){t.before_weights[k]={1,0,0};changed=true;}}rejected(sample_colors(ca,cb,broken,u),MorphStatus::attribute_mismatch);
        rejected(sample_colors(ca,cb,r,u,cancel.get_token()),MorphStatus::cancelled);
        auto fca=colors(fa),fcb=colors(fb);fcb[0].colors[4]={231,7,113,255};
        if(std::string(argv[1])=="--color-tests"){for(double alpha:{0.,.25,.5,.75,1.})check(sample_colors(fca,fcb,fr,sample_correspondence(fr,alpha)).status==MorphStatus::ready,"fractional color upload");std::cout<<"display color: endpoint field, patch-boundary preservation, fractional witnesses and eight rejections pass\n";return 0;}
        auto print_color=[](const auto& c){std::cout<<'['<<int(c[0])<<','<<int(c[1])<<','<<int(c[2])<<','<<int(c[3])<<']';};
        std::cout<<std::setprecision(17)<<"{\"correspondence\":";print(fr);std::cout<<",\"before_colors\":[";for(std::size_t i=0;i<fca[0].colors.size();++i){if(i)std::cout<<',';print_color(fca[0].colors[i]);}
        std::cout<<"],\"after_colors\":[";for(std::size_t i=0;i<fcb[0].colors.size();++i){if(i)std::cout<<',';print_color(fcb[0].colors[i]);}std::cout<<"],\"samples\":[";
        bool first=true;for(double alpha:{0.,.25,.5,.75,1.}){const auto upload=sample_correspondence(fr,alpha);const auto c=std::string(argv[1])=="--color-plan-json"?sample_colors(prepare_colors(fca,fcb,fr,upload),upload):sample_colors(fca,fcb,fr,upload);check(c.status==MorphStatus::ready,c.message.c_str());if(!first)std::cout<<',';first=false;
            std::cout<<"{\"alpha\":"<<alpha<<",\"maximum_channel_error\":"<<c.maximum_channel_error<<",\"vertices\":[";for(std::size_t i=0;i<c.patches[0].size();++i){if(i)std::cout<<',';std::cout<<"{\"id\":"<<upload.patches[0].canonical_vertices[i]<<",\"color\":";print_color(c.patches[0][i]);std::cout<<'}';}std::cout<<"]}";}
        std::cout<<"]}\n";return 0;
    }
    if(argc>1&&(std::string(argv[1])=="--upload-json"||std::string(argv[1])=="--upload-plan-json")){
        std::cout<<std::setprecision(17)<<"{\"correspondence\":";print(fr);std::cout<<",\"samples\":[";
        bool first=true;for(double alpha:{0.,.25,.5,.75,1.}){auto u=std::string(argv[1])=="--upload-plan-json"?sample_correspondence(prepare_upload(fr),alpha):sample_correspondence(fr,alpha);uploads(fr,u,alpha);if(!first)std::cout<<',';first=false;
            std::cout<<"{\"alpha\":"<<alpha<<",\"maximum_error_m\":"<<u.maximum_error_m<<",\"patches\":[";
            for(std::size_t i=0;i<u.patches.size();++i){if(i)std::cout<<',';const auto& p=u.patches[i];std::cout<<"{\"origin_m\":["<<p.origin_m.x<<','<<p.origin_m.y<<','<<p.origin_m.z<<"],\"vertices\":[";
                for(std::size_t j=0;j<p.local_cm.size();++j){if(j)std::cout<<',';auto f=p.local_cm[j];std::cout<<'['<<p.canonical_vertices[j]<<','<<f[0]<<','<<f[1]<<','<<f[2]<<']';}
                std::cout<<"],\"indices\":[";for(std::size_t j=0;j<p.indices.size();++j){if(j)std::cout<<',';std::cout<<p.indices[j];}std::cout<<"]}";}
            std::cout<<"]}";}
        std::cout<<"]}\n";return 0;
    }
    if(argc>1&&std::string(argv[1])=="--upload-tests"){
        for(double alpha:{0.,.25,.5,.75,1.}){uploads(r,sample_correspondence(r,alpha),alpha);uploads(fr,sample_correspondence(fr,alpha),alpha);}
        auto rejected=[](const MorphUpload& u,MorphStatus status){check(u.status==status,"incorrect upload rejection");check(u.patches.empty(),"partial upload escaped failure");};
        rejected(sample_correspondence(r,-.1),MorphStatus::invalid_input);rejected(sample_correspondence(r,1.1),MorphStatus::invalid_input);
        rejected(sample_correspondence(r,std::numeric_limits<double>::quiet_NaN()),MorphStatus::invalid_input);
        MorphUploadLimits tight;tight.global_error_m=1e-12;rejected(sample_correspondence(fr,.3,tight),MorphStatus::upload_precision);
        tight.global_error_m=0;rejected(sample_correspondence(r,.5,tight),MorphStatus::invalid_input);
        auto broken=r;broken.triangles[0].region=999;rejected(sample_correspondence(broken,.5),MorphStatus::invalid_input);
        broken=r;broken.triangles[0].vertices[0]=999;rejected(sample_correspondence(broken,.5),MorphStatus::invalid_input);
        broken=r;broken.vertices[0].before_m.x=std::numeric_limits<double>::quiet_NaN();rejected(sample_correspondence(broken,.5),MorphStatus::invalid_input);
        broken=r;broken.vertices.push_back(broken.vertices[0]);rejected(sample_correspondence(broken,.5),MorphStatus::invalid_input);
        broken=r;std::swap(broken.triangles[0].vertices[1],broken.triangles[0].vertices[2]);rejected(sample_correspondence(broken,.5),MorphStatus::invalid_geometry);
        broken=r;for(auto& v:broken.vertices)v.before_m=broken.vertices[0].before_m;rejected(sample_correspondence(broken,0),MorphStatus::invalid_geometry);
        rejected(sample_correspondence(r,.5,{},cancel.get_token()),MorphStatus::cancelled);
        std::cout<<"intermediate uploads: ten fixture samples preserve topology, exact shared float positions and precision; twelve rejection cases return no partial geometry\n";return 0;
    }
    if(argc>1&&std::string(argv[1])=="--json")print(r);
    else if(argc>1&&std::string(argv[1])=="--rational-json")print(fr);
    else std::cout<<"morph correspondence: exact endpoints, reversal, unchanged topology, deterministic witnesses and thirteen failure cases passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
