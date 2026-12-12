#include "planet/detail_shape.hpp"

#include "planet/world_master.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace planet::world {
namespace {
constexpr double octave_gain = 2.03;  // Lacunarity: frequency ratio between octaves.
constexpr std::uint32_t octave_seed_step = 7919u;
constexpr std::array<Vec3d, 3> warp_offset{{{11.3, 0.0, 0.0}, {0.0, 7.1, 0.0}, {0.0, 0.0, 3.7}}};
constexpr std::array<double, 3> sum_scale{1.0, 3.0, 4.0};           // Coast, land relief, sea relief.
constexpr std::array<std::uint32_t, 3> sum_seed{0u, 99u, 199u};

// PCG3D hash (Jarzynski and Olano 2020): 32-bit integer maths only, identical on CPU and GPU.
std::array<std::uint32_t, 3> pcg3d(std::uint32_t x, std::uint32_t y, std::uint32_t z) {
  x = x * 1664525u + 1013904223u;
  y = y * 1664525u + 1013904223u;
  z = z * 1664525u + 1013904223u;
  x += y * z; y += z * x; z += x * y;
  x ^= x >> 16u; y ^= y >> 16u; z ^= z >> 16u;
  x += y * z; y += z * x; z += x * y;
  return {x, y, z};
}

// Gradient noise at an integer lattice cell plus a fractional offset. T is double for the
// reference and float for the GPU mirror; the hash is the same 32-bit integer maths in both.
template <class T>
T lattice_noise(std::int32_t cx, std::int32_t cy, std::int32_t cz, T fx, T fy, T fz, std::uint32_t seed) {
  auto fade = [](T t) { return t * t * t * (t * (t * T(6) - T(15)) + T(10)); };
  auto corner = [&](std::int32_t i, std::int32_t j, std::int32_t k, T dx, T dy, T dz) {
    const auto h = pcg3d(static_cast<std::uint32_t>(cx + i) + seed * 0x9E3779B9u, static_cast<std::uint32_t>(cy + j),
                         static_cast<std::uint32_t>(cz + k));
    auto g = [](std::uint32_t v) { return T(static_cast<std::int32_t>(v >> 16) - 32768) * T(1.0 / 32768.0); };
    return g(h[0]) * dx + g(h[1]) * dy + g(h[2]) * dz;
  };
  const T u = fade(fx), v = fade(fy), w = fade(fz);
  auto lerp = [](T a, T b, T t) { return a + (b - a) * t; };
  const T x00 = lerp(corner(0, 0, 0, fx, fy, fz), corner(1, 0, 0, fx - 1, fy, fz), u);
  const T x10 = lerp(corner(0, 1, 0, fx, fy - 1, fz), corner(1, 1, 0, fx - 1, fy - 1, fz), u);
  const T x01 = lerp(corner(0, 0, 1, fx, fy, fz - 1), corner(1, 0, 1, fx - 1, fy, fz - 1), u);
  const T x11 = lerp(corner(0, 1, 1, fx, fy - 1, fz - 1), corner(1, 1, 1, fx - 1, fy - 1, fz - 1), u);
  return lerp(lerp(x00, x10, v), lerp(x01, x11, v), w);
}

std::int32_t wrap_cell(double floor_value) {
  // Lattice cells wrap modulo 2^32; only the hash sees them.
  return static_cast<std::int32_t>(static_cast<std::uint32_t>(static_cast<std::int64_t>(floor_value)));
}

double noise_at(const Vec3d& p, std::uint32_t seed) {
  const double fx = std::floor(p[0]), fy = std::floor(p[1]), fz = std::floor(p[2]);
  return lattice_noise<double>(wrap_cell(fx), wrap_cell(fy), wrap_cell(fz), p[0] - fx, p[1] - fy, p[2] - fz, seed);
}

float noise_at_f(const Vec3f& p, std::uint32_t seed) {
  const float fx = std::floor(p[0]), fy = std::floor(p[1]), fz = std::floor(p[2]);
  return lattice_noise<float>(static_cast<std::int32_t>(fx), static_cast<std::int32_t>(fy), static_cast<std::int32_t>(fz), p[0] - fx,
                              p[1] - fy, p[2] - fz, seed);
}

template <class V, class S> V scale3(const V& v, S s) { return {v[0] * s, v[1] * s, v[2] * s}; }
template <class V> V add3(const V& a, const V& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }

// Domain warp: three short fractal sums at the base frequency.
Vec3d warp_at(const Vec3d& base, std::uint32_t seed) {
  Vec3d w{};
  for (int c = 0; c < 3; ++c) {
    double sum = 0.0, amp = 0.5;
    Vec3d q = add3(base, warp_offset[c]);
    for (unsigned o = 0; o < 3; ++o) {
      sum += amp * noise_at(q, seed + 1u + static_cast<std::uint32_t>(c) + o * octave_seed_step);
      amp *= 0.5;
      q = scale3(q, octave_gain);
    }
    w[c] = sum / 0.875;
  }
  return w;
}
Vec3f warp_at_f(const Vec3f& base, std::uint32_t seed) {
  Vec3f w{};
  for (int c = 0; c < 3; ++c) {
    float sum = 0.0f, amp = 0.5f;
    Vec3f q = add3(base, Vec3f{float(warp_offset[c][0]), float(warp_offset[c][1]), float(warp_offset[c][2])});
    for (unsigned o = 0; o < 3; ++o) {
      sum += amp * noise_at_f(q, seed + 1u + static_cast<std::uint32_t>(c) + o * octave_seed_step);
      amp *= 0.5f;
      q = scale3(q, float(octave_gain));
    }
    w[c] = sum / 0.875f;
  }
  return w;
}

// Octaves from here on are summed apart. Near a coast the height is about 1,800 m per unit
// of the coast sum, so float rounding of a sum near 0.5 (3e-8) would show as 0.5% grades in
// 7 cm vertices; the small fine-octave sum is added last, where the coast value is near 0.
constexpr unsigned fine_octave = 6;

double detail_sum(const Vec3d& p, std::uint32_t seed, unsigned octaves, double* fine = nullptr) {
  double sum = 0.0, amp = 0.5;
  Vec3d q = p;
  for (unsigned o = 0; o < octaves; ++o) {
    (fine && o >= fine_octave ? *fine : sum) += amp * noise_at(q, seed + o * octave_seed_step);
    amp *= 0.5;
    q = scale3(q, octave_gain);
  }
  return sum;
}

// Turns the coast value and the three sums into a height; shared by both precisions.
// Turns the coast value and the three sums into a height above h_ref; shared by both
// precisions. Inputs are offsets (d_*) from reference values (*_ref) at a tile centre; the
// double reference passes zero references and the full inputs as offsets, which reduces to
// h = ramp + smoothstep(k) * relief + detail + edit. With the references at the tile
// centre the large terms cancel algebraically before any float rounding, because
// smoothstep(k) * R - R is written as -(1 - k)^2 (1 + 2k) * R.
template <class T> struct Rel {
  T c_ref, c_taylor, d_land, land_ref, d_land_m, sea_ref, d_sea_m, d_edit, off_land, off_sea;
};
template <class T> T compose(const Rel<T>& r, T coast_coarse, T coast_fine, T land_sum, T sea_sum, bool detail, T coast_amp) {
  const T c = ((r.c_ref + r.c_taylor) + coast_amp * coast_coarse) + (r.d_land + coast_amp * coast_fine);
  const bool land = c >= T(0);
  const T k = std::min(T(1), (land ? c : -c) / T(0.25));
  const T rest = (T(1) - k) * (T(1) - k) * (T(1) + T(2) * k);  // 1 - smoothstep(k).
  const T ramp = T(20) * std::min(T(1), (land ? c : -c) / T(0.05));
  T h;
  if (land) {
    h = (ramp + (r.off_land - rest * r.land_ref)) + (T(1) - rest) * r.d_land_m;
    if (detail) h += T(0.15) * (r.land_ref + r.d_land_m) * k * land_sum;
  } else {
    h = (-ramp + (r.off_sea - rest * r.sea_ref)) + (T(1) - rest) * r.d_sea_m;
    if (detail) h += T(0.06) * std::abs(r.sea_ref + r.d_sea_m) * k * sea_sum;  // Abyssal hills.
  }
  return h + r.d_edit;
}

Vec3d unit_at(int face, double s, double t) {
  const auto ta = std::tan(s * std::numbers::pi / 4.0), tb = std::tan(t * std::numbers::pi / 4.0);
  Vec3d v;
  switch (face) {
    case 0: v = {1, ta, tb}; break;
    case 1: v = {-1, -ta, tb}; break;
    case 2: v = {-ta, 1, tb}; break;
    case 3: v = {ta, -1, tb}; break;
    case 4: v = {ta, tb, 1}; break;
    default: v = {ta, -tb, -1}; break;
  }
  const double n = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  return scale3(v, 1.0 / n);
}
}  // namespace

