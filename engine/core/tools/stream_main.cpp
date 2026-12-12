// planet-stream: runs the adversarial camera paths through the World Engine tile streaming
// simulator and writes summary.json plus a per-frame CSV for each path.
#include "planet/tile_stream.hpp"
#include "planet/world_master.hpp"

#include <cmath>
#include <optional>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

using namespace planet::world;

int main(int argc, char** argv) {
  std::filesystem::path out = "stream";
  StreamParams p;
  std::filesystem::path master_path;
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string k = argv[i];
    if (k == "--out") out = argv[i + 1];
    else if (k == "--budget") p.tiles_per_frame = static_cast<unsigned>(std::stoul(argv[i + 1]));
    else if (k == "--capacity") p.capacity_tiles = std::stoul(argv[i + 1]);
    else if (k == "--viewport") p.lod.viewport_px = std::stod(argv[i + 1]);
    else if (k == "--lookahead") p.lookahead_frames = std::stoi(argv[i + 1]);
    else if (k == "--master") master_path = argv[i + 1];
    else if (k == "--omni-coarsen") p.omni_coarsen = std::stoi(argv[i + 1]);
    else if (k == "--aspect") p.aspect = std::stod(argv[i + 1]);
  }
  // With a master, heights come from its per-tile bounds and every path flies relative to
  // the ground below it (a camera 1.8 m up must stay 1.8 m above the local surface).
  std::optional<Master> master;
  HeightBounds bounds;
  if (!master_path.empty()) {
    master = read_master(master_path);
    p.radius_m = master->radius_m;
    bounds = HeightBounds::from_master(*master);
    p.bounds = &bounds;
  }
  std::filesystem::create_directories(out);
  std::ofstream summary(out / "summary.json");
  summary << "{\"budget\":" << p.tiles_per_frame << ",\"capacity\":" << p.capacity_tiles << ",\"viewport_px\":" << p.lod.viewport_px << ",\"master\":" << (master ? "true" : "false")
          << ",\"paths\":{";
  bool first = true;
  for (auto kind : {PathKind::descent, PathKind::low_flight, PathKind::rapid_turns, PathKind::teleport, PathKind::ground_walk}) {
    auto path = make_path(kind, p.radius_m);
    if (master)
      for (auto& cam : path) {
        auto& q = cam.position_m;
        const double r = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
        const Vec3 unit{q[0] / r, q[1] / r, q[2] / r};
        const auto ls = sample_master(*master, unit);
        double ground = ls.surface_m();
        if (ls.wet > 0.0) ground = std::max(ground, ls.water_level_m());
        const double scale = (r + std::max(ground, 0.0)) / r;
        for (auto& c : q) c *= scale;
      }
    const auto s = simulate_stream(path, p);
    if (kind == PathKind::teleport) {
      // The same jump announced two seconds ahead (a warp or map travel the game knows about).
      const auto a = simulate_stream(path, p, {JumpHint{180, 300, path[300]}});
      summary << (first ? "" : ",") << "\"teleport_announced\":" << a.json();
      first = false;
      std::cout << "teleport_announced: " << a.json() << '\n';
    }
    std::ofstream csv(out / (std::string(path_name(kind)) + ".csv"));
    csv << "frame,leaves,needed,generated,prefetched,resident,evicted,max_shortfall,mean_shortfall,at_target,holes,select_ms,frame_ms\n";
    for (std::size_t f = 0; f < s.frames.size(); ++f) {
      const auto& x = s.frames[f];
      csv << f << ',' << x.leaves << ',' << x.needed << ',' << x.generated << ',' << x.prefetched << ',' << x.resident << ',' << x.evicted << ','
          << x.max_shortfall << ',' << x.mean_shortfall << ',' << x.at_target << ',' << x.holes << ',' << x.select_ms << ',' << x.frame_ms << '\n';
    }
    summary << (first ? "" : ",") << '"' << path_name(kind) << "\":" << s.json();
    first = false;
    std::cout << path_name(kind) << ": " << s.json() << '\n';
  }
  summary << "}}\n";
  return 0;
}
