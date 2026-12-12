// planet-detail-fixture: writes the tiles, inputs and reference heights that
// scripts/check-detail-shader.py feeds to the detail shader (core/shaders), and checks the
// C++ float mirror against the reference with the same limits.
//
// File layout (little endian):
//   char[8] "LDETFX01"; uint32 tiles, verts_per_tile, frame_bytes
//   per tile:   GpuTileFrame frame; uint32 level, planted; double spacing_m
//   per vertex: float4 inputs; then all double reference heights; then all float C++ mirror heights
//   uint32 master_res; float4 master inputs, 6 * (res + 1)^2; float C++ mirror heights of the master-sampling path
#include "planet/detail_fixture.hpp"

#include <fstream>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
  std::string out = "detail-fixture.bin";
  int per_level = 6;
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string k = argv[i];
    if (k == "--out") out = argv[i + 1];
    else if (k == "--per-level") per_level = std::stoi(argv[i + 1]);
  }
  const auto fx = planet::world::make_detail_fixture(per_level);
  std::ofstream f(out, std::ios::binary);
  auto put = [&](const void* p, std::size_t bytes) { f.write(static_cast<const char*>(p), static_cast<std::streamsize>(bytes)); };
  put("LDETFX02", 8);
  const std::uint32_t header[3] = {static_cast<std::uint32_t>(fx.frames.size()), static_cast<std::uint32_t>(fx.vertices_per_tile()),
                                   static_cast<std::uint32_t>(sizeof(planet::world::GpuTileFrame))};
  put(header, sizeof header);
  for (std::size_t t = 0; t < fx.frames.size(); ++t) {
    put(&fx.frames[t], sizeof fx.frames[t]);
    put(&fx.levels[t], 4);
    put(&fx.planted[t], 4);
    put(&fx.spacing_m[t], 8);
  }
  put(fx.inputs.data(), fx.inputs.size() * sizeof(float));
  put(fx.reference.data(), fx.reference.size() * sizeof(double));
  put(fx.cpu_float.data(), fx.cpu_float.size() * sizeof(float));
  put(&fx.master_res, 4);
  put(fx.master_inputs.data(), fx.master_inputs.size() * sizeof(planet::world::Float4));
  put(fx.cpu_float_master.data(), fx.cpu_float_master.size() * sizeof(float));
  // The C++ mirror against the reference: the specification must pass its own limits.
  const auto check = planet::world::check_detail_fixture(fx, fx.cpu_float);
  const auto check_master = planet::world::check_detail_fixture(fx, fx.cpu_float_master, 1e-4, true);
  std::cout << "planet-detail-fixture: " << fx.frames.size() << " tiles -> " << out << "\n  C++ float mirror, given inputs: " << check.json()
            << "\n  C++ float mirror, sampling the master: " << check_master.json() << '\n';
  return f && check.ok && check_master.ok ? 0 : 1;
}