Vec3d face_direction(int face, double s, double t) { return unit_at(face, s, t); }

namespace {
// Mountain shape before erosion: ridged sum from 18 km down to about 1 km wavelength, so
// ranges have spines and side ridges; the lowest eighth flattens into valley floors, and
// a power above 1 sharpens summits. Returns metres, about zero-mean over a range.
double mountain_base(const Vec3d& unit, double amp_m, double radius_m, std::uint32_t seed) {
  constexpr double longest_m = 24'000.0;
  const Vec3d base = scale3(unit, radius_m / longest_m);
  const Vec3d w = warp_at(scale3(base, 0.5), seed + 4001u);
  Vec3d q = add3(base, scale3(w, 0.7));
  // Half smooth fractal sum (massifs and broad valleys), half soft-ridged (spines and side
  // ridges). The ridged half uses a smooth absolute value, so crests are rounded, not creased.
  double sum = 0.0, amp = 0.5;
  for (unsigned o = 0; o < 5; ++o) {
    const double n = noise_at(q, seed + 3001u + o * octave_seed_step);
    // Only the two longest octaves are ridged: a ridged fine octave draws a crease a few tens
    // of metres wide along every crest (thin ribbons in close views).
    const double ridge = 0.35 - std::sqrt(n * n + 0.01);
    sum += amp * (o < 2 ? 0.5 * n + 0.8 * ridge : n);
    amp *= 0.5;
    q = scale3(q, octave_gain);
  }
  // Lift into peaks: steeper near summits, gentler towards valley floors.
  const double t = std::clamp(0.5 + 2.0 * sum, 0.0, 1.0);
  const double shaped = t * t * (3.0 - 2.0 * t) * 0.4 + std::pow(t, 1.8) * 0.6;
  return amp_m * (shaped - 0.4);
}
}  // namespace

