// Regional erosion checks. Adversarial ones plant the defect first (8-neighbour slope limit,
// no glaciers, no drainage) and show the measure catches it before trusting it.
#include "planet/erosion.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <numbers>
#include <source_location>
#include <string_view>

namespace {
using namespace planet::erosion;
int failures = 0;

void check(bool condition, std::string_view description, const std::source_location location = std::source_location::current()) {
  if (!condition) {
    std::cerr << location.file_name() << ':' << location.line() << ": " << description << '\n';
    ++failures;
  }
}

// A small, fast region: 128 cells at 106 m (13.6 km), short history.
Params small(std::uint32_t seed = 3) {
  Params p;
  p.size = 128;
  p.spacing_m = 106.0;
  p.seed = seed;
  p.fluvial_steps = 120;
  p.glacial_steps = 10;
  p.rock_unit_m = 3000.0;
  return p;
}

// Roundness of a slope-limited cone: a single low cell in a high plateau, after the limit,
// gives a cone whose contour at a fixed height should be a circle. Ratio of the farthest to
// the nearest contour distance over 64 directions.
double cone_roundness(int neighbours) {
  const int n = 161, c = 80;
  std::vector<double> z(static_cast<std::size_t>(n) * n, 1e6), strength(z.size(), 1.0);
  z[static_cast<std::size_t>(c) * n + c] = 0.0;
  limit_slopes(z, n, 1.0, 1.0, strength, neighbours);
  const double level = 60.0;
  double lo = 1e9, hi = 0;
  for (int a = 0; a < 64; ++a) {
    const double th = 2 * std::numbers::pi * a / 64, dx = std::cos(th), dy = std::sin(th);
    double r = 0;
    while (r < 79) {
      const double x = c + r * dx, y = c + r * dy;
      const int ix = static_cast<int>(x), iy = static_cast<int>(y);
      const double tx = x - ix, ty = y - iy;
      const double v = (1 - ty) * ((1 - tx) * z[static_cast<std::size_t>(iy) * n + ix] + tx * z[static_cast<std::size_t>(iy) * n + ix + 1]) +
                       ty * ((1 - tx) * z[static_cast<std::size_t>(iy + 1) * n + ix] + tx * z[static_cast<std::size_t>(iy + 1) * n + ix + 1]);
      if (v >= level) break;
      r += 0.05;
    }
    lo = std::min(lo, r);
    hi = std::max(hi, r);
  }
  return hi / lo;
}

void slope_limit_is_round() {
  const double sixteen = cone_roundness(16), eight = cone_roundness(8);
  std::cout << "cone roundness: 8 neighbours " << eight << ", 16 neighbours " << sixteen << '\n';
  // Planted: 8 neighbours draw an octagon (1/cos 22.5 deg = 1.082).
  check(eight > 1.06, "planted 8-neighbour limit should be caught as octagonal");
  check(sixteen < 1.035, "16-neighbour slope limit should be near round");
  // And it never leaves a slope steeper than the limit along any neighbour.
  const int n = 64;
  std::vector<double> z(static_cast<std::size_t>(n) * n), s(z.size(), 1.0);
  for (int i = 0; i < n * n; ++i) z[static_cast<std::size_t>(i)] = std::fmod(i * 7919.0, 997.0);
  limit_slopes(z, n, 10.0, 0.8, s);
  double worst = 0;
  for (int y = 0; y < n; ++y)
    for (int x = 0; x + 1 < n; ++x) worst = std::max(worst, std::abs(z[static_cast<std::size_t>(y) * n + x + 1] - z[static_cast<std::size_t>(y) * n + x]) / 10.0);
  check(worst <= 0.8 + 1e-9, "no slope above the limit");
}

void deterministic() {
  const Result a = erode_region(small()), b = erode_region(small());
  check(a.height_m == b.height_m, "same seed, same terrain (bit for bit)");
  const Result c = erode_region(small(4));
  check(a.height_m != c.height_m, "another seed, another terrain");
}

// Every cell drains to the edge: after a run, the depth of closed depressions is small (a
// sediment-filled floor drops towards its outlet; a pit would hold water forever).
void drains_everywhere() {
  const Result r = erode_region(small());
  const int n = r.size;
  // Recompute a plain fill of the surface (bedrock plus lake water) and measure how much it
  // had to raise.
  std::vector<double> z = r.height_m;
  for (std::size_t i = 0; i < z.size(); ++i) z[i] += r.lake_m[i];
  // A plain priority flood without gradient.
  double raised = 0;
  {
    std::vector<double> f = z;
    std::vector<char> done(f.size(), 0);
    using Item = std::pair<double, int>;
    std::vector<Item> heap;
    auto push = [&](Item it) { heap.push_back(it); std::push_heap(heap.begin(), heap.end(), std::greater<>()); };
    for (int i = 0; i < n * n; ++i) {
      const int x = i % n, y = i / n;
      if (x == 0 || y == 0 || x == n - 1 || y == n - 1) { push({f[static_cast<std::size_t>(i)], i}); done[static_cast<std::size_t>(i)] = 1; }
    }
    while (!heap.empty()) {
      std::pop_heap(heap.begin(), heap.end(), std::greater<>());
      const auto [zi, i] = heap.back();
      heap.pop_back();
      const int x = i % n, y = i / n;
      for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
          const int xx = x + dx, yy = y + dy;
          if ((dx == 0 && dy == 0) || xx < 0 || yy < 0 || xx >= n || yy >= n) continue;
          const auto j = static_cast<std::size_t>(yy * n + xx);
          if (done[j]) continue;
          done[j] = 1;
          if (f[j] < zi) { raised = std::max(raised, zi - f[j]); f[j] = zi; }
          push({f[j], static_cast<int>(j)});
        }
    }
  }
  std::cout << "deepest closed depression " << raised << " m\n";
  check(raised < 25.0, "closed depressions stay shallow (the network drains to base level)");
  // Real drainage hierarchy: a few large catchments, the trunk draining much of the region.
  const double cell = r.spacing_m * r.spacing_m, total = cell * n * n;
  const double biggest = *std::max_element(r.drainage_m2.begin(), r.drainage_m2.end());
  std::cout << "largest catchment " << biggest / total << " of the region\n";
  check(biggest > 0.02 * total, "a trunk valley drains at least 2% of the region");
}

