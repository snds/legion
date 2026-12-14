#include "planet/erosion.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <queue>
#include <utility>

namespace planet::erosion {
namespace {

constexpr int kOX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr int kOY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

std::uint32_t mix(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
  std::uint32_t v = a * 374761393u + b * 668265263u + c * 2246822519u + d * 3266489917u;
  v = (v ^ (v >> 13)) * 1274126177u;
  return v ^ (v >> 16);
}
// Uniform in [-0.5, 0.5).
double signed_unit(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
  return double(mix(a, b, c, d) & 0xffffffu) / double(0x1000000) - 0.5;
}
double unit01(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) { return signed_unit(a, b, c, d) + 0.5; }

// Smooth value noise in [-0.5, 0.5] at wavelength wl_m.
double value_noise(double x_m, double y_m, double wl_m, std::uint32_t octave, std::uint32_t seed) {
  const double fx = x_m / wl_m, fy = y_m / wl_m;
  const double ix = std::floor(fx), iy = std::floor(fy);
  double tx = fx - ix, ty = fy - iy;
  tx = tx * tx * (3 - 2 * tx);
  ty = ty * ty * (3 - 2 * ty);
  auto at = [&](double cx, double cy) {
    return signed_unit(static_cast<std::uint32_t>(static_cast<std::int64_t>(cx)), static_cast<std::uint32_t>(static_cast<std::int64_t>(cy)), octave, seed);
  };
  return (1 - ty) * ((1 - tx) * at(ix, iy) + tx * at(ix + 1, iy)) + ty * ((1 - tx) * at(ix, iy + 1) + tx * at(ix + 1, iy + 1));
}

struct Grid {
  int n = 0;
  double dx = 0;
  [[nodiscard]] int id(int x, int y) const { return y * n + x; }
  [[nodiscard]] bool edge(int i) const {
    const int x = i % n, y = i / n;
    return x == 0 || y == 0 || x == n - 1 || y == n - 1;
  }
  [[nodiscard]] double step(int k) const { return (k & 1) ? dx * std::numbers::sqrt2 : dx; }
};

// Depression fill, lowest first from the edges (a Dijkstra form of Barnes et al. 2014): a
// cell keeps its height if it is above its lowest neighbour's fill; otherwise it sits drop_m
// per cell (times the step length) above the neighbour that gives the lowest such level. This
// is the same surface the GPU's iterative fill converges to, to the bit.
void fill_depressions(const Grid& g, std::vector<double>& z, double drop_m) {
  using Item = std::pair<double, int>;
  std::priority_queue<Item, std::vector<Item>, std::greater<Item>> q;  // Ties: lower index first.
  const int n = static_cast<int>(z.size());
  std::vector<char> state(n, 0);  // 0 unseen, 1 queued, 2 final.
  std::vector<double> best(n, 1e300);
  std::vector<char> kept(n, 0);
  for (int i = 0; i < n; ++i)
    if (g.edge(i)) { q.push({z[i], i}); state[i] = 1; best[i] = z[i]; }
  while (!q.empty()) {
    const auto [zi, i] = q.top();
    q.pop();
    if (state[i] == 2 || zi != best[i]) continue;
    state[i] = 2;
    z[i] = zi;
    const int x = i % g.n, y = i / g.n;
    for (int k = 0; k < 8; ++k) {
      const int xx = x + kOX[k], yy = y + kOY[k];
      if (xx < 0 || yy < 0 || xx >= g.n || yy >= g.n) continue;
      const int j = g.id(xx, yy);
      if (state[j] == 2 || g.edge(j)) continue;
      if (state[j] == 0) {
        // First (so lowest) neighbour to finish: it decides whether j is flooded.
        state[j] = 1;
        if (z[j] > zi) {
          kept[j] = 1;
          best[j] = z[j];
          q.push({z[j], j});
          continue;
        }
      } else if (kept[j]) {
        continue;
      }
      const double cand = zi + drop_m * ((k & 1) ? std::numbers::sqrt2 : 1.0);
      if (cand < best[j]) {
        best[j] = cand;
        q.push({cand, j});
      }
    }
  }
}

// Shallow-ice glacier on a grid coarsened by factor c: mass balance beta (s - ELA), capped;
// deformation (Glen n = 3) plus sliding u = Cs tau^2 (capped), explicit, warm-started.
// Diffusivity is capped where the shallow-ice approximation overstates flow on steep beds.
struct Glacier {
  int nc = 0, c = 1;
  double dx = 0;
  std::vector<double> thickness;

