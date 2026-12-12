#include "planet/scale_morph.hpp"
#include <boost/multiprecision/cpp_int.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <unordered_map>
#include <stdexcept>

namespace planet::scale {
namespace {
using Backend=boost::multiprecision::cpp_int_backend<512,512,boost::multiprecision::signed_magnitude,boost::multiprecision::checked,void>;
using Rational=boost::multiprecision::number<boost::multiprecision::rational_adaptor<Backend>,boost::multiprecision::et_off>;
using Point=std::array<Rational,2>;
using IntegerPoint=std::array<int,2>;
using Key=std::array<Rational,3>;
struct KeyHash {
    std::size_t operator()(const Key& key) const {
        std::size_t h=0;for(const auto& x:key)h^=std::hash<Rational>{}(x)+0x9e3779b9+(h<<6)+(h>>2);return h;
    }
};
constexpr int Q=1<<22;
struct Failure { MorphStatus status; const char* message; };
struct Triangle {
    std::array<IntegerPoint,3> points;
    std::array<std::uint32_t,3> indices;
    std::array<int,4> box;
    std::int64_t area;
};
Rational orient(const Point& a,const Point& b,const Point& c){return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);}
std::int64_t orient(const IntegerPoint& a,const IntegerPoint& b,const IntegerPoint& c){return std::int64_t(b[0]-a[0])*(c[1]-a[1])-std::int64_t(b[1]-a[1])*(c[0]-a[0]);}
Rational orient(const IntegerPoint& a,const IntegerPoint& b,const Point& c){return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);}
bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
std::array<int,2> axes(int face){const int fixed=face/2;return fixed==0?std::array<int,2>{1,2}:fixed==1?std::array<int,2>{0,2}:std::array<int,2>{0,1};}
std::vector<std::vector<Triangle>> prepare(const Mesh& mesh,std::stop_token stop){
    if(mesh.patches.empty()||mesh.patches.size()>384)throw Failure{MorphStatus::invalid_input,"expected 1..384 patches"};
    std::vector<std::vector<Triangle>> out;std::uint64_t total=0,vertices=0;
    for(const auto& p:mesh.patches){
        if(stop.stop_requested())throw Failure{MorphStatus::cancelled,"correspondence cancelled during validation"};
        if(p.tile.face<0||p.tile.face>5||p.tile.level<0||p.tile.level>18||!finite(p.origin_m)||length(p.origin_m)>2e8||p.vertices.empty()||p.vertices.size()>100000||p.indices.empty()||p.indices.size()%3||p.indices.size()>600000)
            throw Failure{MorphStatus::invalid_input,"invalid morph patch"};
        total+=p.indices.size()/3;vertices+=p.vertices.size();if(total>400000||vertices>200000)throw Failure{MorphStatus::capacity,"input geometry capacity exceeded"};
        const auto ax=axes(p.tile.face);
        for(const auto& v:p.vertices){
            if(!finite(v.local_m)||length(v.local_m)>2e8||v.cube_key[p.tile.face/2]!=(p.tile.face%2?-Q:Q))throw Failure{MorphStatus::invalid_input,"invalid cube-face vertex"};
            for(auto x:v.cube_key)if(x< -Q||x>Q)throw Failure{MorphStatus::invalid_input,"cube coordinate outside domain"};
        }
        std::vector<Triangle> ts;ts.reserve(p.indices.size()/3);
        for(std::size_t i=0;i<p.indices.size();i+=3){
            if((i%768)==0&&stop.stop_requested())throw Failure{MorphStatus::cancelled,"correspondence cancelled during preparation"};
            Triangle t; t.box={Q,Q,-Q,-Q};
            for(int k=0;k<3;++k){const auto id=p.indices[i+k];if(id>=p.vertices.size())throw Failure{MorphStatus::invalid_input,"invalid triangle index"};t.indices[k]=id;
                for(int d=0;d<2;++d){const int x=p.vertices[id].cube_key[ax[d]];t.points[k][d]=x;t.box[d]=std::min(t.box[d],x);t.box[d+2]=std::max(t.box[d+2],x);}}
            t.area=orient(t.points[0],t.points[1],t.points[2]);
            if(t.area==0)throw Failure{MorphStatus::invalid_input,"degenerate parameter triangle"};
            if(t.area<0){std::swap(t.points[1],t.points[2]);std::swap(t.indices[1],t.indices[2]);t.area=-t.area;}
            ts.push_back(std::move(t));
        }
        out.push_back(std::move(ts));
    }
    return out;
}
struct RationalTriangle {
    std::array<Point,3> points;
    std::array<std::uint32_t,3> indices;
    std::array<int,4> box;
    Rational area;
};
int patch_face(const Patch& p){return p.tile.face;}
int patch_face(const MorphSnapshotPatch& p){return p.face;}
int patch_level(const Patch& p){return p.tile.level;}
int patch_level(const MorphSnapshotPatch& p){return p.level;}
Rational coordinate(const std::string& text){
    if(text.empty()||text.size()>320)throw Failure{MorphStatus::invalid_input,"invalid rational coordinate length"};
    // Decimal integers or reduced fractions only; no whitespace, exponents or
    // base prefixes. Validate grammar before invoking the checked backend.
    std::size_t i=text[0]=='-'?1:0;const auto first=i;
    while(i<text.size()&&text[i]>='0'&&text[i]<='9')++i;
    if(i==first||(i-first>1&&text[first]=='0'))throw Failure{MorphStatus::invalid_input,"invalid rational numerator"};
    if(i<text.size()){
        if(text[i++]!='/')throw Failure{MorphStatus::invalid_input,"invalid rational separator"};
        const auto denominator=i;while(i<text.size()&&text[i]>='0'&&text[i]<='9')++i;
        if(i==denominator||text[denominator]=='0')throw Failure{MorphStatus::invalid_input,"invalid rational denominator"};
    }
    if(i!=text.size())throw Failure{MorphStatus::invalid_input,"invalid rational coordinate"};
    Rational x(text);
    if(x.str()!=text||x< -Q||x>Q)throw Failure{MorphStatus::invalid_input,"noncanonical or out-of-domain rational coordinate"};
    return x;
}
std::vector<std::vector<RationalTriangle>> prepare(const MorphSnapshot& mesh,std::stop_token stop){
    if(mesh.status!=MorphStatus::ready||mesh.patches.empty()||mesh.patches.size()>768)throw Failure{MorphStatus::invalid_input,"expected ready snapshot with 1..768 regions"};
    std::vector<std::vector<RationalTriangle>> out;std::uint64_t total=0,vertices=0;
    for(const auto& p:mesh.patches){
        if(stop.stop_requested())throw Failure{MorphStatus::cancelled,"snapshot correspondence cancelled"};
        if(p.face<0||p.face>5||p.level<0||p.level>18||!finite(p.origin_m)||length(p.origin_m)>2e8||p.vertices.empty()||p.vertices.size()>100000||p.indices.empty()||p.indices.size()%3||p.indices.size()>600000)
            throw Failure{MorphStatus::invalid_input,"invalid snapshot patch"};
        total+=p.indices.size()/3;vertices+=p.vertices.size();if(total>400000||vertices>200000)throw Failure{MorphStatus::capacity,"snapshot input geometry capacity exceeded"};
        const auto ax=axes(p.face);std::vector<Point> points;points.reserve(p.vertices.size());
        for(const auto& v:p.vertices){
            if((points.size()&255)==0&&stop.stop_requested())throw Failure{MorphStatus::cancelled,"snapshot coordinate validation cancelled"};
            if(!finite(v.local_m)||length(v.local_m)>2e8)throw Failure{MorphStatus::invalid_input,"invalid snapshot position"};
            const Key key{coordinate(v.cube[0]),coordinate(v.cube[1]),coordinate(v.cube[2])};
            if(key[p.face/2]!=(p.face%2?-Q:Q))throw Failure{MorphStatus::invalid_input,"snapshot vertex on wrong face"};
            points.push_back({key[ax[0]],key[ax[1]]});
        }
        std::vector<RationalTriangle> ts;ts.reserve(p.indices.size()/3);std::vector<bool> used(points.size());
        for(std::size_t i=0;i<p.indices.size();i+=3){
            if((i%768)==0&&stop.stop_requested())throw Failure{MorphStatus::cancelled,"snapshot triangle preparation cancelled"};
            RationalTriangle t;t.box={Q,Q,-Q,-Q};
            for(int k=0;k<3;++k){const auto id=p.indices[i+k];if(id>=points.size())throw Failure{MorphStatus::invalid_input,"invalid snapshot triangle index"};t.indices[k]=id;t.points[k]=points[id];used[id]=true;
                for(int d=0;d<2;++d){const auto& x=t.points[k][d];int low=x.convert_to<int>(),high=low;if(Rational(low)>x)--low;if(Rational(high)<x)++high;t.box[d]=std::min(t.box[d],low);t.box[d+2]=std::max(t.box[d+2],high);}}
            t.area=orient(t.points[0],t.points[1],t.points[2]);if(t.area==0)throw Failure{MorphStatus::invalid_input,"degenerate snapshot parameter triangle"};
            if(t.area<0){std::swap(t.points[1],t.points[2]);std::swap(t.indices[1],t.indices[2]);t.area=-t.area;}
            ts.push_back(std::move(t));
        }
        if(!std::all_of(used.begin(),used.end(),[](bool b){return b;}))throw Failure{MorphStatus::invalid_input,"unused snapshot vertex"};
        out.push_back(std::move(ts));
    }
    if(mesh.vertices!=vertices||mesh.triangles!=total)throw Failure{MorphStatus::invalid_input,"snapshot counts differ from geometry"};
    return out;
}
template<class A,class B> std::vector<Point> clip(const A& a,const B& b){
    std::vector<Point> poly;poly.reserve(6);for(const auto& p:a.points)poly.push_back({p[0],p[1]});
    bool same=true;for(int k=0;k<3;++k)for(int d=0;d<2;++d)same=same&&a.points[k][d]==b.points[k][d];if(same)return poly;
    for(int e=0;e<3;++e){
        std::vector<Point> next;
        auto add=[&](const Point& p){if(next.empty()||next.back()!=p)next.push_back(p);};
        for(std::size_t i=0;i<poly.size();++i){const auto& p=poly[i];const auto& q=poly[(i+1)%poly.size()];
            const Rational dp=orient(b.points[e],b.points[(e+1)%3],p),dq=orient(b.points[e],b.points[(e+1)%3],q);
            if(dp>=0)add(p);
            if((dp<0&&dq>0)||(dp>0&&dq<0)){const Rational t=dp/(dp-dq);add({p[0]+t*(q[0]-p[0]),p[1]+t*(q[1]-p[1])});}
        }
        if(next.size()>1&&next.front()==next.back())next.pop_back();
        poly=std::move(next);if(poly.size()<3)return {};
    }
    return poly;
}
template<class T> std::array<double,3> weights(const Point& p,const T& t){
    for(int i=0;i<3;++i)if(p[0]==t.points[i][0]&&p[1]==t.points[i][1]){std::array<double,3> w{};w[i]=1;return w;}
    const std::array<Rational,3> w{orient(t.points[1],t.points[2],p)/t.area,orient(t.points[2],t.points[0],p)/t.area,orient(t.points[0],t.points[1],p)/t.area};
    if(w[0]+w[1]+w[2]!=1||std::min({w[0],w[1],w[2]})<0)throw Failure{MorphStatus::coverage,"invalid barycentric witness"};
    return {w[0].convert_to<double>(),w[1].convert_to<double>(),w[2].convert_to<double>()};
}
template<class P,class T> Vec endpoint(const P& p,const T& t,const std::array<double,3>& w){
    const Vec a=p.vertices[t.indices[0]].local_m,b=p.vertices[t.indices[1]].local_m,c=p.vertices[t.indices[2]].local_m;
    return p.origin_m+a+(b-a)*w[1]+(c-a)*w[2];
}
bool overlaps(const std::array<int,4>& a,const std::array<int,4>& b){return a[0]<b[2]&&b[0]<a[2]&&a[1]<b[3]&&b[1]<a[3];}
template<class Source> MorphCorrespondence do_correspond(const Source& before,const Mesh& after,MorphLimits limits,std::stop_token stop){
    MorphCorrespondence out;const auto start=std::chrono::steady_clock::now();
    try{
        if(!limits.vertices||limits.vertices>200000||!limits.triangles||limits.triangles>400000||!limits.pair_tests||limits.pair_tests>64000000||!limits.intersections||limits.intersections>1000000)
            throw Failure{MorphStatus::invalid_input,"invalid correspondence limits"};
        if(stop.stop_requested())throw Failure{MorphStatus::cancelled,"correspondence cancelled"};
        if(!finite(after.camera_m))throw Failure{MorphStatus::invalid_input,"invalid captured target camera"};
        auto a=prepare(before,stop);auto b=prepare(after,stop);
        out.target_camera_m=after.camera_m;
        std::vector<std::vector<Rational>> ca,cb;
        for(const auto& ts:a)ca.emplace_back(ts.size());for(const auto& ts:b)cb.emplace_back(ts.size());
        std::unordered_map<Key,std::uint32_t,KeyHash> shared;
        shared.reserve(std::min<std::uint64_t>(limits.vertices,before.vertices+after.vertices));
        for(std::size_t pa=0;pa<a.size();++pa)for(std::size_t pb=0;pb<b.size();++pb){
            const int face=patch_face(before.patches[pa]);if(face!=after.patches[pb].tile.face)continue;
            const auto ax=axes(face);
            std::array<int,4> ba{Q,Q,-Q,-Q},bb=ba;
            auto merge=[](auto& box,const auto& ts){for(const auto& t:ts)for(int d=0;d<2;++d){box[d]=std::min(box[d],t.box[d]);box[d+2]=std::max(box[d+2],t.box[d+2]);}};
            merge(ba,a[pa]);merge(bb,b[pb]);if(!overlaps(ba,bb))continue;
            const auto region=static_cast<std::uint32_t>(out.regions.size());bool region_added=false;
            for(std::size_t ta=0;ta<a[pa].size();++ta)for(std::size_t tb=0;tb<b[pb].size();++tb){
                if(++out.pair_tests>limits.pair_tests)throw Failure{MorphStatus::capacity,"triangle-pair budget exceeded"};
                if((out.pair_tests&255)==0&&stop.stop_requested())throw Failure{MorphStatus::cancelled,"correspondence cancelled"};
                const auto& x=a[pa][ta];const auto& y=b[pb][tb];if(!overlaps(x.box,y.box))continue;
                if(++out.intersections>limits.intersections)throw Failure{MorphStatus::capacity,"intersection budget exceeded"};
                auto poly=clip(x,y);
                for(std::size_t k=1;k+1<poly.size();++k){
                    std::array<Point,3> points{poly[0],poly[k],poly[k+1]};const Rational area=orient(points[0],points[1],points[2]);if(area==0)continue;
                    if(area<0)throw Failure{MorphStatus::coverage,"reversed overlay triangle"};
                    if(out.triangles.size()==limits.triangles)throw Failure{MorphStatus::capacity,"output triangle budget exceeded"};
                    if(!region_added){
                        if(out.regions.size()==768)throw Failure{MorphStatus::capacity,"intermediate region budget exceeded"};
                        const auto& origin=patch_level(before.patches[pa])>after.patches[pb].tile.level?before.patches[pa].origin_m:after.patches[pb].origin_m;
                        out.regions.push_back({origin,static_cast<std::uint32_t>(pa),static_cast<std::uint32_t>(pb),face,std::max(patch_level(before.patches[pa]),after.patches[pb].tile.level)});region_added=true;
                    }
                    ca[pa][ta]+=area;cb[pb][tb]+=area;
                    MorphTriangle t;t.before_patch=pa;t.before_triangle=ta;t.after_patch=pb;t.after_triangle=tb;t.region=region;
                    for(int v=0;v<3;++v){
                        Key key;key[face/2]=(face%2?-Q:Q);key[ax[0]]=points[v][0];key[ax[1]]=points[v][1];
                        auto wa=weights(points[v],x),wb=weights(points[v],y);
                        const Vec ea=endpoint(before.patches[pa],x,wa),eb=endpoint(after.patches[pb],y,wb);
                        auto it=shared.find(key);
                        if(it==shared.end()){
                            if(out.vertices.size()==limits.vertices)throw Failure{MorphStatus::capacity,"output vertex budget exceeded"};
                            MorphVertex vertex;for(int d=0;d<3;++d)vertex.cube[d]=key[d].str();vertex.before_m=ea;vertex.after_m=eb;
                            auto id=static_cast<std::uint32_t>(out.vertices.size());out.vertices.push_back(std::move(vertex));it=shared.emplace(std::move(key),id).first;
                        }else{
                            const auto& prior=out.vertices[it->second];const double error=std::max(length(prior.before_m-ea),length(prior.after_m-eb));out.maximum_shared_endpoint_difference_m=std::max(out.maximum_shared_endpoint_difference_m,error);
                            if(error>1e-7)throw Failure{MorphStatus::endpoint_mismatch,"shared endpoint reconstruction differs"};
                        }
                        t.vertices[v]=it->second;
                        // Public witnesses always address original input index order.
                        for(int n=0;n<3;++n){const auto ia=before.patches[pa].indices[ta*3+n],ib=after.patches[pb].indices[tb*3+n];
                            for(int m=0;m<3;++m){if(x.indices[m]==ia)t.before_weights[v][n]=wa[m];if(y.indices[m]==ib)t.after_weights[v][n]=wb[m];}}
                    }
                    if(face==1||face==2||face==5){std::swap(t.vertices[1],t.vertices[2]);std::swap(t.before_weights[1],t.before_weights[2]);std::swap(t.after_weights[1],t.after_weights[2]);}
                    out.triangles.push_back(std::move(t));
                }
            }
        }
        for(std::size_t p=0;p<a.size();++p)for(std::size_t t=0;t<a[p].size();++t)if(ca[p][t]!=a[p][t].area)throw Failure{MorphStatus::coverage,"before surface lacks exact coverage"};
        for(std::size_t p=0;p<b.size();++p)for(std::size_t t=0;t<b[p].size();++t)if(cb[p][t]!=b[p][t].area)throw Failure{MorphStatus::coverage,"after surface lacks exact coverage"};
        if(stop.stop_requested())throw Failure{MorphStatus::cancelled,"correspondence cancelled"};
        out.status=MorphStatus::ready;out.message="exact parameter coverage; double endpoint witnesses";
    }catch(const Failure& e){out.status=e.status;out.message=e.message;}
    catch(const std::overflow_error&){out.status=MorphStatus::arithmetic_capacity;out.message="512-bit exact arithmetic capacity exceeded";}
    catch(const std::range_error&){out.status=MorphStatus::arithmetic_capacity;out.message="exact arithmetic range exceeded";}
    if(out.status!=MorphStatus::ready){std::vector<MorphVertex>().swap(out.vertices);std::vector<MorphTriangle>().swap(out.triangles);std::vector<MorphRegion>().swap(out.regions);}
    out.build_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();return out;
}
 }
MorphCorrespondence correspond(const Mesh& before,const Mesh& after,MorphLimits limits,std::stop_token stop){return do_correspond(before,after,limits,stop);}
MorphCorrespondence correspond(const MorphSnapshot& before,const Mesh& after,MorphLimits limits,std::stop_token stop){return do_correspond(before,after,limits,stop);}
}