// Gullies: an original implementation of the idea in R. S. Johansen's erosion filter (2026):
// per jittered 3D cell, stripes run down the local slope (phase measured across the
// gradient); neighbouring cells blend as cosine/sine pairs, renormalised where they agree.
// Each finer octave follows the gradient left by the coarser ones, so gullies branch into
// valleys. Depth scales with stripe width and with slope (flat floors and crests stay smooth).
double mountain_height(const Vec3d& unit, double amp_m, double radius_m, double spacing_m, std::uint32_t seed) {
  if (amp_m <= 0.0) return 0.0;
  // Tangent frame at the point.
  const Vec3d ref = std::abs(unit[2]) < 0.9 ? Vec3d{0, 0, 1} : Vec3d{1, 0, 0};
  auto cross = [](const Vec3d& a, const Vec3d& b) { return Vec3d{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; };
  auto norm = [](Vec3d v) { const double l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); return l > 0 ? scale3(v, 1.0 / l) : v; };
  const Vec3d e1 = norm(cross(ref, unit)), e2 = cross(unit, e1);
  auto at = [&](double a, double b) { return norm(add3(unit, add3(scale3(e1, a / radius_m), scale3(e2, b / radius_m)))); };
  // Base height and its slope (metres per metre) along e1, e2.
  constexpr double step_m = 120.0;
  double h = mountain_base(unit, amp_m, radius_m, seed);
  double gx = (mountain_base(at(step_m, 0), amp_m, radius_m, seed) - mountain_base(at(-step_m, 0), amp_m, radius_m, seed)) / (2 * step_m);
  double gy = (mountain_base(at(0, step_m), amp_m, radius_m, seed) - mountain_base(at(0, -step_m), amp_m, radius_m, seed)) / (2 * step_m);
  // Gully octaves from 4 km wide down to four vertex spacings; the last fades in.
  constexpr double widest_m = 4'000.0;
  const double span = std::log(widest_m / (4.0 * std::max(spacing_m, 1e-3))) / std::log(2.0);
  if (span <= 0.0) return h;
  const unsigned full = static_cast<unsigned>(std::min(span, 14.0));
  const double fade = std::min(span, 14.0) - full;
  double width = widest_m;
  // Stripe direction follows the base slope plus a third of the gullies' own slope: enough to
  // bend finer gullies into coarser ones, not enough to whip round on every gully crest
  // (following them fully drew thin ribbons where the direction flipped).
  double sx = gx, sy = gy;
  for (unsigned o = 0; o <= full; ++o) {
    const double share = o < full ? 1.0 : fade;
    if (share <= 0.0) break;
    const double slope = std::sqrt(gx * gx + gy * gy);
    const double steer = std::sqrt(sx * sx + sy * sy);
    if (slope < 1e-6 || steer < 1e-6) break;
    const double dx = sx / steer, dy = sy / steer;  // Downhill is -(dx, dy); stripes run along it.
    // Point in cell units (3D lattice on the sphere, scaled so one cell is one stripe width).
    const Vec3d p = scale3(unit, radius_m / width);
    // 27 cells around the point; jitter 0.3 and reach 1.2 cells keep the blend continuous
    // (a cell leaves the set only beyond its reach) and leave no gaps.
    const double fx = std::floor(p[0]), fy = std::floor(p[1]), fz = std::floor(p[2]);
    double cs = 0.0, sn = 0.0, wsum = 0.0;
    for (int c = 0; c < 27; ++c) {
      const double cx = fx + (c % 3 - 1), cy = fy + ((c / 3) % 3 - 1), cz = fz + (c / 9 - 1);
      const auto r = pcg3d(static_cast<std::uint32_t>(wrap_cell(cx)) + (seed + 5003u + o * 31u) * 0x9E3779B9u,
                           static_cast<std::uint32_t>(wrap_cell(cy)), static_cast<std::uint32_t>(wrap_cell(cz)));
      const Vec3d pivot{cx + 0.5 + 0.6 * (double(r[0] >> 8) / 16777216.0 - 0.5), cy + 0.5 + 0.6 * (double(r[1] >> 8) / 16777216.0 - 0.5),
                        cz + 0.5 + 0.6 * (double(r[2] >> 8) / 16777216.0 - 0.5)};
      const Vec3d d{p[0] - pivot[0], p[1] - pivot[1], p[2] - pivot[2]};
      const double d2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
      const double wgt = std::pow(std::max(0.0, 1.0 - d2 / 1.44), 3.0);
      if (wgt <= 0.0) continue;
      // Offset across the slope, in stripe widths (tangent plane coordinates).
      const double a = d[0] * e1[0] + d[1] * e1[1] + d[2] * e1[2], b = d[0] * e2[0] + d[1] * e2[1] + d[2] * e2[2];
      const double phase = 2.0 * std::numbers::pi * (-a * dy + b * dx);
      cs += wgt * std::cos(phase);
      sn += wgt * std::sin(phase);
      wsum += wgt;
    }
    if (wsum <= 0.0) break;
    cs /= wsum; sn /= wsum;
    const double len = std::sqrt(cs * cs + sn * sn);
    // Renormalise where the cells agree (length above 0.5); below that double it, so the
    // scale is continuous (a hard switch at 0.5 drew thin creases along its contour).
    const double gain = len > 1e-9 ? std::min(2.0, 1.0 / len) : 2.0;
    cs *= gain; sn *= gain;
    const double mask = 1.0 - (1.0 - std::min(1.0, slope / 0.7)) * (1.0 - std::min(1.0, slope / 0.7));  // Ease-out in slope.
    const double depth = share * (o < 3 ? 0.06 : 0.035) * width * mask;
    h += depth * cs;
    // The gully's own slope, across the downhill direction, steers the finer octaves.
    const double across = -depth * 2.0 * std::numbers::pi / width * sn;
    gx += across * -dy;
    gy += across * dx;
    sx += 0.33 * across * -dy;
    sy += 0.33 * across * dx;
    width *= 0.5;
  }
  return h;
}