  void run(const Grid& g, const std::vector<double>& bed_fine, double ela, int iterations, std::vector<double>& slide_fine,
           std::vector<double>& thick_fine) {
    nc = g.n / c;
    dx = g.dx * c;
    const int cells = nc * nc;
    std::vector<double> bed(cells, 0.0);
    for (int y = 0; y < nc; ++y)
      for (int x = 0; x < nc; ++x) {
        double sum = 0;
        for (int j = 0; j < c; ++j)
          for (int i = 0; i < c; ++i) sum += bed_fine[g.id(x * c + i, y * c + j)];
        bed[y * nc + x] = sum / (c * c);
      }
    if (static_cast<int>(thickness.size()) != cells) thickness.assign(cells, 0.0);
    constexpr double glen = 2.0 * 7.6e-17 / 5.0;  // 2A/(n+2), A = 2.4e-24 Pa^-3 s^-1 in years.
    constexpr double rho_g = 917.0 * 9.81;
    constexpr double sliding = 1e-9, max_sliding = 300.0, max_diffusivity = 3e5;
    constexpr double beta = 0.007, max_balance = 2.0;
    std::vector<double> surface(cells), diffusivity(cells), slide(cells, 0.0), next(cells);
    for (int it = 0; it < iterations; ++it) {
      for (int i = 0; i < cells; ++i) surface[i] = bed[i] + thickness[i];
      double dmax = 1e-9;
      for (int y = 0; y < nc; ++y)
        for (int x = 0; x < nc; ++x) {
          const int i = y * nc + x;
          const double h = thickness[i];
          if (h <= 0 || x == 0 || y == 0 || x == nc - 1 || y == nc - 1) {
            diffusivity[i] = 0;
            slide[i] = 0;
            continue;
          }
          const double gx = (surface[i + 1] - surface[i - 1]) / (2 * dx), gy = (surface[i + nc] - surface[i - nc]) / (2 * dx);
          const double g2 = gx * gx + gy * gy, grad = std::sqrt(g2);
          const double tau = rho_g * h * grad;
          const double u_slide = std::min(sliding * tau * tau, max_sliding);
          slide[i] = u_slide;
          const double d = glen * rho_g * rho_g * rho_g * std::pow(h, 5.0) * g2 + u_slide * h / std::max(grad, 1e-6);
          diffusivity[i] = std::min(d, max_diffusivity);
          dmax = std::max(dmax, diffusivity[i]);
        }
      const double dt = std::min(5.0, 0.2 * dx * dx / dmax);
      for (int y = 1; y < nc - 1; ++y)
        for (int x = 1; x < nc - 1; ++x) {
          const int i = y * nc + x;
          auto flux = [&](int j) { return 0.5 * (diffusivity[i] + diffusivity[j]) * (surface[j] - surface[i]) / (dx * dx); };
          const double div = flux(i + 1) + flux(i - 1) + flux(i + nc) + flux(i - nc);
          const double balance = std::min(max_balance, beta * (surface[i] - ela));
          next[i] = std::max(0.0, thickness[i] + dt * (div + balance));
        }
      for (int y = 1; y < nc - 1; ++y)
        for (int x = 1; x < nc - 1; ++x) thickness[y * nc + x] = next[y * nc + x];
    }
    // Back to the fine grid, bilinear.
    for (int y = 0; y < g.n; ++y)
      for (int x = 0; x < g.n; ++x) {
        const double fx = (x + 0.5) / c - 0.5, fy = (y + 0.5) / c - 0.5;
        const int ix = std::clamp(static_cast<int>(std::floor(fx)), 0, nc - 2), iy = std::clamp(static_cast<int>(std::floor(fy)), 0, nc - 2);
        const double tx = std::clamp(fx - ix, 0.0, 1.0), ty = std::clamp(fy - iy, 0.0, 1.0);
        auto lerp = [&](const std::vector<double>& v) {
          return (1 - ty) * ((1 - tx) * v[iy * nc + ix] + tx * v[iy * nc + ix + 1]) + ty * ((1 - tx) * v[(iy + 1) * nc + ix] + tx * v[(iy + 1) * nc + ix + 1]);
        };
        slide_fine[g.id(x, y)] = lerp(slide);
        thick_fine[g.id(x, y)] = lerp(thickness);
      }
  }
};


// The GPU-shaped kernels. Each loop body reads only the previous buffer (Jacobi), so every
// cell can run as one GPU thread per pass; the CPU skips cells that cannot change, which does
// not change the result.
struct Kernels {
  const Grid& g;
  int n;
  std::vector<int> anc, anc2, active;
  std::vector<char> ok, ok2;
  std::vector<double> w, w2, al, al2, be, be2;
  std::vector<std::int64_t> cnt, cnt2;
  KernelCounts counts;

  explicit Kernels(const Grid& grid) : g(grid), n(grid.n * grid.n), anc(n), anc2(n), ok(n), ok2(n) {}

  // Basin fill: the lowest surface >= h in which every interior cell is above some neighbour,
  // and a flooded cell sits drop_m per cell above its lowest neighbour.
  void fill(const std::vector<double>& h, std::vector<double>& out, double drop_m) {
    // Warm start: a cell on a strictly descending path to the edge is already final; every
    // other cell starts high and comes down (Planchon & Darboux 2001): W(c) = h(c) if some
    // neighbour is lower than h(c), else the lowest neighbour plus drop, never rising.
    anc.assign(n, -1);
    ok.assign(n, 1);
    for (int i = 0; i < n; ++i) {
      if (g.edge(i)) continue;
      const int x = i % g.n, y = i / g.n;
      int r = -1;
      double low = h[i];
      for (int k = 0; k < 8; ++k) {
        const int j = g.id(x + kOX[k], y + kOY[k]);
        if (h[j] < low) { low = h[j]; r = j; }
      }
      anc[i] = r;
      ok[i] = r >= 0;
    }
    counts.fill_jump_total += jump_and();
    w.resize(n);
    active.clear();
    for (int i = 0; i < n; ++i) {
      w[i] = ok[i] ? h[i] : 1e30;
      if (!ok[i]) active.push_back(i);
    }
    w2 = w;
    int passes = 0;
    for (bool changed = !active.empty(); changed; ++passes) {
      changed = false;
      for (const int i : active) {
        const int x = i % g.n, y = i / g.n;
        double low = 1e300, best = 1e300;
        for (int k = 0; k < 8; ++k) {
          const double wj = w[g.id(x + kOX[k], y + kOY[k])];
          low = std::min(low, wj);
          best = std::min(best, wj + drop_m * ((k & 1) ? std::numbers::sqrt2 : 1.0));
        }
        const double target = h[i] > low ? h[i] : best;
        if (target < w[i]) { w2[i] = target; changed = true; }
      }
      for (const int i : active) w[i] = w2[i];
    }
    counts.fill_max = std::max(counts.fill_max, passes);
    counts.fill_total += passes;
    out = w;
  }