// Glaciers flatten and widen valley floors: the share of gentle ground rises over the same
// history without them (planted: no glacial phase).
void glaciers_carve_floors() {
  Params with = small(), without = small();
  without.glacial_steps = 0;
  without.fluvial_steps = with.fluvial_steps + with.glacial_steps;
  with.ela_m = 900.0;
  const Result a = erode_region(with), b = erode_region(without);
  const double ice = *std::max_element(a.ice_m.begin(), a.ice_m.end());
  std::cout << "max ice " << ice << " m\n";
  check(ice > 20.0, "glaciers form above the equilibrium line");
  const ReliefStats sa = relief_stats(a.height_m, a.size, a.spacing_m), sb = relief_stats(b.height_m, b.size, b.spacing_m);
  std::cout << "flat share with glaciers " << sa.flat_share << ", without " << sb.flat_share << "; relief " << sa.relief_m << " / " << sb.relief_m << '\n';
  check(sa.flat_share > sb.flat_share, "glaciated region has more flat valley floor than the river-only one");
  check(sa.relief_m > 300.0 && sb.relief_m > 300.0, "both keep mountain relief");
}

// Gullies: none on flat ground, continuous, and running down the slope (stronger variation
// across the slope than along it).
void gullies_follow_slope() {
  const int n = 256;
  const double dx = 10.0;
  std::vector<double> flat(static_cast<std::size_t>(n) * n, 100.0);
  add_gullies(flat, n, dx);
  check(std::all_of(flat.begin(), flat.end(), [](double v) { return v == 100.0; }), "no gullies on flat ground");
  std::vector<double> ramp(static_cast<std::size_t>(n) * n);
  for (int y = 0; y < n; ++y)
    for (int x = 0; x < n; ++x) ramp[static_cast<std::size_t>(y) * n + x] = 0.6 * x * dx;  // Slopes down towards -x.
  std::vector<double> g = ramp;
  add_gullies(g, n, dx, 400.0);
  double along = 0, across = 0, jump = 0;
  for (int y = 1; y < n - 1; ++y)
    for (int x = 1; x < n - 1; ++x) {
      const auto i = static_cast<std::size_t>(y) * n + x;
      const double d0 = g[i] - ramp[i];
      along += std::abs(d0 - (g[i + 1] - ramp[i + 1]));
      across += std::abs(d0 - (g[i + n] - ramp[i + n]));
      jump = std::max(jump, std::abs(d0 - (g[i + 1] - ramp[i + 1])));
    }
  std::cout << "gully variation across/along slope " << across / along << ", largest step " << jump << " m\n";
  check(across > 1.5 * along, "gullies run down the slope");
  check(jump < 6.0, "gully surface has no jumps between neighbouring cells");
}


