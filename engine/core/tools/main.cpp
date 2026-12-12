#include "planet/detail/number_parse.hpp"
#include "planet/core.hpp"
#include "planet/history.hpp"
#include "planet/global.hpp"
#include "planet/catchment.hpp"
#include "planet/terrain.hpp"
#include "planet/terrain_view.hpp"

#include <fstream>

#include <exception>
#include <set>
#include <string>

#include <charconv>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string_view>
#include <system_error>

namespace {

int fail(std::string_view reason) {
  std::cerr << "planet-core: " << reason << '\n';
  return 2;
}

std::string bounded_file(const std::string& path,std::size_t cap) {
  std::ifstream file(path,std::ios::binary);
  if(!file)throw std::invalid_argument("cannot open terrain transfer file");
  std::string text(cap+1,'\0');file.read(text.data(),static_cast<std::streamsize>(text.size()));
  text.resize(static_cast<std::size_t>(file.gcount()));
  if(file.bad()||text.size()>cap)throw std::invalid_argument("terrain transfer read failed or exceeded byte limit");
  return text;
}
int terrain_view_request(int argc,char* argv[]) {
  try {
    std::string source_path,view_path;std::set<std::string_view> seen;
    for(int i=2;i<argc;++i){
      const std::string_view option(argv[i]);
      if(option!="--source"&&option!="--view")return fail("unknown terrain view option; use --help");
      if(!seen.insert(option).second)return fail("terrain view option may only be supplied once");
      if(i+1>=argc)return fail("terrain view option requires a value");
      if(option=="--source")source_path=argv[++i];else view_path=argv[++i];
    }
    if(source_path.empty()||view_path.empty())return fail("terrain view requires --source PATH and --view PATH");
    const auto source=planet::parse_terrain_source(bounded_file(source_path,planet::max_terrain_source_bytes));
    const auto view_text=bounded_file(view_path,planet::max_terrain_view_bytes);
    const auto catalog=planet::prepare_terrain_view_catalog(source);
    const auto request=planet::parse_terrain_view_request(catalog,view_text);
    const auto json=planet::terrain_view_plan_json(planet::build_terrain_view(catalog,request));
    std::cout<<json<<'\n';return 0;
  } catch(const std::exception&error){return fail(error.what());}
}

int terrain_request(int argc, char* argv[]) {
  try {
    planet::TerrainRequest request;
    std::string source_path;
    std::set<std::string_view> seen;
    for (int i=2;i<argc;++i) {
      const std::string_view option(argv[i]);
      if (!seen.insert(option).second) return fail("terrain option may only be supplied once");
      if (i+1>=argc) return fail("terrain option requires a value");
      const std::string_view value(argv[++i]);
      if (option=="--source") { source_path=value; continue; }
      if (option=="--selection") { request.selection=value; continue; }
      std::from_chars_result parsed{};
      if (option=="--max-error-m") parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),request.max_error_m);
      else if (option=="--pin-east-m") parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),request.pin_east_m);
      else if (option=="--pin-north-m") parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),request.pin_north_m);
      else if (option=="--pin-radius-m") parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),request.pin_radius_m);
      else return fail("unknown terrain option; use --help");
      if (parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size()) return fail("terrain option requires a complete number");
    }
    if (source_path.empty()) return fail("terrain requires --source PATH");
    std::ifstream file(source_path,std::ios::binary);
    if (!file) return fail("cannot open terrain source file");
    // Read at most the cap plus one byte, even for special or growing inputs.
    std::string text(planet::max_terrain_source_bytes+1,'\0');
    file.read(text.data(),static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<std::size_t>(file.gcount()));
    if (file.bad()) return fail("cannot read terrain source file");
    if (text.size()>planet::max_terrain_source_bytes) return fail("terrain source exceeds 512 KiB");
    const auto source=planet::parse_terrain_source(text);
    const auto mesh=planet::build_terrain(source,request);
    const auto json=planet::terrain_mesh_json(mesh);
    std::cout << json << '\n';
    return 0;
  } catch (const std::exception& error) { return fail(error.what()); }
}

