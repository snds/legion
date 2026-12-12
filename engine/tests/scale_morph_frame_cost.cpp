#include "planet/scale_morph.hpp"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace planet::scale;
using Clock=std::chrono::steady_clock;
double milliseconds(Clock::time_point a,Clock::time_point b){return std::chrono::duration<double,std::milli>(b-a).count();}
std::vector<MorphColorPatch> colors(const Mesh& mesh){
    std::vector<MorphColorPatch> out;for(const auto& p:mesh.patches){MorphColorPatch c;c.indices=p.indices;for(std::size_t i=0;i<p.vertices.size();++i)c.colors.push_back({std::uint8_t((i*43)%256),std::uint8_t((i*71+13)%256),std::uint8_t((i*29+7)%256),255});out.push_back(std::move(c));}return out;
}
int main(int argc,char** argv){try{
    const std::string route=argc>1?argv[1]:"pole";const int count=argc>2?std::stoi(argv[2]):60;const bool compiled=argc>3&&(std::string(argv[3])=="compiled"||std::string(argv[3])=="both");const bool compiled_geometry=argc>3&&std::string(argv[3])=="both";if(count<1||count>120)throw std::runtime_error("expected 1..120 bounded samples");
    Vec a=position(89.85,0,500),b=position(89.80,20,500);if(route=="opposite"){a=position(35,45,500);b=position(-35,-135,500);}else if(route!="pole")throw std::runtime_error("expected pole or opposite route");
    auto lift=[](Vec p){const auto d=p*(1./length(p));return d*(6371000+sample(d).height_m+500);};
    const auto before=build(lift(a)),after=build(lift(b));const auto common=correspond(before,after);if(common.status!=MorphStatus::ready)throw std::runtime_error(common.message);
    const auto before_colors=colors(before),after_colors=colors(after);
    MorphUploadPlan geometry_plan;double geometry_plan_ms=0;if(compiled_geometry){const auto start=Clock::now();geometry_plan=prepare_upload(common);geometry_plan_ms=milliseconds(start,Clock::now());if(geometry_plan.status!=MorphStatus::ready)throw std::runtime_error(geometry_plan.message);}
    MorphColorPlan plan;double plan_ms=0;if(compiled){const auto u=sample_correspondence(common,0);const auto started=Clock::now();plan=prepare_colors(before_colors,after_colors,common,u);plan_ms=milliseconds(started,Clock::now());if(plan.status!=MorphStatus::ready)throw std::runtime_error(plan.message);}
    struct Row {double alpha,geometry_ms,color_ms,release_ms,total_ms;};std::vector<Row> rows;std::size_t vertex_checks=0,color_checks=0;
    for(int i=-3;i<count;++i){const double alpha=i<0?.5:double(i+1)/count;const auto start=Clock::now();Clock::time_point uploaded,colored;
        {const auto frame=compiled_geometry?sample_correspondence(geometry_plan,alpha):sample_correspondence(common,alpha);uploaded=Clock::now();if(frame.status!=MorphStatus::ready)throw std::runtime_error(frame.message);const auto shade=compiled?sample_colors(plan,frame):sample_colors(before_colors,after_colors,common,frame);colored=Clock::now();if(shade.status!=MorphStatus::ready)throw std::runtime_error(shade.message);
            if(i>=0){for(const auto& p:frame.patches)vertex_checks+=p.local_cm.size();for(const auto& p:shade.patches)color_checks+=p.size();}}
        const auto released=Clock::now();if(i>=0)rows.push_back({alpha,milliseconds(start,uploaded),milliseconds(uploaded,colored),milliseconds(colored,released),milliseconds(start,released)});
    }
    if(vertex_checks!=color_checks)throw std::runtime_error("frame geometry/color counts differ");
    std::cout<<std::setprecision(17)<<"{\"status\":\"pass\",\"scope\":\"Standalone per-frame geometry and synthetic displayed-byte color wall time, including allocation/release; three warmups; excludes physics, host lighting, native publication and GPU\",\"route\":\""<<route<<"\",\"compiled_colors\":"<<(compiled?"true":"false")<<",\"compiled_geometry\":"<<(compiled_geometry?"true":"false")<<",\"geometry_plan_compile_ms\":"<<geometry_plan_ms<<",\"geometry_plan_storage_bytes\":"<<geometry_plan.storage_bytes<<",\"plan_compile_ms\":"<<plan_ms<<",\"plan_storage_bytes\":"<<plan.storage_bytes<<",\"samples\":"<<count<<",\"regions\":"<<common.regions.size()<<",\"triangles\":"<<common.triangles.size()<<",\"vertex_color_pairs_checked\":"<<vertex_checks<<",\"correspondence_ms\":"<<common.build_ms<<",\"frames\":[";
    for(std::size_t i=0;i<rows.size();++i){if(i)std::cout<<',';const auto r=rows[i];std::cout<<"{\"alpha\":"<<r.alpha<<",\"geometry_ms\":"<<r.geometry_ms<<",\"color_ms\":"<<r.color_ms<<",\"release_ms\":"<<r.release_ms<<",\"total_ms\":"<<r.total_ms<<'}';}std::cout<<"]}\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