Vec3f face_direction_f(int face, float s, float t) {
  const float a = std::tan(s * 0.78539816339744831f), b = std::tan(t * 0.78539816339744831f);
  Vec3f v;
  switch (face) {
    case 0: v = {1, a, b}; break;
    case 1: v = {-1, -a, b}; break;
    case 2: v = {-a, 1, b}; break;
    case 3: v = {a, -1, b}; break;
    case 4: v = {a, b, 1}; break;
    default: v = {a, -b, -1}; break;
  }
  const float inv = 1.0f / std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  return {v[0] * inv, v[1] * inv, v[2] * inv};
}

double shape_height(const ShapeInputs& in, const Vec3d& unit, unsigned octaves, const ShapeParams& params) {
  octaves = std::min(octaves, max_shape_octaves);
  const Vec3d base = scale3(unit, params.base_freq);
  double coast = 0.0, coast_fine = 0.0, land = 0.0, sea = 0.0;
  if (octaves > 0) {
    const Vec3d w = warp_at(base, params.seed);
    coast = detail_sum(add3(base, scale3(w, 0.8)), params.seed + sum_seed[0], octaves, &coast_fine);
    land = detail_sum(scale3(base, sum_scale[1]), params.seed + sum_seed[1], octaves);
    sea = detail_sum(scale3(base, sum_scale[2]), params.seed + sum_seed[2], octaves);
  }
  const Rel<double> r{-0.5, 0.0, in.land, 0.0, in.land_m, 0.0, in.sea_m, in.edit_m, 0.0, 0.0};
  return compose<double>(r, coast, coast_fine, land, sea, octaves > 0, params.coast_amp);
}