  // ok[i] &= ok[every cell on i's path]; anc = next cell (-1 = path ends). Returns rounds.
  int jump_and() {
    int rounds = 0;
    for (bool any = true; any; ++rounds) {
      any = false;
      for (int i = 0; i < n; ++i) {
        const int a = anc[i];
        if (a < 0) { anc2[i] = -1; ok2[i] = ok[i]; continue; }
        ok2[i] = ok[i] && ok[a];
        anc2[i] = anc[a];
        any = any || anc2[i] >= 0;
      }
      anc.swap(anc2);
      ok.swap(ok2);
    }
    return rounds;
  }

  // Single-receiver drainage area by pointer doubling: after round k each cell holds the
  // cells within 2^k steps upstream. Integer counts, so the order of the sums cannot matter.
  void area(const std::vector<int>& receiver, std::vector<double>& out, const std::vector<double>& inflow) {
    cnt.assign(n, 1);
    if (!inflow.empty())
      for (int i = 0; i < n; ++i) cnt[i] += static_cast<std::int64_t>(std::round(inflow[i]));
    cnt2.resize(n);
    for (int i = 0; i < n; ++i) anc[i] = receiver[i] != i ? receiver[i] : -1;
    int rounds = 0;
    for (bool any = true; any; ++rounds) {
      any = false;
      cnt2 = cnt;
      for (int d = 0; d < n; ++d)
        if (anc[d] >= 0) cnt2[anc[d]] += cnt[d];  // GPU: integer atomic add.
      for (int d = 0; d < n; ++d) {
        anc2[d] = anc[d] >= 0 ? anc[anc[d]] : -1;
        any = any || anc2[d] >= 0;
      }
      anc.swap(anc2);
      cnt.swap(cnt2);
    }
    counts.area_rounds_max = std::max(counts.area_rounds_max, rounds);
    counts.area_rounds_total += rounds;
    out.resize(n);
    for (int i = 0; i < n; ++i) out[i] = double(cnt[i]) * g.dx * g.dx;
  }


  // A lake cell (lake[i]) is a local base level at its water surface: not cut, and the end of
  // the maps that flow into it.
  void incise(std::vector<double>& h, const std::vector<int>& receiver, const std::vector<double>& f, const std::vector<double>& water,
              const std::vector<char>& lake) {
    al.resize(n); be.resize(n); al2.resize(n); be2.resize(n);
    for (int i = 0; i < n; ++i) {
      if (lake[i]) { al[i] = 0; be[i] = water[i]; anc[i] = -1; continue; }
      if (receiver[i] == i) { al[i] = 0; be[i] = h[i]; anc[i] = -1; continue; }
      al[i] = f[i] / (1 + f[i]);
      be[i] = h[i] / (1 + f[i]);
      anc[i] = receiver[i];
    }
    int rounds = 0;
    for (bool any = true; any; ++rounds) {
      any = false;
      for (int c = 0; c < n; ++c) {
        const int a = anc[c];
        if (a < 0) { al2[c] = al[c]; be2[c] = be[c]; anc2[c] = -1; continue; }
        al2[c] = al[c] * al[a];
        be2[c] = al[c] * be[a] + be[c];
        anc2[c] = anc[a];
        any = any || anc2[c] >= 0;
      }
      anc.swap(anc2); al.swap(al2); be.swap(be2);
    }
    counts.incision_rounds_max = std::max(counts.incision_rounds_max, rounds);
    counts.incision_rounds_total += rounds;
    // No cell cut below its receiver (one local pass).
    for (int i = 0; i < n; ++i)
      if (!lake[i]) h[i] = std::max(be[i], receiver[i] != i ? be[receiver[i]] : be[i]);
  }

