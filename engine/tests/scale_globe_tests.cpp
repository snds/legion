#include "planet/scale_globe.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <set>
#include <map>
#include <array>
#include <algorithm>
using namespace planet::scale;
void check(bool b,const char* m) {if(!b)throw std::runtime_error(m);}
int main(){try {
    const auto north=position(90,0,1000);check(std::abs(length(north)-radius_m-1000)<1e-8,"true radius");
    const auto s=sample({0,0,1});check(std::isfinite(s.height_m),"finite landmark");
    bool invalid_pose=false;try{position(0,1e308,0);}catch(const std::invalid_argument&){invalid_pose=true;}
    check(invalid_pose,"reject longitude overflow before trigonometry");
    const double crater_rim=sample(unit(position(90-16000/radius_m*180/3.141592653589793,0,0))).height_m;
    check(crater_rim>s.height_m+500,"reference crater rim exceeds floor by 500 metres");
    int runs=0;double worst=0;
    for(const auto cam:{position(90,0,20000000),position(90,0,1000),position(0,45,3000),position(35.264389682754654,45,2000),position(-90,0,3000),position(0,180,3000),position(0,0,1000),position(-35.26438968,-135,2000)}) {
        const auto a=build(cam,16,384);const auto b=build(cam,16,384);
        check(a.patches.size()<=384 && a.patches.size()>=6,"bounded leaves");
        check(a.vertices==b.vertices && a.triangles==b.triangles,"deterministic topology");
        std::set<int> faces;double area=0;
        using Key=std::array<int,3>;
        std::map<std::pair<Key,Key>,std::pair<int,int>> edges;
        std::map<Key,Vec> shared;double near_error=0;
        for(std::size_t p=0;p<a.patches.size();++p){
            const auto& patch=a.patches[p];faces.insert(patch.tile.face);
            area+=std::ldexp(1.0,-2*patch.tile.level);
            check(patch.tile==b.patches[p].tile,"deterministic partition");
            check(patch.indices.size()%3==0,"whole triangles");
            for(auto id:patch.indices)check(id<patch.vertices.size(),"bounded index");
            for(const auto& v:patch.vertices){
                // Independently reproduce actual native origin cm + GPU float local cm.
                const Vec local_cm={double(float(v.local_m.x*100)),double(float(v.local_m.y*100)),double(float(v.local_m.z*100))};
                const auto world_cm=patch.origin_m*100+local_cm;const auto world=world_cm*(1.0/100);
                check(std::isfinite(length(world)),"finite world position");check(std::abs(length(world)-radius_m)<10000,"bounded physical relief");
                if(auto it=shared.find(v.cube_key);it!=shared.end()) {
                    check(world_cm.x==it->second.x&&world_cm.y==it->second.y&&world_cm.z==it->second.z,"identical shared uploaded world centimetres");
                }else shared[v.cube_key]=world_cm;
                const auto d=unit({double(v.cube_key[0]),double(v.cube_key[1]),double(v.cube_key[2])});
                const double error=length(world-d*(radius_m+sample(d).height_m));
                check(error<1.0,"global upload position within one metre of authored surface");
                if(length(world-cam)<100000){near_error=std::max(near_error,error);check(error<0.02,"near upload position within two centimetres of authored surface");}
                const auto& next=b.patches[p].vertices[&v-patch.vertices.data()];
                check(v.local_m.x==next.local_m.x&&v.local_m.y==next.local_m.y&&v.local_m.z==next.local_m.z,"deterministic uploaded position");
            }
            for(std::size_t n=0;n<patch.indices.size();n+=3)for(int e=0;e<3;++e){
                auto x=patch.vertices[patch.indices[n+e]].cube_key,y=patch.vertices[patch.indices[n+(e+1)%3]].cube_key;
                check(x!=y,"nondegenerate edge");const int sign=x<y?1:-1;if(y<x)std::swap(x,y);
                auto& entry=edges[{x,y}];entry.first++;entry.second+=sign;
            }
        }
        check(faces.size()==6 && std::abs(area-6)<1e-12,"all six faces completely covered");
        for(const auto& [edge,count]:edges) { (void)edge;check(count.first==2&&count.second==0,"closed oriented manifold, no T-junctions or cube seam holes"); }
        std::cout<<"fixture "<<runs<<": max near upload error "<<near_error<<" m, global "<<a.max_upload_error_m<<" m\n";
        const auto ray=probe_transition(a,a,unit(cam)*(radius_m+20000),{unit(cam)*(-1)},50000)[0];
        check(ray.before.hit&&ray.after.hit&&ray.before.distance_m==ray.after.distance_m,"radial fixture ray stays on the near surface");
        worst=std::max(worst,a.max_upload_error_m);++runs;
    }
    for(const auto limits: {std::pair{0,6},std::pair{18,768}}){
        const auto m=build(position(0,45,10),limits.first,limits.second);
        std::map<std::array<int,3>,Vec> shared;
        for(const auto& p:m.patches)for(const auto& v:p.vertices){
            const auto cm=p.origin_m*100+Vec{double(float(v.local_m.x*100)),double(float(v.local_m.y*100)),double(float(v.local_m.z*100))};
            if(auto i=shared.find(v.cube_key);i!=shared.end())check(cm.x==i->second.x&&cm.y==i->second.y&&cm.z==i->second.z,"limit fixture exact native seams");
            else shared.emplace(v.cube_key,cm);
        }
        check(m.max_upload_error_m<1.0,"limit fixture global position precision");
    }
    // Reordering must retain the actual matching component; any changed upload input
    // (especially neighbour-dependent indices) must force a fresh component.
    auto original=build(position(89.85,0,500));auto changed=original;
    std::reverse(changed.patches.begin(),changed.patches.end());
    auto reuse=reusable_patches(original,changed);
    for(std::size_t i=0;i<reuse.size();++i)check(reuse[i]==int(reuse.size()-i-1),"reuse follows tile rather than array order");
    auto mutation=[&](auto mutate){auto m=original;mutate(m.patches[0]);auto r=reusable_patches(original,m);check(r[0]==-1,"modified upload geometry cannot reuse");check(r[1]==1,"unmodified neighbour retained");};
    mutation([](auto& p){p.origin_m.x+=1;});
    mutation([](auto& p){p.vertices[0].local_m.x+=1;});
    mutation([](auto& p){p.vertices[0].normal.x+=.01;});
    mutation([](auto& p){p.vertices[0].color[0]+=.01f;});
    mutation([](auto& p){p.vertices[0].cube_key[0]+=1;});
    mutation([](auto& p){std::swap(p.indices[0],p.indices[1]);});
    mutation([](auto& p){p.vertices.pop_back();});
    Mesh empty;for(int id:reusable_patches(empty,original))check(id==-1,"cold build has no resident reuse");
    bool rejected=false;try{build({0,0,0});}catch(const std::invalid_argument&){rejected=true;}check(rejected,"reject invalid camera");
    std::cout<<"scale globe: "<<runs<<" orbit/landing/edge/corner/pole/opposite fixtures passed; max global upload error "<<worst<<" m (far patches included)\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