TileFrame tile_frame(int face, int level, double s0, double t0, unsigned octaves, const ShapeParams& params, const ShapeInputs& centre) {
  TileFrame f;
  f.face = face;
  f.level = level;
  f.coast_amp = static_cast<float>(params.coast_amp);
  f.s0 = s0;
  f.t0 = t0;
  f.centre = unit_at(face, s0, t0);
  // Derivatives by central differences in double, with a step well inside the tile.
  const double h = std::ldexp(2.0 / tile_quads, -level) * 0.25;
  auto u = [&](double ds, double dt) { return unit_at(face, s0 + ds, t0 + dt); };
  auto w = [&](double ds, double dt) { return warp_at(scale3(u(ds, dt), params.base_freq), params.seed); };
  auto tof = [](const Vec3d& v) { return Vec3f{float(v[0]), float(v[1]), float(v[2])}; };
  const Vec3d up = u(h, 0), um = u(-h, 0), vp = u(0, h), vm = u(0, -h), c = f.centre;
  const Vec3d pp = u(h, h), pm = u(h, -h), mp = u(-h, h), mm = u(-h, -h);
  for (int k = 0; k < 3; ++k) {
    f.js[k] = float((up[k] - um[k]) / (2 * h));
    f.jt[k] = float((vp[k] - vm[k]) / (2 * h));
    f.hss[k] = float((up[k] - 2 * c[k] + um[k]) / (h * h));
    f.htt[k] = float((vp[k] - 2 * c[k] + vm[k]) / (h * h));
    f.hst[k] = float((pp[k] - pm[k] - mp[k] + mm[k]) / (4 * h * h));
  }
  const Vec3d w0 = w(0, 0), wsp = w(h, 0), wsm = w(-h, 0), wtp = w(0, h), wtm = w(0, -h);
  const Vec3d wpp = w(h, h), wpm = w(h, -h), wmp = w(-h, h), wmm = w(-h, -h);
  for (int k = 0; k < 3; ++k) {
    f.warp[k] = float(w0[k]);
    f.warp_s[k] = float((wsp[k] - wsm[k]) / (2 * h));
    f.warp_t[k] = float((wtp[k] - wtm[k]) / (2 * h));
    f.warp_ss[k] = float((wsp[k] - 2 * w0[k] + wsm[k]) / (h * h));
    f.warp_tt[k] = float((wtp[k] - 2 * w0[k] + wtm[k]) / (h * h));
    f.warp_st[k] = float((wpp[k] - wpm[k] - wmp[k] + wmm[k]) / (4 * h * h));
  }
  // Anchors: each sum's lattice position at the centre, split into an integer cell and a
  // fraction, so the GPU only ever adds small float offsets to small float fractions.
  const Vec3d base = scale3(c, params.base_freq);
  const std::array<Vec3d, 3> origin{add3(base, scale3(w0, 0.8)), scale3(base, sum_scale[1]), scale3(base, sum_scale[2])};
  for (int s = 0; s < 3; ++s) {
    double gain = 1.0;
    for (unsigned o = 0; o < std::min(octaves, max_shape_octaves); ++o) {
      for (int k = 0; k < 3; ++k) {
        const double p = origin[s][k] * gain, fl = std::floor(p);
        f.anchors[s][o].cell[k] = wrap_cell(fl);
        f.anchors[s][o].frac[k] = float(p - fl);
      }
      gain *= octave_gain;
    }
  }
  (void)tof;
  // Reference heights: the centre's own side of the coast, so a tile away from any coast
  // returns only small offsets.
  double c_ref = centre.land - 0.5;
  if (level >= rebase_level && octaves > 0) {
    f.taylor_octaves = std::min(octaves, static_cast<unsigned>(level - 12));
    auto g = [&](double ds, double dt) {
      const Vec3d b = scale3(u(ds, dt), params.base_freq);
      return params.coast_amp * detail_sum(add3(b, scale3(w(ds, dt), 0.8)), params.seed + sum_seed[0], f.taylor_octaves);
    };
    const double g0 = g(0, 0), gsp = g(h, 0), gsm = g(-h, 0), gtp = g(0, h), gtm = g(0, -h);
    f.c_s = float((gsp - gsm) / (2 * h));
    f.c_t = float((gtp - gtm) / (2 * h));
    f.c_ss = float((gsp - 2 * g0 + gsm) / (h * h));
    f.c_tt = float((gtp - 2 * g0 + gtm) / (h * h));
    f.c_st = float((g(h, h) - g(h, -h) - g(-h, h) + g(-h, -h)) / (4 * h * h));
    c_ref += g0;
  }
  f.c_ref = float(c_ref);
  f.land_m_ref = float(centre.land_m);
  f.sea_m_ref = float(centre.sea_m);
  f.h_ref = float((c_ref >= 0.0 ? double(f.land_m_ref) : double(f.sea_m_ref)) + centre.edit_m);
  f.off_land = float(double(f.land_m_ref) + centre.edit_m - double(f.h_ref));
  f.off_sea = float(double(f.sea_m_ref) + centre.edit_m - double(f.h_ref));
  return f;
}