  // Slope limit by iteration: z_j = min(z_j, z_i + cap_j d_ij), the same fixed point as the
  // lowest-first queue. Only cells next to a change are revisited.
  void limit(std::vector<double>& z, double critical, const std::vector<double>& strength, int neighbours) {
    static constexpr int KX[16] = {1, 1, 0, -1, -1, -1, 0, 1, 2, 1, -1, -2, -2, -1, 1, 2};
    static constexpr int KY[16] = {0, 1, 1, 1, 0, -1, -1, -1, 1, 2, 2, 1, -1, -2, -2, -1};
    static const double KD[16] = {1, std::numbers::sqrt2, 1, std::numbers::sqrt2, 1, std::numbers::sqrt2, 1, std::numbers::sqrt2,
                                  std::sqrt(5.0), std::sqrt(5.0), std::sqrt(5.0), std::sqrt(5.0), std::sqrt(5.0), std::sqrt(5.0), std::sqrt(5.0), std::sqrt(5.0)};
    const int count = neighbours >= 16 ? 16 : 8;
    std::vector<char> mark(n, 1), next_mark(n, 0);
    w2 = z;
    int passes = 0;
    for (bool changed = true; changed; ++passes) {
      changed = false;
      std::fill(next_mark.begin(), next_mark.end(), 0);
      for (int j = 0; j < n; ++j) {
        if (!mark[j]) continue;
        const int x = j % g.n, y = j / g.n;
        double m = z[j];
        const double cap = critical * strength[j] * g.dx;
        for (int k = 0; k < count; ++k) {
          const int xx = x + KX[k], yy = y + KY[k];
          if (xx < 0 || yy < 0 || xx >= g.n || yy >= g.n) continue;
          m = std::min(m, z[yy * g.n + xx] + cap * KD[k]);
        }
        if (m < z[j]) {
          w2[j] = m;
          changed = true;
          for (int k = 0; k < count; ++k) {
            const int xx = x + KX[k], yy = y + KY[k];
            if (xx >= 0 && yy >= 0 && xx < g.n && yy < g.n) next_mark[yy * g.n + xx] = 1;
          }
          next_mark[j] = 1;
        }
      }
      for (int j = 0; j < n; ++j)
        if (mark[j]) z[j] = w2[j];
      mark.swap(next_mark);
    }
    counts.slope_max = std::max(counts.slope_max, passes);
    counts.slope_total += passes;
  }
};

}  // namespace

void limit_slopes(std::vector<double>& z, int size, double spacing_m, double critical_slope, const std::vector<double>& strength,
                  int neighbours) {
  static constexpr int KX[16] = {1, 1, 0, -1, -1, -1, 0, 1, 2, 1, -1, -2, -2, -1, 1, 2};
  static constexpr int KY[16] = {0, 1, 1, 1, 0, -1, -1, -1, 1, 2, 2, 1, -1, -2, -2, -1};
  const int count = neighbours >= 16 ? 16 : 8;
  using Item = std::pair<double, int>;
  std::priority_queue<Item, std::vector<Item>, std::greater<Item>> q;
  for (int i = 0; i < static_cast<int>(z.size()); ++i) q.push({z[i], i});
  std::vector<char> done(z.size(), 0);
  while (!q.empty()) {
    const auto [zi, i] = q.top();
    q.pop();
    if (done[i] || zi != z[i]) continue;
    done[i] = 1;
    const int x = i % size, y = i / size;
    for (int k = 0; k < count; ++k) {
      const int xx = x + KX[k], yy = y + KY[k];
      if (xx < 0 || yy < 0 || xx >= size || yy >= size) continue;
      const int j = yy * size + xx;
      if (done[j]) continue;
      const double cap = z[i] + critical_slope * strength[j] * spacing_m * std::sqrt(double(KX[k] * KX[k] + KY[k] * KY[k]));
      if (z[j] > cap) {
        z[j] = cap;
        q.push({cap, j});
      }
    }
  }
}

Result erode_region(const Params& p) { return erode_region(p, {}); }

Result erode_region(const Params& p, const StageHook& hook) {
  const Grid g{p.size, p.spacing_m};
  const int n = p.size * p.size;
  Result r;
  r.size = p.size;
  r.spacing_m = p.spacing_m;
  r.origin_x_m = p.origin_x_m;
  r.origin_y_m = p.origin_y_m;
  std::vector<double>& h = r.height_m;
  h.assign(n, 0.0);
  std::vector<double> uplift(n), erod(n, 1.0), strength(n, 1.0);

  // Starting surface, uplift field and rock units.
  for (int y = 0; y < g.n; ++y)
    for (int x = 0; x < g.n; ++x) {
      const int i = g.id(x, y);
      const double xm = x * g.dx, ym = y * g.dx;
      double amp = p.initial_relief_m, z = p.initial_relief_m;
      std::uint32_t o = 0;
      for (double wl = 8000.0; wl > 200.0; wl *= 0.5, ++o, amp *= 0.55) z += amp * value_noise(xm, ym, wl, o, p.seed);
      h[i] = p.initial_height_m.empty() ? z : p.initial_height_m[i] + (z - p.initial_relief_m);
      uplift[i] = p.uplift_m_per_yr * (1.0 + p.uplift_variation * value_noise(xm, ym, 15000.0, 99, p.seed));
      if (p.belt_width_m > 0) {
        const double a = p.belt_angle_deg * std::numbers::pi / 180.0, half = 0.5 * g.n * g.dx;
        const double along = (xm - half) * std::cos(a) + (ym - half) * std::sin(a);
        const double across = -(xm - half) * std::sin(a) + (ym - half) * std::cos(a) + 0.35 * p.belt_width_m * value_noise(along, 0.0, 20000.0, 98, p.seed) * 2.0;
        const double q = across / p.belt_width_m;
        uplift[i] *= p.belt_floor + (1.0 - p.belt_floor) * std::exp(-q * q);
      }
      if (!p.uplift_field_m_per_yr.empty()) uplift[i] = p.uplift_field_m_per_yr[i];
      double unit_erod = 1.0, unit_strength = 1.0;
      if (p.rock_unit_m > 0) {
        // Voronoi rock units: each block its own hardness; contacts between blocks are weaker.
        const double fx = xm / p.rock_unit_m, fy = ym / p.rock_unit_m;
        const double ix = std::floor(fx), iy = std::floor(fy);
        double d1 = 1e9, d2 = 1e9, hard = 0.5;
        for (int j = -1; j <= 1; ++j)
          for (int k = -1; k <= 1; ++k) {
            const auto cx = static_cast<std::uint32_t>(static_cast<std::int64_t>(ix) + k), cy = static_cast<std::uint32_t>(static_cast<std::int64_t>(iy) + j);
            const double px = ix + k + 0.5 + 0.8 * signed_unit(cx, cy, 130, p.seed), py = iy + j + 0.5 + 0.8 * signed_unit(cx, cy, 131, p.seed);
            const double d = std::hypot(fx - px, fy - py);
            if (d < d1) {
              d2 = d1;
              d1 = d;
              hard = unit01(cx, cy, 132, p.seed);
            } else if (d < d2) {
              d2 = d;
            }
          }
        const double inside = std::min(1.0, (d2 - d1) * p.rock_unit_m / 250.0);  // 0 on a contact.
        unit_erod = 1.0 + (std::exp(std::log(0.3) * hard) * 1.6 - 1.0) * inside + (1.0 - inside) * 0.6;
        unit_strength = 1.0 + (0.35 * hard - 0.15) * inside;
      }
      erod[i] = unit_erod * std::max(0.25, 1.0 + p.lithology * 1.6 * (value_noise(xm, ym, 4000.0, 120, p.seed) + 0.5 * value_noise(xm, ym, 1500.0, 121, p.seed)));
      strength[i] = unit_strength * std::max(0.45, 1.0 + p.lithology * 0.9 * (value_noise(xm, ym, 1200.0, 122, p.seed) + 0.5 * value_noise(xm, ym, 500.0, 123, p.seed)));
      if (p.joints > 0) {
        // Fracture-scale rock (ridged noise, 300 m and 120 m, in the shared belt frame): hard
        // buttresses and soft couloirs that break the slope limit's planar faces.
        const double bx = xm + p.origin_x_m, by = ym + p.origin_y_m;
        const double r1 = 1.0 - 2.0 * std::abs(value_noise(bx, by, 300.0, 140, p.seed));
        const double r2 = 1.0 - 2.0 * std::abs(value_noise(bx, by, 120.0, 141, p.seed));
        // Strengthen only: the slope limit is a min-path transform, so any weak cell lowers
        // everything behind it (weakening gave 40% flat basins). Hard ribs make cliffs instead.
        strength[i] *= 1.0 + p.joints * std::max(0.0, 0.65 * r1 + 0.35 * r2);
      }
    }

  const double critical = std::tan(p.critical_slope_deg * std::numbers::pi / 180.0);
  std::vector<double> fill(n), area(n), slide(n, 0.0), thick(n, 0.0), next(n);
  std::vector<int> receiver(n), stack, pending;
  std::vector<char> lake(n, 0);
  std::vector<double> rdist(n);
  std::vector<int> donor_start(n + 1), donors(n);
  stack.reserve(n);
  r.ice_m.assign(n, 0.0);
  Kernels kern(g);
  Glacier ice;
  ice.c = std::max(1, p.ice_coarsen);
  if (!p.initial_ice_m.empty()) {
    // Nested: start from the belt's ice (block means); the ice grid's edge cells never update,
    // so ice keeps flowing in where the belt's glaciers cross the region's edges.
    const int nc = g.n / ice.c;
    ice.thickness.assign(static_cast<std::size_t>(nc) * nc, 0.0);
    for (int y = 0; y < nc; ++y)
      for (int x = 0; x < nc; ++x) {
        double sum = 0;
        for (int j = 0; j < ice.c; ++j)
          for (int k = 0; k < ice.c; ++k) sum += p.initial_ice_m[static_cast<std::size_t>(g.id(x * ice.c + k, y * ice.c + j))];
        ice.thickness[static_cast<std::size_t>(y) * nc + x] = sum / (ice.c * ice.c);
      }
  }

  auto emit = [&](int step, std::string_view stage, const std::vector<double>& v) {
    if (hook) hook(step, stage, v);
  };
  auto emit_int = [&](int step, std::string_view stage, const auto& v) {
    if (!hook) return;
    std::vector<double> d(v.begin(), v.end());
    hook(step, stage, d);
  };
  emit(-1, "uplift_rate", uplift);
  emit(-1, "erodibility", erod);
  emit(-1, "strength", strength);
  if (!p.inflow_cells.empty()) emit(-1, "inflow", p.inflow_cells);
  r.uplift_m_per_yr = uplift;
  const int total = p.fluvial_steps + p.glacial_steps;
  auto t0 = std::chrono::steady_clock::now();
  for (int s = 0; s < total; ++s) {
    const bool glacial = s >= p.fluvial_steps;
    const double dt = glacial ? p.glacial_dt_yr : p.fluvial_dt_yr;
    if (s == p.fluvial_steps) {
      r.fluvial_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
      t0 = std::chrono::steady_clock::now();
    }
    emit(s, "start", h);
    // Uplift first (edges stay at base level), so the fill sees it: uneven uplift on a
    // sediment floor then makes no new pits for the river solve.
    for (int i = 0; i < n; ++i)
      if (!g.edge(i)) h[i] += uplift[i] * dt;
    emit(s, "uplifted", h);
    if (p.gpu_shaped) {
      kern.fill(h, fill, std::max(glacial && !p.glacial_lakes ? p.floor_drop_m : p.fill_drop_m, p.fill_slope * p.spacing_m));
    } else {
      fill = h;
      fill_depressions(g, fill, std::max(glacial && !p.glacial_lakes ? p.floor_drop_m : p.fill_drop_m, p.fill_slope * p.spacing_m));
    }
    // Receivers: a downslope neighbour chosen by slope^2, fresh each step.
    for (int i = 0; i < n; ++i) {
      receiver[i] = i;
      rdist[i] = g.dx;
      if (g.edge(i)) continue;
      const int x = i % g.n, y = i / g.n;
      double w[8], sum = 0;
      for (int k = 0; k < 8; ++k) {
        const double sl = (fill[i] - fill[g.id(x + kOX[k], y + kOY[k])]) / g.step(k);
        w[k] = sl > 0 ? sl * sl : 0.0;
        sum += w[k];
      }
      if (sum <= 0) continue;
      double pick = unit01(static_cast<std::uint32_t>(i), static_cast<std::uint32_t>(s), 7, p.seed) * sum;
      for (int k = 0; k < 8; ++k) {
        if (w[k] <= 0) continue;
        receiver[i] = g.id(x + kOX[k], y + kOY[k]);
        rdist[i] = g.step(k);
        pick -= w[k];
        if (pick <= 0) break;
      }
    }
    emit(s, "fill", fill);
    emit_int(s, "receiver", receiver);
    emit(s, "rdist", rdist);
    // Depressions: filled with sediment, or (glacial phase, glacial_lakes) left as lakes, a
    // water layer whose surface is the local base level.
    const bool lakes = glacial && p.glacial_lakes;
    for (int i = 0; i < n; ++i) {
      lake[i] = lakes && fill[i] > h[i];
      if (!lakes) h[i] = std::max(h[i], fill[i]);
    }
    emit_int(s, "lake", lake);
    emit(s, "filled", h);
    if (p.gpu_shaped) {
      kern.area(receiver, area, p.inflow_cells);
      for (int i = 0; i < n; ++i)
        next[i] = receiver[i] == i ? 0.0 : p.erodibility * erod[i] * dt * std::pow(area[i], p.area_exponent) / rdist[i];
      kern.incise(h, receiver, next, fill, lake);
    } else {
      // Drainage tree order (base level first), via a donor list.
      std::fill(donor_start.begin(), donor_start.end(), 0);
      for (int i = 0; i < n; ++i)
        if (receiver[i] != i) ++donor_start[receiver[i] + 1];
      for (int i = 0; i < n; ++i) donor_start[i + 1] += donor_start[i];
      {
        std::vector<int> cursor(donor_start.begin(), donor_start.end() - 1);
        for (int i = 0; i < n; ++i)
          if (receiver[i] != i) donors[cursor[receiver[i]]++] = i;
      }
      stack.clear();
      for (int i = 0; i < n; ++i) {
        if (receiver[i] != i) continue;
        pending.push_back(i);
        while (!pending.empty()) {
          const int c = pending.back();
          pending.pop_back();
          stack.push_back(c);
          for (int d = donor_start[c]; d < donor_start[c + 1]; ++d) pending.push_back(donors[d]);
        }
      }
      // Single-receiver drainage area, upstream first.
      for (int i = 0; i < n; ++i) area[i] = g.dx * g.dx * (1.0 + (p.inflow_cells.empty() ? 0.0 : std::round(p.inflow_cells[i])));
      for (auto it = stack.rbegin(); it != stack.rend(); ++it)
        if (receiver[*it] != *it) area[receiver[*it]] += area[*it];
      // Implicit stream power along the tree.
      for (const int i : stack) {
        const int rc = receiver[i];
        if (rc == i || lake[i]) continue;
        const double f = p.erodibility * erod[i] * dt * std::pow(area[i], p.area_exponent) / rdist[i];
        const double base = lake[rc] ? fill[rc] : h[rc];
        h[i] = std::max((h[i] + f * base) / (1 + f), base);
      }
    }
    emit(s, "area", area);
    emit(s, "incised", h);
    // Glaciers.
    if (glacial) {
      if (hook) {
        const int nc = g.n / ice.c;
        if (static_cast<int>(ice.thickness.size()) != nc * nc) ice.thickness.assign(static_cast<std::size_t>(nc) * nc, 0.0);
        emit(s, "ice_start", ice.thickness);
      }
      ice.run(g, h, p.ela_m, s == p.fluvial_steps ? 20000 : 3000, slide, thick);
      emit(s, "slide", slide);
      emit(s, "ice", thick);
      for (int i = 0; i < n; ++i) {
        if (g.edge(i)) continue;
        // At most 6 mm/yr, fading to nothing overdeepening_m below the basin's spill level: the adverse
        // slope out of an overdeepening stops the ice eroding (Alley et al. 2003), so glacial
        // lakes reach a few hundred metres at most, as in the Alps.
        const double depth = std::max(0.0, fill[i] - h[i]);
        // Trunk glaciers only (trunk_ice_m > 0): thin ice on every slope at the sliding cap
        // planed whole regions flat; only ice thicker than half to all of trunk_ice_m erodes.
        double trunk = 1.0;
        if (p.trunk_ice_m > 0) {
          const double t = std::clamp((thick[i] - 0.5 * p.trunk_ice_m) / (0.5 * p.trunk_ice_m), 0.0, 1.0);
          trunk = t * t * (3 - 2 * t);
        }
        h[i] -= trunk * std::min(p.glacial_erodibility * slide[i] * dt, 0.006 * dt) * std::max(0.0, 1.0 - depth / p.overdeepening_m);
      }
      r.ice_m = thick;
      emit(s, "glaciated", h);
    }
    // Hillslopes: diffusion, then the slope limit.
    if (p.diffusivity_m2_per_yr > 0) {
      const int sub = std::max(1, static_cast<int>(std::ceil(p.diffusivity_m2_per_yr * dt * 4 / (g.dx * g.dx * 0.8))));
      const double c = p.diffusivity_m2_per_yr * dt / sub / (g.dx * g.dx);
      for (int q = 0; q < sub; ++q) {
        next = h;
        for (int y = 1; y < g.n - 1; ++y)
          for (int x = 1; x < g.n - 1; ++x) {
            const int i = g.id(x, y);
            next[i] = h[i] + c * (h[i - 1] + h[i + 1] + h[i - g.n] + h[i + g.n] - 4 * h[i]);
          }
        h.swap(next);
      }
    }
    emit(s, "diffused", h);
    if (p.gpu_shaped) kern.limit(h, critical, strength, p.slope_neighbours);
    else limit_slopes(h, g.n, g.dx, critical, strength, p.slope_neighbours);
    emit(s, "limited", h);
  }
  r.kernels = kern.counts;
  // Lake depth over the final bedrock (glacial lakes only).
  r.lake_m.assign(n, 0.0);
  if (p.glacial_lakes && p.glacial_steps > 0) {
    if (p.gpu_shaped) kern.fill(h, fill, p.fill_drop_m);
    else { fill = h; fill_depressions(g, fill, p.fill_drop_m); }
    for (int i = 0; i < n; ++i) r.lake_m[i] = fill[i] - h[i];
  }
  const double tail = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  (p.glacial_steps > 0 ? r.glacial_seconds : r.fluvial_seconds) = tail;
  r.drainage_m2 = area;
  return r;
}

void add_gullies(std::vector<double>& z, int size, double spacing_m, double widest_m, double depth_scale, double falloff, std::uint32_t seed) {
  const int n = size * size;
  // Steering surface: the grid smoothed over about a quarter of the widest gully.
  std::vector<double> smooth = z, tmp(n);
  const int radius = std::max(1, static_cast<int>(widest_m / 4 / spacing_m));
  for (int pass = 0; pass < 3; ++pass) {
    for (int y = 0; y < size; ++y)
      for (int x = 0; x < size; ++x) {
        double a = 0;
        for (int k = -radius; k <= radius; ++k) a += smooth[y * size + std::clamp(x + k, 0, size - 1)];
        tmp[y * size + x] = a / (2 * radius + 1);
      }
    for (int y = 0; y < size; ++y)
      for (int x = 0; x < size; ++x) {
        double a = 0;
        for (int k = -radius; k <= radius; ++k) a += tmp[std::clamp(y + k, 0, size - 1) * size + x];
        smooth[y * size + x] = a / (2 * radius + 1);
      }
  }
  std::vector<double> out(n);
  for (int y = 0; y < size; ++y)
    for (int x = 0; x < size; ++x) {
      const int xm = std::max(x - 1, 0), xp = std::min(x + 1, size - 1), ym = std::max(y - 1, 0), yp = std::min(y + 1, size - 1);
      double gx = (smooth[y * size + xp] - smooth[y * size + xm]) / ((xp - xm) * spacing_m);
      double gy = (smooth[yp * size + x] - smooth[ym * size + x]) / ((yp - ym) * spacing_m);
      double sx = gx, sy = gy, height = z[y * size + x], width = widest_m;
      for (int o = 0; width >= 4 * spacing_m; ++o, width *= 0.5) {
        const double slope = std::hypot(gx, gy), steer = std::hypot(sx, sy);
        if (slope < 1e-6 || steer < 1e-6) break;
        const double dx = sx / steer, dy = sy / steer;  // Stripes run down (dx, dy).
        const double px = x * spacing_m / width, py = y * spacing_m / width, fx = std::floor(px), fy = std::floor(py);
        double cs = 0, sn = 0, wsum = 0;
        for (int c = 0; c < 9; ++c) {
          const auto cx = static_cast<std::uint32_t>(static_cast<std::int64_t>(fx) + c % 3 - 1), cy = static_cast<std::uint32_t>(static_cast<std::int64_t>(fy) + c / 3 - 1);
          const double pivx = double(static_cast<std::int64_t>(fx) + c % 3 - 1) + 0.5 + 0.6 * signed_unit(cx, cy, 200 + o, seed);
          const double pivy = double(static_cast<std::int64_t>(fy) + c / 3 - 1) + 0.5 + 0.6 * signed_unit(cx, cy, 300 + o, seed);
          const double ddx = px - pivx, ddy = py - pivy, d2 = ddx * ddx + ddy * ddy;
          const double w = std::pow(std::max(0.0, 1.0 - d2 / 1.44), 3.0);
          if (w <= 0) continue;
          const double phase = 2 * std::numbers::pi * (-ddx * dy + ddy * dx);
          cs += w * std::cos(phase);
          sn += w * std::sin(phase);
          wsum += w;
        }
        if (wsum <= 0) break;
        cs /= wsum;
        sn /= wsum;
        const double len = std::hypot(cs, sn), gain = len > 1e-9 ? std::min(2.0, 1.0 / len) : 2.0;  // Continuous renormalise.
        cs *= gain;
        sn *= gain;
        const double mask = 1.0 - std::pow(1.0 - std::min(1.0, slope / 0.7), 2.0);
        const double depth = depth_scale * 0.035 * width * mask * std::pow(falloff, o);
        height += depth * cs;
        const double across = -depth * 2 * std::numbers::pi / width * sn;
        gx += across * -dy;
        gy += across * dx;
        sx += 0.33 * across * -dy;
        sy += 0.33 * across * dx;
      }
      out[y * size + x] = height;
    }
  z.swap(out);
}

ReliefStats relief_stats(const std::vector<double>& z, int size, double spacing_m, int window) {
  const int w = window > 0 ? std::min(window, size) : size, x0 = (size - w) / 2, y0 = (size - w) / 2;
  std::vector<double> slopes;
  slopes.reserve(static_cast<std::size_t>(w) * w);
  double lo = 1e300, hi = -1e300, sum = 0;
  for (int y = y0; y < y0 + w; ++y)
    for (int x = x0; x < x0 + w; ++x) {
      const int xm = std::max(x - 1, x0), xp = std::min(x + 1, x0 + w - 1), ym = std::max(y - 1, y0), yp = std::min(y + 1, y0 + w - 1);
      const double gx = (z[y * size + xp] - z[y * size + xm]) / ((xp - xm) * spacing_m), gy = (z[yp * size + x] - z[ym * size + x]) / ((yp - ym) * spacing_m);
      slopes.push_back(std::atan(std::hypot(gx, gy)) * 180.0 / std::numbers::pi);
      const double v = z[y * size + x];
      lo = std::min(lo, v);
      hi = std::max(hi, v);
      sum += v;
    }
  ReliefStats st;
  st.relief_m = hi - lo;
  double total = 0;
  for (const double s : slopes) {
    total += s;
    st.flat_share += s < 8.0;
    st.steep_share += s > 40.0;
  }
  const double count = static_cast<double>(slopes.size());
  st.slope_mean_deg = total / count;
  st.flat_share /= count;
  st.steep_share /= count;
  std::nth_element(slopes.begin(), slopes.begin() + static_cast<std::ptrdiff_t>(0.9 * count), slopes.end());
  st.slope_p90_deg = slopes[static_cast<std::size_t>(0.9 * count)];
  st.hypsometric_integral = (sum / count - lo) / std::max(1e-9, hi - lo);
  return st;
}

}  // namespace planet::erosion