int catchment_request(int argc, char* argv[]) {
  planet::GlobalRecipe parent;
  std::string case_name = "mountain-coast";
  for (int i=2;i+1<argc;++i) if(std::string_view(argv[i])=="--case") case_name=argv[i+1];
  try {
    auto recipe=planet::catchment_preset(case_name);
    std::set<std::string_view> seen;
    for(int i=2;i<argc;++i) {
      std::string_view option(argv[i]);
      if(!seen.insert(option).second)return fail("catchment option may only be supplied once");
      if(i+1>=argc)return fail("catchment option requires a value");
      std::string_view value(argv[++i]);
      if(option=="--case")continue;
      if(option=="--global-recipe") {parent.name=value;continue;}
      if(option=="--seed") {parent.seed=value;continue;}
      if(option=="--source-cell" && value=="auto") {recipe.source_cell=-1;continue;}
      std::from_chars_result parsed{};
      if(option=="--parent-subdivisions")parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),parent.subdivisions);
      else if(option=="--parent-steps")parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),parent.steps);
      else if(option=="--parent-dt-myr")parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),parent.dt_myr);
      else if(option=="--epoch")parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),recipe.epoch_index);
      else if(option=="--source-cell") {parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),recipe.source_cell);if(recipe.source_cell<0)return fail("source cell must be auto or nonnegative");}
      else if(option=="--resolution")parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),recipe.resolution);
      else if(option=="--steps")parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),recipe.steps);
      else if(option=="--width-m")parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),recipe.width_m);
      else if(option=="--dt-years")parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),recipe.dt_years);
      else if(option=="--rain-m-per-year")parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),recipe.rain_m_per_year);
      else if(option=="--erosion-m-per-year")parsed=planet::detail::parse_number(value.data(),value.data()+value.size(),recipe.erosion_m_per_year);
      else return fail("unknown catchment option; use --help");
      if(parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size())return fail("catchment option requires a complete number");
    }
    if(auto error=planet::validate(recipe))return fail(*error);
    const auto history=planet::compile_catchment(planet::compile_global(parent),recipe);
    std::cout<<planet::catchment_history_json(history)<<'\n';
    return 0;
  } catch(const std::exception&error) {return fail(error.what());}
}

int global_request(int argc, char* argv[]) {
  planet::GlobalRecipe recipe;
  std::set<std::string_view> seen;
  for (int i = 2; i < argc; ++i) {
    const std::string_view option(argv[i]);
    if (option != "--recipe" && option != "--seed" && option != "--steps" &&
        option != "--dt-myr" && option != "--subdivisions") return fail("unknown global option; use --help");
    if (!seen.insert(option).second) return fail("global option may only be supplied once");
    if (i + 1 >= argc) return fail("global option requires a value");
    const std::string_view value(argv[++i]);
    if (option == "--seed") { recipe.seed = value; continue; }
    if (option == "--recipe") { recipe.name = value; continue; }
    std::from_chars_result parsed{};
    if (option == "--steps") parsed = planet::detail::parse_number(value.data(), value.data() + value.size(), recipe.steps);
    else if (option == "--subdivisions") parsed = planet::detail::parse_number(value.data(), value.data() + value.size(), recipe.subdivisions);
    else parsed = planet::detail::parse_number(value.data(), value.data() + value.size(), recipe.dt_myr);
    if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size())
      return fail("global option requires a complete number (steps and subdivisions must be integers)");
  }
  try {
    const auto history = planet::compile_global(recipe);
    const auto json = planet::global_history_json(history);
    std::cout << json << '\n';
    return 0;
  } catch (const std::exception& error) { return fail(error.what()); }
}

int compile_request(int argc, char* argv[]) {
  planet::StripRecipe recipe;
  std::set<std::string_view> seen;
  for (int i = 2; i < argc; ++i) {
    const std::string_view option(argv[i]);
    if (option != "--scenario" && option != "--seed" && option != "--steps" &&
        option != "--dt-myr" && option != "--cells") return fail("unknown compile option; use --help");
    if (!seen.insert(option).second) return fail("compile option may only be supplied once");
    if (i + 1 >= argc) return fail("compile option requires a value");
    const std::string_view value(argv[++i]);
    if (option == "--seed") { recipe.seed = value; continue; }
    if (option == "--scenario") {
      const auto scenario = planet::scenario_from_name(value);
      if (!scenario) return fail("scenario must be spreading, subduction, collision, transform or rift");
      recipe.scenario = *scenario;
      continue;
    }
    std::from_chars_result parsed{};
    if (option == "--steps") parsed = planet::detail::parse_number(value.data(), value.data() + value.size(), recipe.steps);
    else if (option == "--cells") parsed = planet::detail::parse_number(value.data(), value.data() + value.size(), recipe.cells);
    else parsed = planet::detail::parse_number(value.data(), value.data() + value.size(), recipe.dt_myr);
    if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size())
      return fail("compile option requires a complete number (steps and cells must be integers)");
  }
  try {
    const auto history = planet::compile(recipe);
    const auto json = planet::history_json(history);
    std::cout << json << '\n';
    return 0;
  } catch (const std::exception& error) { return fail(error.what()); }
}

}  // namespace