float shape_height_gpu(const std::array<float, 4>& in, const Vec3f& unit, float ds, float dt, unsigned octaves, std::uint32_t seed,
                       float base_freq, const TileFrame& frame) {
  octaves = std::min(octaves, max_shape_octaves);
  float sums[3] = {0.0f, 0.0f, 0.0f}, fine[3] = {0.0f, 0.0f, 0.0f};  // fine: octaves from fine_octave.
  if (octaves > 0) {
    if (frame.level < rebase_level) {
      // Direct: lattice coordinates stay small enough for float at these levels.
      const Vec3f base = scale3(unit, base_freq);
      const Vec3f w = warp_at_f(base, seed);
      const std::array<Vec3f, 3> p{add3(base, scale3(w, 0.8f)), scale3(base, float(sum_scale[1])), scale3(base, float(sum_scale[2]))};
      for (int s = 0; s < 3; ++s) {
        float amp = 0.5f;
        Vec3f q = p[s];
        for (unsigned o = 0; o < octaves; ++o) {
          (o >= fine_octave ? fine[s] : sums[s]) += amp * noise_at_f(q, seed + sum_seed[s] + o * octave_seed_step);
          amp *= 0.5f;
          q = scale3(q, float(octave_gain));
        }
      }
    } else {
      // Rebased: offsets from the tile centre come from Taylor expansions in face
      // coordinates, which stay accurate in float because the offsets are tiny.
      Vec3f du{}, dw{};
      for (int k = 0; k < 3; ++k) {
        du[k] = frame.js[k] * ds + frame.jt[k] * dt + 0.5f * (frame.hss[k] * ds * ds + 2.0f * frame.hst[k] * ds * dt + frame.htt[k] * dt * dt);
        dw[k] = frame.warp_s[k] * ds + frame.warp_t[k] * dt +
                0.5f * (frame.warp_ss[k] * ds * ds + 2.0f * frame.warp_st[k] * ds * dt + frame.warp_tt[k] * dt * dt);
      }
      const Vec3f dbase = scale3(du, base_freq);
      const std::array<Vec3f, 3> delta{add3(dbase, scale3(dw, 0.8f)), scale3(dbase, float(sum_scale[1])), scale3(dbase, float(sum_scale[2]))};
      for (int s = 0; s < 3; ++s) {
        // The coast sum's first taylor_octaves come from the frame's expansion instead.
        const unsigned first = s == 0 ? frame.taylor_octaves : 0u;
        float amp = 0.5f, gain = 1.0f;
        for (unsigned k = 0; k < first; ++k) { amp *= 0.5f; gain *= float(octave_gain); }  // As the shader does.
        for (unsigned o = first; o < octaves; ++o) {
          const auto& a = frame.anchors[s][o];
          std::array<std::int32_t, 3> cell{};
          Vec3f fr{};
          for (int k = 0; k < 3; ++k) {
            const float sum = a.frac[k] + delta[s][k] * gain, fl = std::floor(sum);
            cell[k] = a.cell[k] + static_cast<std::int32_t>(fl);
            fr[k] = sum - fl;
          }
          (s == 0 || o >= fine_octave ? fine[s] : sums[s]) += amp * lattice_noise<float>(cell[0], cell[1], cell[2], fr[0], fr[1], fr[2], seed + sum_seed[s] + o * octave_seed_step);
          amp *= 0.5f;
          gain *= float(octave_gain);
        }
      }
    }
  }
  const float c_taylor = frame.c_s * ds + frame.c_t * dt + 0.5f * (frame.c_ss * ds * ds + 2.0f * frame.c_st * ds * dt + frame.c_tt * dt * dt);
  // in[] are offsets from the tile-centre inputs: land fraction, land and sea relief, edit.
  const Rel<float> r{frame.c_ref, frame.taylor_octaves ? c_taylor : 0.0f, in[0], frame.land_m_ref, in[1], frame.sea_m_ref, in[2], in[3], frame.off_land, frame.off_sea};
  return compose<float>(r, sums[0], fine[0], sums[1] + fine[1], sums[2] + fine[2], octaves > 0, frame.coast_amp);
}

