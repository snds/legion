#include "planet/scale_globe.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace planet::scale;
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
Mesh plane(double z,Vec offset={}){Mesh m;Patch p;p.origin_m=offset;for(Vec v:{Vec{-2,-2,z},Vec{2,-2,z},Vec{2,2,z},Vec{-2,2,z}}){Vertex x{};x.local_m=v;p.vertices.push_back(x);}p.indices={0,1,2,0,2,3};m.patches.push_back(p);return m;}
int main(){try{
 auto a=plane(0),b=plane(2);auto r=probe_transition(a,b,{0,0,10},{{0,0,-2}},100)[0];
 check(r.before.hit&&r.after.hit&&r.before.distance_m==10&&r.after.distance_m==8,"analytic plane jump and normalized ray");
 auto unchanged=probe_transition(a,a,{1,1,10},{{0,0,-1}},100)[0];check(unchanged.before.distance_m==unchanged.after.distance_m,"shared diagonal unchanged");
 auto backwards=probe_transition(a,b,{0,0,-10},{{0,0,1}},100)[0];check(backwards.before.distance_m==10&&backwards.after.distance_m==12,"two sided surface");
 auto miss=probe_transition(a,b,{3,0,10},{{0,0,-1}},100)[0];check(!miss.before.hit&&!miss.after.hit,"outside bounds miss");
 check(!probe_transition(a,b,{0,0,10},{{0,0,1}},100)[0].before.hit,"behind ray rejected");
 check(!probe_transition(a,b,{0,0,10},{{1,0,0}},100)[0].before.hit,"parallel ray misses");
 check(!probe_transition(a,b,{0,0,10},{{0,0,-1}},9)[0].before.hit,"distance limit");
 Mesh empty;check(!probe_transition(empty,b,{0,0,10},{{0,0,-1}},100)[0].before.hit,"missing surface is a miss");
 auto near=plane(5);a.patches.push_back(near.patches[0]);check(probe_transition(a,a,{0,0,10},{{0,0,-1}},100)[0].before.distance_m==5,"nearest triangle across patches");
 Vec offset{6371000,-6371000,1000000};auto translated=probe_transition(plane(0,offset),plane(2,offset),offset+Vec{0,0,10},{{0,0,-1}},100)[0];check(translated.before.distance_m==10&&translated.after.distance_m==8,"planetary translated origin");
 auto reject=[](auto f){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error("invalid probe accepted");};
 reject([&]{probe_transition(a,b,{0,0,10},{{0,0,0}},100);});
 reject([&]{probe_transition(a,b,{0,0,10},std::vector<Vec>(46,{0,0,-1}),100);});
 reject([&]{probe_transition(a,b,{0,0,10},{{0,0,-1}},-1);});
 reject([&]{auto bad=b;bad.patches[0].indices[0]=99;probe_transition(a,bad,{0,0,10},{{0,0,-1}},100);});
 reject([&]{auto bad=b;bad.patches[0].vertices[0].local_m.x=std::numeric_limits<double>::quiet_NaN();probe_transition(a,bad,{0,0,10},{{0,0,-1}},100);});
 auto globe=build(position(0,0,1000));
 // Regression: the original uploaded four-patch junction leaked this ray.
 // Close it through shared geometry, with intersection tolerances unchanged.
 auto seam=probe_transition(globe,globe,position(0,0,10000),{{-1,0,0}},50000)[0];
 check(seam.before.hit&&seam.after.hit&&seam.before.distance_m==seam.after.distance_m,"uploaded junction is closed");
 auto hits=probe_transition(globe,globe,position(0,0,10000)+Vec{0,.001,.001},{{-1,0,0}},50000)[0];check(hits.before.hit&&hits.after.hit&&hits.before.distance_m==hits.after.distance_m,"real unchanged globe zero jump");
 const auto single=query_surface(plane(0,offset),offset+Vec{0,0,10},{{0,0,-2},{0,0,1}},100);
 check(single.size()==2&&single[0].hit&&single[0].distance_m==10&&!single[1].hit,"single published surface hit and miss");
 auto junction=query_surface(globe,position(0,0,10000),{{-1,0,0}},50000)[0];
 check(junction.hit&&junction.distance_m==seam.before.distance_m,"single query agrees at exact shared junction");
 check(!query_surface(empty,{0,0,10},{{0,0,-1}},100)[0].hit,"unavailable surface stays a miss");
 reject([&]{query_surface(a,{0,0,10},{},100);});
 reject([&]{query_surface(a,{0,0,10},{{0,0,0}},100);});
 reject([&]{query_surface(a,{0,0,10},std::vector<Vec>(46,{0,0,-1}),100);});
 reject([&]{query_surface(a,{0,0,10},{{0,0,-1}},std::numeric_limits<double>::infinity());});
 std::cout<<"transition probe: analytic planes, nearest hit, edge, miss, translated origin, unchanged globe and five invalid inputs passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