int main(int argc, char* argv[]) {
  if (argc >= 2 && std::string_view(argv[1]) == "compile-terrain-view") return terrain_view_request(argc, argv);
  if (argc >= 2 && std::string_view(argv[1]) == "compile-terrain") return terrain_request(argc, argv);
  if (argc >= 2 && std::string_view(argv[1]) == "compile-catchment") return catchment_request(argc, argv);
  if (argc >= 2 && std::string_view(argv[1]) == "compile-global") return global_request(argc, argv);
  if (argc >= 2 && std::string_view(argv[1]) == "compile") return compile_request(argc, argv);
  if (argc == 2 && std::string_view(argv[1]) == "--version") {
    std::cout << "planet-core " << planet::version() << '\n';
    return 0;
  }
  if (argc == 2 && std::string_view(argv[1]) == "--help") {
    std::cout << "Usage: planet-core [--seed TEXT] [--radius-m NUMBER]\n"
                 "       planet-core --version\n"
                 "       planet-core compile [--scenario spreading|subduction|collision|transform|rift]\n"
                 "          [--seed TEXT] [--steps 1..128] [--dt-myr 0.001..5] [--cells 2..64]\n"
                 "       planet-core compile-global [--recipe mixed|static|rigid] [--seed TEXT]\n"
                 "          [--subdivisions 0..2] [--steps 1..32] [--dt-myr 0.001..1]\n"
                 "       planet-core compile-catchment [--case mountain-coast|closed-basin|lake-spill|plane]\n"
                 "          [--global-recipe mixed|static|rigid] [--seed TEXT] [--epoch N] [--source-cell auto|N]\n"
                 "          [--resolution 16|32|64] [--width-m 8000..64000] [--steps 1..32] [--dt-years 0.001..250]\n"
                 "       planet-core compile-terrain --source PATH [--selection coarse|mixed|finest|error]\n"
                 "          [--max-error-m 0..40000] [--pin-east-m NUMBER] [--pin-north-m NUMBER] [--pin-radius-m NUMBER]\n"
                 "       planet-core compile-terrain-view --source PATH --view PATH\n"
                 "Controlled material histories, conditioned regional catchments and bounded terrain approximations.\n";
    return 0;
  }

  planet::Configuration configuration;
  bool seed_seen = false;
  bool radius_seen = false;
  for (int i = 1; i < argc; ++i) {
    const std::string_view option(argv[i]);
    if (option != "--seed" && option != "--radius-m") return fail("unknown option; use --help");
    if (i + 1 >= argc) return fail("option requires a value");
    const std::string_view value(argv[++i]);
    if (option == "--seed") {
      if (seed_seen) return fail("--seed may only be supplied once");
      seed_seen = true;
      configuration.seed = value;
    } else {
      if (radius_seen) return fail("--radius-m may only be supplied once");
      radius_seen = true;
      const auto parsed = planet::detail::parse_number(value.data(), value.data() + value.size(),
                                          configuration.radius_metres);
      if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size())
        return fail("radius requires a complete decimal number in metres");
    }
  }
  if (const auto error = planet::validate(configuration)) return fail(planet::message(*error));

  // The raw seed is intentionally omitted: the fingerprint identifies its bytes
  // without requiring a JSON encoder or treating user text as output syntax.
  std::cout << "{\"version\":\"" << planet::version()
            << "\",\"radius_m\":" << std::setprecision(std::numeric_limits<double>::max_digits10)
            << configuration.radius_metres
            << ",\"seed_bytes\":" << configuration.seed.size()
            << ",\"seed_fingerprint\":\"" << std::hex << std::setw(16) << std::setfill('0')
            << planet::seed_fingerprint(configuration.seed) << "\"}\n";
  return 0;
}