GpuTileFrame pack_gpu_frame(const TileFrame& f, unsigned octaves, const ShapeParams& params, const ShapeInputs& centre, unsigned master_res) {
  GpuTileFrame g{};
  g.level = static_cast<std::uint32_t>(f.level);
  g.taylor_octaves = f.taylor_octaves;
  g.octaves = std::min(octaves, max_shape_octaves);
  g.seed = params.seed;
  g.base_freq = static_cast<float>(params.base_freq);
  g.coast_amp = f.coast_amp;
  g.c_ref = f.c_ref; g.c_s = f.c_s; g.c_t = f.c_t; g.c_ss = f.c_ss; g.c_st = f.c_st; g.c_tt = f.c_tt;
  g.land_m_ref = f.land_m_ref; g.sea_m_ref = f.sea_m_ref; g.off_land = f.off_land; g.off_sea = f.off_sea;
  for (int k = 0; k < 3; ++k) {
    g.js[k] = f.js[k]; g.jt[k] = f.jt[k]; g.hss[k] = f.hss[k]; g.hst[k] = f.hst[k]; g.htt[k] = f.htt[k];
    g.warp_s[k] = f.warp_s[k]; g.warp_t[k] = f.warp_t[k]; g.warp_ss[k] = f.warp_ss[k]; g.warp_st[k] = f.warp_st[k]; g.warp_tt[k] = f.warp_tt[k];
  }
  g.face = f.face;
  g.s0 = static_cast<float>(f.s0);
  g.t0 = static_cast<float>(f.t0);
  g.size = static_cast<float>(std::ldexp(2.0, -f.level));
  g.h_ref = f.h_ref;
  g.in_ref[0] = float(centre.land);
  g.in_ref[1] = float(centre.land_m);
  g.in_ref[2] = float(centre.sea_m);
  g.in_ref[3] = float(centre.edit_m);
  g.res = master_res;
  if (master_res) {
    const double x = (f.s0 + 1.0) * 0.5 * master_res, y = (f.t0 + 1.0) * 0.5 * master_res;
    const double ix = std::floor(x), iy = std::floor(y);
    g.texel_i = static_cast<std::int32_t>(ix);
    g.texel_j = static_cast<std::int32_t>(iy);
    g.texel_fx = static_cast<float>(x - ix);
    g.texel_fy = static_cast<float>(y - iy);
  }
  for (int s = 0; s < 3; ++s)
    for (unsigned o = 0; o < max_shape_octaves; ++o)
      for (int k = 0; k < 3; ++k) {
        g.cell[s][o][k] = f.anchors[s][o].cell[k];
        g.frac[s][o][k] = f.anchors[s][o].frac[k];
      }
  return g;
}

