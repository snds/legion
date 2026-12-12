#include "planet/scale_morph.hpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
using namespace planet::scale;
int main(int argc,char** argv){try{
    if(argc!=2||std::filesystem::file_size(argv[1])>16384)throw std::runtime_error("expected bounded 61-row camera file");
    std::ifstream input(argv[1]);std::array<Vec,61> cameras;
    for(int i=0;i<=60;++i){int index=-1;if(!(input>>index>>cameras[i].x>>cameras[i].y>>cameras[i].z)||index!=i)throw std::runtime_error("invalid camera row");}
    std::string trailing;if(input>>trailing)throw std::runtime_error("trailing camera data");
    auto camera=[](double lat,double lon){auto d=unit(position(lat,lon,0));return d*(radius_m+sample(d).height_m+500);};
    const auto common=correspond(build(camera(89.85,0)),build(camera(89.80,20)));const auto plan=prepare_upload(common);if(plan.status!=MorphStatus::ready)throw std::runtime_error(plan.message);
    std::array<MorphStep,61> steps;MorphUpload previous;
    for(int i=0;i<=60;++i){auto upload=sample_correspondence(plan,double(i)/60);if(upload.status!=MorphStatus::ready)throw std::runtime_error(upload.message);steps[i]=measure_step(i?previous:upload,upload,cameras[i]);if(steps[i].status!=MorphStatus::ready)throw std::runtime_error(steps[i].message);previous=std::move(upload);}
    std::cout<<std::setprecision(17)<<"{\"status\":\"pass\",\"scope\":\"Full per-triangle portable reference at recorded native camera positions, not independent review\",\"samples\":[";
    for(int i=0;i<=60;++i){if(i)std::cout<<',';const auto& s=steps[i];std::cout<<"{\"index\":"<<i<<",\"global_m\":"<<s.maximum_displacement_m<<",\"near_m\":"<<s.maximum_near_displacement_m<<",\"triangles\":"<<s.checked_triangles<<",\"near_triangles\":"<<s.near_triangles<<'}';}
    std::cout<<"]}\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
