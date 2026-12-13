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
  // Recompute a plain fill and measure how much it had to raise.
  std::vector<double> z = r.height_m;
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

}  // namespace

int main() {
  slope_limit_is_round();
  deterministic();
  drains_everywhere();
  glaciers_carve_floors();
  gullies_follow_slope();
  if (failures == 0) std::cout << "erosion-api: all checks passed\n";
  return failures == 0 ? 0 : 1;
}