namespace {
std::array<float, 4> catmull_f(float t) {
  const float t2 = t * t, t3 = t2 * t;
  return {0.5f * (-t + 2.0f * t2 - t3), 0.5f * (2.0f - 5.0f * t2 + 3.0f * t3), 0.5f * (t + 4.0f * t2 - 3.0f * t3), 0.5f * (-t2 + t3)};
}
// Texel and fraction along one axis, clamped as sample_master clamps (i0 in [0, res-1]).
void texel_axis(std::int32_t anchor, float frac, float offset, std::int32_t res, std::int32_t& i, float& f) {
  const float x = frac + offset, fl = std::floor(x);
  i = anchor + static_cast<std::int32_t>(fl);
  f = x - fl;
  if (i > res - 1) { f += float(i - (res - 1)); i = res - 1; }
  if (i < 0) { f += float(i); i = 0; }
}
}  // namespace

Float4 sample_inputs_gpu(const std::vector<Float4>& master, const GpuTileFrame& g, float ds, float dt) {
  const std::int32_t res = static_cast<std::int32_t>(g.res), side = res + 1;
  const float half = 0.5f * float(g.res);
  std::int32_t i0, j0;
  float fx, fy;
  texel_axis(g.texel_i, g.texel_fx, ds * half, res, i0, fx);
  texel_axis(g.texel_j, g.texel_fy, dt * half, res, j0, fy);
  const auto wx = catmull_f(fx), wy = catmull_f(fy);
  const std::size_t base = static_cast<std::size_t>(g.face) * static_cast<std::size_t>(side) * static_cast<std::size_t>(side);
  Float4 out{};
  for (int c = 0; c < 4; ++c) {
    float sum = 0.0f;
    for (int b = 0; b < 4; ++b) {
      const std::int32_t j = std::clamp(j0 - 1 + b, 0, res);
      float row = 0.0f;
      for (int a = 0; a < 4; ++a) {
        const std::int32_t i = std::clamp(i0 - 1 + a, 0, res);
        row += wx[a] * (master[base + static_cast<std::size_t>(j) * side + static_cast<std::size_t>(i)][c] - g.in_ref[c]);
      }
      sum += wy[b] * row;
    }
    out[c] = sum;
  }
  return out;
}

}  // namespace planet::world