// The GPU-shaped kernels (iterative fill, pointer-doubling area, pointer-jumping incision,
// iterative slope limit) give the reference's terrain: equal to rounding over rivers and
// glaciers, and the same relief statistics over a whole history. Planted: a 0.1% change in
// erodibility must show up as a real difference, or the comparison proves nothing.
void gpu_shaped_matches_reference() {
  Params p = small();
  p.fluvial_steps = 20;
  p.glacial_steps = 2;
  p.ela_m = 300.0;
  Params q = p;
  q.gpu_shaped = true;
  const Result a = erode_region(p), b = erode_region(q);
  auto max_diff = [](const std::vector<double>& x, const std::vector<double>& y) {
    double d = 0;
    for (std::size_t i = 0; i < x.size(); ++i) d = std::max(d, std::abs(x[i] - y[i]));
    return d;
  };
  const double dh = max_diff(a.height_m, b.height_m), dl = max_diff(a.lake_m, b.lake_m);
  Params planted = q;
  planted.erodibility *= 1.001;
  const double dp = max_diff(a.height_m, erode_region(planted).height_m);
  const KernelCounts& k = b.kernels;
  std::cout << "GPU-shaped vs reference: height " << dh << " m, lake " << dl << " m (planted 0.1% K: " << dp << " m); passes per step: fill <= "
            << k.fill_max << ", area rounds <= " << k.area_rounds_max << ", incision rounds <= " << k.incision_rounds_max << ", slope <= " << k.slope_max
            << '\n';
  check(dh < 1e-6 && dl < 1e-6, "GPU-shaped kernels reproduce the reference terrain");
  check(dp > 1e-3, "planted erodibility change is caught");
  const int log_cells = static_cast<int>(std::ceil(std::log2(double(p.size) * p.size)));
  check(k.area_rounds_max <= log_cells + 1 && k.incision_rounds_max <= log_cells + 1, "pointer jumping needs at most log2(cells) rounds");
  check(k.fill_max > 0 && k.slope_max > 0, "pass counts are recorded");

  // Whole history: statistics agree (cell values may part once a random receiver choice tips).
  Params full = small(), full_gpu = small();
  full_gpu.gpu_shaped = true;
  const Result c = erode_region(full), d = erode_region(full_gpu);
  const ReliefStats sc = relief_stats(c.height_m, c.size, c.spacing_m), sd = relief_stats(d.height_m, d.size, d.spacing_m);
  std::cout << "whole run: slope " << sc.slope_mean_deg << " / " << sd.slope_mean_deg << " deg, flat " << sc.flat_share << " / " << sd.flat_share << '\n';
  check(std::abs(sc.slope_mean_deg - sd.slope_mean_deg) < 0.5 && std::abs(sc.flat_share - sd.flat_share) < 0.03, "whole-run statistics agree");
}

// Glacier-dug basins become lakes (water over bedrock), no deeper than a few hundred metres.
// Planted: with glacial_lakes off they fill with sediment, so the lake layer is empty.
void glacial_lakes_are_bounded() {
  Params p = small();
  p.ela_m = 600.0;
  const Result a = erode_region(p);
  p.glacial_lakes = false;
  const Result b = erode_region(p);
  const double deepest = *std::max_element(a.lake_m.begin(), a.lake_m.end());
  const double none = *std::max_element(b.lake_m.begin(), b.lake_m.end());
  std::cout << "deepest glacial lake " << deepest << " m (sediment-filled: " << none << " m)\n";
  check(deepest < 320.0, "glacial overdeepening stops near 300 m");
  check(none == 0.0, "sediment-filled run reports no lakes");
}

// Two-scale bake: a refined square of a coarse belt keeps the belt's shape (correlated with
// the upsampled belt), receives the belt's rivers across its edges, and so drains far more
// area through its largest valley than a stand-alone region of the same size. Planted: the
// same square with no inflow.
void refined_region_inherits_belt() {
  Params belt = small();
  belt.size = 96;
  belt.spacing_m = 424.0;
  belt.belt_width_m = 10000.0;
  belt.glacial_steps = 0;
  belt.fluvial_steps = 80;
  const Result b = erode_region(belt);
  Params fine = small();
  fine.fluvial_steps = 20;
  fine.glacial_steps = 0;
  const Result r = refine_region(b, 40, 40, 16, 8, fine);
  Params stand = fine;
  stand.size = 128;
  stand.spacing_m = 53.0;
  const Result s = erode_region(stand);
  const double cell = 53.0 * 53.0;
  const double big_r = *std::max_element(r.drainage_m2.begin(), r.drainage_m2.end()) / cell;
  const double big_s = *std::max_element(s.drainage_m2.begin(), s.drainage_m2.end()) / cell;
  // Correlation with the belt surface over the square.
  double sx = 0, sy = 0, sxx = 0, syy = 0, sxy = 0;
  const int n = r.size;
  for (int y = 0; y < n; ++y)
    for (int x = 0; x < n; ++x) {
      const int cx = 40 + x / 8, cy = 40 + y / 8;
      const double a = b.height_m[static_cast<std::size_t>(cy) * b.size + cx], c = r.height_m[static_cast<std::size_t>(y) * n + x];
      sx += a; sy += c; sxx += a * a; syy += c * c; sxy += a * c;
    }
  const double m = double(n) * n, corr = (sxy - sx * sy / m) / std::sqrt((sxx - sx * sx / m) * (syy - sy * sy / m));
  std::cout << "refined region: largest catchment " << big_r << " cells (stand-alone " << big_s << "), correlation with belt " << corr << '\n';
  check(big_r > 2.0 * big_s, "belt rivers flow into the refined region");
  check(corr > 0.8, "refined region keeps the belt's ranges and valleys");
}
}  // namespace

int main() {
  slope_limit_is_round();
  deterministic();
  drains_everywhere();
  glaciers_carve_floors();
  gullies_follow_slope();
  gpu_shaped_matches_reference();
  glacial_lakes_are_bounded();
  refined_region_inherits_belt();
  if (failures == 0) std::cout << "erosion-api: all checks passed\n";
  return failures == 0 ? 0 : 1;
}