namespace planet::erosion {

Result refine_region(const Result& belt, int x0, int y0, int cells, int factor, Params fine) {
  const int nc = belt.size, nf = cells * factor;
  const double dxc = belt.spacing_m, dxf = dxc / factor;
  fine.size = nf;
  fine.spacing_m = dxf;
  fine.origin_x_m = belt.origin_x_m + x0 * belt.spacing_m;
  fine.origin_y_m = belt.origin_y_m + y0 * belt.spacing_m;
  const auto at = [&](const std::vector<double>& v, int x, int y) {
    return v[static_cast<std::size_t>(std::clamp(y, 0, nc - 1)) * nc + std::clamp(x, 0, nc - 1)];
  };
  // Catmull-Rom (heights) and bilinear (uplift) at a point in coarse-cell coordinates.
  const auto cubic = [](double a, double b, double c, double d, double t) {
    return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
  };
  const auto sample_cubic = [&](const std::vector<double>& v, double fx, double fy) {
    const int ix = static_cast<int>(std::floor(fx)), iy = static_cast<int>(std::floor(fy));
    const double tx = fx - ix, ty = fy - iy;
    double row[4];
    for (int j = 0; j < 4; ++j)
      row[j] = cubic(at(v, ix - 1, iy - 1 + j), at(v, ix, iy - 1 + j), at(v, ix + 1, iy - 1 + j), at(v, ix + 2, iy - 1 + j), tx);
    return cubic(row[0], row[1], row[2], row[3], ty);
  };
  const auto sample_linear = [&](const std::vector<double>& v, double fx, double fy) {
    const int ix = static_cast<int>(std::floor(fx)), iy = static_cast<int>(std::floor(fy));
    const double tx = fx - ix, ty = fy - iy;
    return (1 - ty) * ((1 - tx) * at(v, ix, iy) + tx * at(v, ix + 1, iy)) + ty * ((1 - tx) * at(v, ix, iy + 1) + tx * at(v, ix + 1, iy + 1));
  };
  const std::size_t n = static_cast<std::size_t>(nf) * nf;
  fine.initial_height_m.assign(n, 0.0);
  fine.uplift_field_m_per_yr.assign(n, 0.0);
  fine.inflow_cells.assign(n, 0.0);
  const bool belt_ice = !belt.ice_m.empty() && *std::max_element(belt.ice_m.begin(), belt.ice_m.end()) > 0.0;
  if (belt_ice) fine.initial_ice_m.assign(n, 0.0);
  for (int y = 0; y < nf; ++y)
    for (int x = 0; x < nf; ++x) {
      // Fine cell centre in coarse-cell coordinates (coarse cell centres at integers).
      const double fx = x0 + (x + 0.5) / factor - 0.5, fy = y0 + (y + 0.5) / factor - 0.5;
      const std::size_t i = static_cast<std::size_t>(y) * nf + x;
      fine.initial_height_m[i] = sample_cubic(belt.height_m, fx, fy);
      fine.uplift_field_m_per_yr[i] = sample_linear(belt.uplift_m_per_yr, fx, fy);
      if (belt_ice) fine.initial_ice_m[i] = sample_linear(belt.ice_m, fx, fy);
    }
  // Belt rivers flowing in: each belt cell outside the square whose steepest descent (on the
  // depression-filled belt) enters it hands its drainage area to the fine cell one step inside
  // the edge where it crosses.
  const Grid gc{nc, dxc};
  std::vector<double> filled = belt.height_m;
  fill_depressions(gc, filled, 1e-3);
  const auto inside = [&](int x, int y) { return x >= x0 && y >= y0 && x < x0 + cells && y < y0 + cells; };
  for (int y = 1; y < nc - 1; ++y)
    for (int x = 1; x < nc - 1; ++x) {
      if (inside(x, y)) continue;
      const int i = gc.id(x, y);
      int best = -1;
      double drop = 0;
      for (int k = 0; k < 8; ++k) {
        const double d = (filled[i] - filled[gc.id(x + kOX[k], y + kOY[k])]) / gc.step(k);
        if (d > drop) { drop = d; best = k; }
      }
      if (best < 0 || !inside(x + kOX[best], y + kOY[best])) continue;
      // Entry point: the receiver's fine block, on the side facing the donor, one cell in.
      const int rx = x + kOX[best] - x0, ry = y + kOY[best] - y0;
      int fxi = rx * factor + factor / 2, fyi = ry * factor + factor / 2;
      if (kOX[best] > 0) fxi = rx * factor;
      if (kOX[best] < 0) fxi = rx * factor + factor - 1;
      if (kOY[best] > 0) fyi = ry * factor;
      if (kOY[best] < 0) fyi = ry * factor + factor - 1;
      fxi = std::clamp(fxi, 1, nf - 2);
      fyi = std::clamp(fyi, 1, nf - 2);
      fine.inflow_cells[static_cast<std::size_t>(fyi) * nf + fxi] += belt.drainage_m2[static_cast<std::size_t>(i)] / (dxf * dxf);
    }
  return erode_region(fine);
}

}  // namespace planet::erosion
