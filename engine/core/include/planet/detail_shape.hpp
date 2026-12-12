#pragma once
// World Engine detail shape: the per-vertex function that turns a master's smooth inputs
// (land fraction, land and sea relief, edits) into terrain height at any detail level.
//
// Two implementations of the same maths live here:
// - shape_height: the double-precision reference the CPU tests and tools use.
// - shape_height_gpu: the exact float32 arithmetic a GPU shader performs. Below level 16 it
//   evaluates noise directly in float; from level 16 down to level 20 (7 cm) it rebases
//   every octave's lattice coordinates on the tile's centre, which the CPU supplies in
//   double precision, because a raw float coordinate would lose the finest octaves.
// The shader port transliterates shape_height_gpu; the tests hold it to the reference.
#include <array>
#include <cstdint>
#include <vector>

namespace planet::world {
using Vec3d = std::array<double, 3>;
using Vec3f = std::array<float, 3>;

struct ShapeInputs {
  double land = 0.0;     // Smoothed continental fraction; the coast is its 0.5 contour.
  double land_m = 0.0;   // Relief on the land side of the coast.
  double sea_m = 0.0;    // Relief on the sea side of the coast.
  double edit_m = 0.0;   // Later stages' edits (erosion).
};
struct ShapeParams {
  std::uint32_t seed = 0;
  double base_freq = 1.0;  // Lattice cells per radian of the largest detail octave.
  // How far the coast noise moves the coastline, in units of the land field. 0.8 moves a
  // shore by about half a tectonic cell, enough that a one-cell island never reads as the
  // grid's hexagon (the planted 0.35 does; see world-master-api no_polygon_coasts).
  double coast_amp = 0.8;
};
inline constexpr unsigned max_shape_octaves = 24;
inline constexpr int rebase_level = 16;  // From here down the GPU path rebases on tile centres.

[[nodiscard]] double shape_height(const ShapeInputs& in, const Vec3d& unit, unsigned octaves, const ShapeParams& params);

// Mountain landforms (CPU reference, experiment): a domain-warped ridged multifractal whose
// weight feedback keeps valley floors smooth and puts the fine detail on ridges, the way
// erosion does. amp_m is the local relief (from the master's orogeny); spacing_m is the
// vertex spacing, which sets how many octaves show (the last one fades in, so detail grows
// continuously with level). Wavelengths run from 30 km down. Mean over a range is near 0.
[[nodiscard]] double mountain_height(const Vec3d& unit, double amp_m, double radius_m, double spacing_m, std::uint32_t seed);

// Per-tile constants for the GPU path, computed on the CPU in double precision.
struct TileFrame {
  int face = 0, level = 0;
  float coast_amp = 0.8f;     // ShapeParams::coast_amp, passed to the shader with the tile.
  double s0 = 0.0, t0 = 0.0;  // Tile centre in equal-angle face coordinates.
  Vec3d centre{};             // Unit direction of the tile centre.
  // Second-order Taylor expansion of the unit direction about the centre, in face
  // coordinates: u(s0+ds, t0+dt) - centre = js*ds + jt*dt + 0.5*(hss*ds^2 + 2*hst*ds*dt + htt*dt^2).
  Vec3f js{}, jt{}, hss{}, hst{}, htt{};
  // Warp field at the centre and its derivatives in face coordinates (three channels).
  std::array<float, 3> warp{}, warp_s{}, warp_t{}, warp_ss{}, warp_st{}, warp_tt{};
  // Integer lattice anchor and fractional remainder of the centre for each octave of the
  // three detail sums (coast, land relief, sea relief).
  struct Anchor {
    std::array<std::int32_t, 3> cell{};
    Vec3f frac{};
  };
  std::array<std::array<Anchor, max_shape_octaves>, 3> anchors{};
  // Tile-relative heights. A float height near 3 km is only good to 0.24 mm, which shows as
  // 0.3% grades between 7 cm vertices. So the shader takes its inputs as offsets from the
  // inputs at the tile centre and returns the height above h_ref; the CPU adds h_ref back
  // in double (it is also the natural origin for the tile's mesh).
  // Coast value at the centre: land fraction - 0.5, plus (rebased tiles) the coast noise's
  // first taylor_octaves octaves. Those octaves are hundreds of tiles long, so the shader
  // takes them as a second-order expansion c_s*ds + c_t*dt + 0.5*(c_ss*ds^2 + ...). Summing
  // them per vertex in float would round the coast value by 3e-8, which the smoothstep turns
  // into 1 mm of height noise (0.5% grades between 7 cm vertices) on deep sea floor.
  float c_ref = 0.0f;
  unsigned taylor_octaves = 0;
  float c_s = 0.0f, c_t = 0.0f, c_ss = 0.0f, c_st = 0.0f, c_tt = 0.0f;
  float land_m_ref = 0.0f, sea_m_ref = 0.0f;
  float off_land = 0.0f, off_sea = 0.0f;  // land_m_ref (sea_m_ref) + edit at the centre - h_ref.
  float h_ref = 0.0f;              // Exactly representable; add it back as double.
};
// Unit direction at equal-angle face coordinates (s, t in [-1, 1]).
[[nodiscard]] Vec3d face_direction(int face, double s, double t);
// The same in float, as the shader computes it (DetailFaceDirection).
[[nodiscard]] Vec3f face_direction_f(int face, float s, float t);

// `centre` is the detail inputs at the tile centre (Detail::inputs).
[[nodiscard]] TileFrame tile_frame(int face, int level, double s0, double t0, unsigned octaves, const ShapeParams& params,
                                   const ShapeInputs& centre = {});

// The tile frame as the shader reads it: 4-byte scalars only (no float3, whose alignment
// differs between DXC, SPIR-V and Metal layouts), in the order of FDetailTile in
// core/shaders/DetailShape.ush (one StructuredBuffer element per tile). Keep both in step.
struct GpuTileFrame {
  std::uint32_t level, taylor_octaves, octaves, seed;
  float base_freq, coast_amp, c_ref, c_s, c_t, c_ss, c_st, c_tt;
  float land_m_ref, sea_m_ref, off_land, off_sea;
  float js[3], jt[3], hss[3], hst[3], htt[3];
  float warp_s[3], warp_t[3], warp_ss[3], warp_st[3], warp_tt[3];
  std::int32_t face;
  float s0, t0, size;  // Tile centre and edge length in face coordinates, rounded to float.
  float h_ref, pad0, pad1, pad2;
  // Master sampling on the GPU: the tile centre's inputs (land fraction, land relief, sea
  // relief, edit), and its texel position on the face grid split into an integer texel and
  // a float fraction, so vertex positions stay precise in float down to level 20.
  float in_ref[4];
  std::int32_t texel_i, texel_j;
  float texel_fx, texel_fy;
  std::uint32_t res;  // Master vertices per face edge minus one; 0 when not set.
  float pad3, pad4, pad5;
  std::int32_t cell[3][max_shape_octaves][3];
  float frac[3][max_shape_octaves][3];
};
static_assert(sizeof(GpuTileFrame) == 4 * (66 + 2 * 3 * max_shape_octaves * 3), "GpuTileFrame must stay tightly packed");
// `centre` and `master_res` fill the master-sampling fields (leave them out when the shader
// is given per-vertex inputs instead).
[[nodiscard]] GpuTileFrame pack_gpu_frame(const TileFrame& frame, unsigned octaves, const ShapeParams& params,
                                          const ShapeInputs& centre = {}, unsigned master_res = 0);

// The master's detail inputs as the shader reads them: per face, (res + 1)^2 float4 of
// (land fraction, land relief, sea relief, edit), rows of increasing t.
using Float4 = std::array<float, 4>;
// Float32 mirror of the shader's master sampling: Catmull-Rom over the face grid, as
// sample_master does, returning offsets from the tile-centre inputs.
[[nodiscard]] Float4 sample_inputs_gpu(const std::vector<Float4>& master_inputs, const GpuTileFrame& frame, float ds, float dt);

// Float32 mirror of shape_height. `in` holds the vertex's inputs minus the tile-centre
// inputs given to tile_frame; the result is the height above frame.h_ref. `unit` is the
// vertex direction in float (used below the rebase level); `ds`, `dt` are the vertex's
// face-coordinate offsets from the tile centre.
[[nodiscard]] float shape_height_gpu(const std::array<float, 4>& in, const Vec3f& unit, float ds, float dt, unsigned octaves,
                                     std::uint32_t seed, float base_freq, const TileFrame& frame);

}  // namespace planet::world
