#include "planet/tectonics.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <queue>
#include <stdexcept>
#include <utility>

namespace planet::tectonics {
namespace {

constexpr double pi = std::numbers::pi_v<double>;
constexpr double two_pi = 2.0 * pi;

double dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec3 cross(const Vec3& a, const Vec3& b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
Vec3 add(const Vec3& a, const Vec3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
Vec3 sub(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 scale(const Vec3& a, double s) { return {a[0] * s, a[1] * s, a[2] * s}; }
double length(const Vec3& a) { return std::sqrt(dot(a, a)); }
Vec3 normalize(const Vec3& a) {
  const double l = length(a);
  return l > 0.0 ? scale(a, 1.0 / l) : Vec3{0.0, 0.0, 1.0};
}

// SplitMix64 (Steele, Lea & Flood 2014; public-domain reference by S. Vigna).
std::uint64_t next(std::uint64_t& state) {
  std::uint64_t z = (state += 0x9E3779B97F4A7C15ull);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}
double uniform(std::uint64_t& state) { return static_cast<double>(next(state) >> 11) * 0x1.0p-53; }
double uniform(std::uint64_t& state, double lo, double hi) { return lo + (hi - lo) * uniform(state); }
Vec3 random_unit(std::uint64_t& state) {
  const double z = uniform(state, -1.0, 1.0);
  const double a = uniform(state, 0.0, two_pi);
  const double r = std::sqrt(std::max(0.0, 1.0 - z * z));
  return {r * std::cos(a), r * std::sin(a), z};
}

double latitude(const Vec3& u) { return std::asin(std::clamp(u[2], -1.0, 1.0)); }
double longitude(const Vec3& u) {
  double lon = std::atan2(u[1], u[0]);
  return lon < 0.0 ? lon + two_pi : lon;
}

// Speed in cm/yr to angular rate on the unit sphere in rad/Myr. 1 cm/yr = 10 km/Myr.
double speed_to_rate(double cm_per_yr, double radius_m) { return cm_per_yr * 1.0e4 / radius_m; }

// Smooth random field in [0,1]: per-cell white noise, then neighbour averaging.
std::vector<double> smooth_noise(const Grid& grid, std::uint64_t& rng, unsigned passes) {
  std::vector<double> v(grid.size());
  for (auto& x : v) x = uniform(rng);
  std::vector<double> t(v.size());
  for (unsigned p = 0; p < passes; ++p) {
    for (unsigned i = 0; i < grid.size(); ++i) {
      double s = v[i];
      for (auto n : grid.neighbors(i)) s += v[n];
      t[i] = s / 7.0;
    }
    v.swap(t);
  }
  auto [lo, hi] = std::minmax_element(v.begin(), v.end());
  const double span = std::max(1e-12, *hi - *lo);
  const double base = *lo;
  for (auto& x : v) x = (x - base) / span;
  return v;
}

// Multi-source Dijkstra over the neighbour graph with noisy, per-source-weighted costs.
// Returns, for every cell, the index of the source that claimed it (or -1 if `limit` stopped it).
std::vector<int> grow_regions(const Grid& grid, const std::vector<unsigned>& sources,
                              const std::vector<double>& weight, const std::vector<double>& noise,
                              double noise_gain, std::size_t limit) {
  using Item = std::pair<double, std::pair<unsigned, int>>;
  std::priority_queue<Item, std::vector<Item>, std::greater<>> queue;
  std::vector<int> owner(grid.size(), -1);
  for (std::size_t s = 0; s < sources.size(); ++s) queue.push({0.0, {sources[s], static_cast<int>(s)}});
  std::size_t claimed = 0;
  while (!queue.empty() && claimed < limit) {
    const auto [cost, item] = queue.top();
    queue.pop();
    const auto [cell, src] = item;
    if (owner[cell] != -1) continue;
    owner[cell] = src;
    ++claimed;
    for (auto n : grid.neighbors(cell)) {
      if (owner[n] != -1) continue;
      const double edge = std::acos(std::clamp(dot(grid.point(cell), grid.point(n)), -1.0, 1.0));
      queue.push({cost + edge * weight[static_cast<std::size_t>(src)] * (1.0 + noise_gain * noise[n]), {n, src}});
    }
  }
  return owner;
}

struct Cap {
  Vec3 centre{0.0, 0.0, 1.0};
  double min_dot = -1.0;
  std::size_t cells = 0;
};

std::vector<Cap> plate_caps(const World& world, const Grid& grid) {
  std::vector<Cap> caps(world.plates.size());
  std::vector<Vec3> sum(world.plates.size(), Vec3{0.0, 0.0, 0.0});
  for (unsigned i = 0; i < grid.size(); ++i) {
    const auto p = world.cells[i].plate;
    sum[p] = add(sum[p], grid.point(i));
    ++caps[p].cells;
  }
  for (std::size_t p = 0; p < caps.size(); ++p) {
    caps[p].min_dot = 1.0;
    caps[p].centre = length(sum[p]) > 1e-9 ? normalize(sum[p]) : Vec3{0.0, 0.0, 1.0};
    if (length(sum[p]) <= 1e-9) caps[p].min_dot = -1.0;
  }
  for (unsigned i = 0; i < grid.size(); ++i) {
    auto& c = caps[world.cells[i].plate];
    c.min_dot = std::min(c.min_dot, dot(c.centre, grid.point(i)));
  }
  return caps;
}

double ocean_depth_m(double age_myr) {
  // Parsons & Sclater (1977) plate-cooling age-depth relation.
  const double t = std::max(0.0, age_myr);
  return t < 70.0 ? 2500.0 + 350.0 * std::sqrt(t) : 6400.0 - 3200.0 * std::exp(-t / 62.8);
}

void assign_velocities(World& world, const std::vector<double>& continental_share) {
  const auto& r = world.recipe;
  const double mean = speed_to_rate(r.mean_plate_speed_cm_per_yr, r.radius_m);
  for (std::size_t p = 0; p < world.plates.size(); ++p) {
    if (!world.plates[p].alive) continue;
    // Continent-laden plates move more slowly, as observed on Earth.
    const double rate = mean * uniform(world.rng_state, 0.5, 1.5) * (1.0 - 0.5 * continental_share[p]);
    world.plates[p].omega_rad_per_myr = scale(random_unit(world.rng_state), rate);
  }
}

std::vector<double> continental_share(const World& world) {
  std::vector<double> cont(world.plates.size(), 0.0), all(world.plates.size(), 0.0);
  for (const auto& c : world.cells) {
    all[c.plate] += 1.0;
    if (c.crust == Crust::continental) cont[c.plate] += 1.0;
  }
  for (std::size_t p = 0; p < cont.size(); ++p) cont[p] = all[p] > 0.0 ? cont[p] / all[p] : 0.0;
  return cont;
}

void add_plate(World& w, const Plate& plate) {
  w.plates.push_back(plate);
  const std::size_t n1 = w.plates.size(), n0 = n1 - 1;
  std::vector<double> grown(n1 * n1, 0.0);
  if (w.contact.size() == n0 * n0)
    for (std::size_t a = 0; a < n0; ++a)
      for (std::size_t b = 0; b < n0; ++b) grown[a * n1 + b] = w.contact[a * n0 + b];
  w.contact.swap(grown);
}

}  // namespace

Vec3 rotate(const Vec3& v, const Vec3& k, double angle) noexcept {
  // Rodrigues' rotation formula.
  const double c = std::cos(angle), s = std::sin(angle);
  const Vec3 kxv = cross(k, v);
  const double kv = dot(k, v);
  return {v[0] * c + kxv[0] * s + k[0] * kv * (1.0 - c), v[1] * c + kxv[1] * s + k[1] * kv * (1.0 - c),
          v[2] * c + kxv[2] * s + k[2] * kv * (1.0 - c)};
}

std::optional<std::string> validate(const Recipe& r) {
  auto finite = [](double x) { return std::isfinite(x); };
  if (r.cells < 500 || r.cells > 2'000'000) return "cells must be 500..2000000";
  if (r.plates < 2 || r.plates > 40) return "plates must be 2..40";
  if (!finite(r.continental_fraction) || r.continental_fraction < 0.0 || r.continental_fraction > 0.8)
    return "continental_fraction must be 0..0.8";
  if (r.continent_seeds < 1 || r.continent_seeds > 32) return "continent_seeds must be 1..32";
  if (!finite(r.dt_myr) || r.dt_myr <= 0.0 || r.dt_myr > 20.0) return "dt_myr must be in (0, 20]";
  if (!finite(r.duration_myr) || r.duration_myr < 0.0 || r.duration_myr > 5000.0) return "duration_myr must be 0..5000";
  if (!finite(r.radius_m) || r.radius_m < 1.0e5 || r.radius_m > 1.0e8) return "radius_m must be 1e5..1e8";
  if (!finite(r.mean_plate_speed_cm_per_yr) || r.mean_plate_speed_cm_per_yr <= 0.0 || r.mean_plate_speed_cm_per_yr > 30.0)
    return "mean_plate_speed_cm_per_yr must be in (0, 30]";
  for (double x : {r.reorganization_interval_myr, r.rift_interval_myr, r.orogeny_decay_myr,
                   r.initiation_interval_myr, r.foundering_age_myr})
    if (!finite(x) || x <= 0.0) return "intervals and decay times must be positive";
  if (!finite(r.rift_area_fraction) || r.rift_area_fraction <= 0.0 || r.rift_area_fraction > 1.0)
    return "rift_area_fraction must be in (0, 1]";
  for (double x : {r.collision_uplift_m_per_myr, r.arc_uplift_m_per_myr, r.max_orogeny_m})
    if (!finite(x) || x < 0.0) return "uplift values must be non-negative";
  return std::nullopt;
}

// ---------------------------------------------------------------- Grid

Grid::Grid(unsigned count) {
  if (count < 12) throw std::invalid_argument("grid needs at least 12 points");
  points_.resize(count);
  const double golden = pi * (3.0 - std::sqrt(5.0));
  for (unsigned i = 0; i < count; ++i) {
    const double z = 1.0 - (2.0 * i + 1.0) / count;
    const double r = std::sqrt(std::max(0.0, 1.0 - z * z));
    const double a = golden * i;
    points_[i] = {r * std::cos(a), r * std::sin(a), z};
  }
  spacing_ = std::sqrt(4.0 * pi / count);
  // Rows at least one spacing tall; each row's buckets at least one spacing wide at its
  // poleward edge, so a one-bucket ring always covers every point within `spacing_`.
  rows_ = std::max(1u, static_cast<unsigned>(std::floor(pi / spacing_)));
  row_height_ = pi / rows_;
  row_cols_.resize(rows_);
  row_offset_.resize(rows_);
  unsigned total = 0;
  for (unsigned r = 0; r < rows_; ++r) {
    const double lo = -pi / 2 + r * row_height_, hi = lo + row_height_;
    const double cmin = std::min(std::cos(lo), std::cos(hi));
    row_cols_[r] = std::max(1u, static_cast<unsigned>(std::floor(two_pi * std::max(0.0, cmin) / spacing_)));
    row_offset_[r] = total;
    total += row_cols_[r];
  }
  buckets_.resize(total);
  for (unsigned i = 0; i < count; ++i) {
    const double lat = latitude(points_[i]), lon = longitude(points_[i]);
    const unsigned r = std::min(rows_ - 1, static_cast<unsigned>((lat + pi / 2) / row_height_));
    const unsigned c = std::min(row_cols_[r] - 1, static_cast<unsigned>(lon / (two_pi / row_cols_[r])));
    buckets_[row_offset_[r] + c].push_back(i);
  }
  neighbors_.resize(count);
  std::vector<std::pair<double, std::uint32_t>> found;
  for (unsigned i = 0; i < count; ++i) {
    found.clear();
    visit_near(points_[i], 2, [&](std::uint32_t j) {
      if (j != i) found.push_back({-dot(points_[i], points_[j]), j});
    });
    if (found.size() < 6) {  // Defensive fallback; not expected for practical sizes.
      found.clear();
      for (unsigned j = 0; j < count; ++j)
        if (j != i) found.push_back({-dot(points_[i], points_[j]), j});
    }
    std::partial_sort(found.begin(), found.begin() + 6, found.end());
    for (unsigned k = 0; k < 6; ++k) neighbors_[i][k] = found[k].second;
  }
}

template <class Visit> void Grid::visit_near(const Vec3& unit, int ring, Visit&& visit) const {
  const double lat = latitude(unit), lon = longitude(unit);
  const int r0 = std::min(static_cast<int>(rows_) - 1, static_cast<int>((lat + pi / 2) / row_height_));
  for (int r = r0 - ring; r <= r0 + ring; ++r) {
    if (r < 0 || r >= static_cast<int>(rows_)) continue;
    const int cols = static_cast<int>(row_cols_[r]);
    if (cols <= 2 * ring + 1) {
      for (int c = 0; c < cols; ++c)
        for (auto j : buckets_[row_offset_[r] + c]) visit(j);
      continue;
    }
    const int c0 = std::min(cols - 1, static_cast<int>(lon / (two_pi / cols)));
    for (int dc = -ring; dc <= ring; ++dc) {
      const int c = ((c0 + dc) % cols + cols) % cols;
      for (auto j : buckets_[row_offset_[r] + c]) visit(j);
    }
  }
}

unsigned Grid::nearest(const Vec3& unit) const {
  double best = -2.0;
  unsigned index = 0;
  visit_near(unit, 1, [&](std::uint32_t j) {
    const double d = dot(unit, points_[j]);
    if (d > best || (d == best && j < index)) { best = d; index = j; }
  });
  // Every point within one spacing lies in the ring; fall back if nothing that close was seen.
  if (best < std::cos(spacing_)) {
    for (unsigned j = 0; j < points_.size(); ++j) {
      const double d = dot(unit, points_[j]);
      if (d > best) { best = d; index = j; }
    }
  }
  return index;
}

// ---------------------------------------------------------------- Simulation

World initialize(const Recipe& recipe, const Grid& grid) {
  if (auto error = validate(recipe)) throw std::invalid_argument(*error);
  if (grid.size() != recipe.cells) throw std::invalid_argument("grid size must equal recipe.cells");
  World w;
  w.recipe = recipe;
  w.rng_state = recipe.seed ^ 0x5EED5EED5EED5EEDull;
  w.cells.resize(grid.size());

  // Continents first: grow from a few seeds until the target share of cells is reached.
  std::vector<unsigned> cont_seeds;
  for (unsigned k = 0; k < recipe.continent_seeds; ++k) cont_seeds.push_back(static_cast<unsigned>(next(w.rng_state) % grid.size()));
  std::vector<double> cont_weight(cont_seeds.size());
  for (auto& x : cont_weight) x = uniform(w.rng_state, 0.7, 1.4);
  const auto cont_noise = smooth_noise(grid, w.rng_state, 3);
  const auto target = static_cast<std::size_t>(std::llround(recipe.continental_fraction * grid.size()));
  const auto cont_owner = grow_regions(grid, cont_seeds, cont_weight, cont_noise, 3.0, target);

  // Plates: weighted, noisy region growth gives irregular plates of varied size. Growth is
  // cheap across continents, so plates tend to carry whole continents and meet in oceans.
  std::vector<unsigned> plate_seeds;
  while (plate_seeds.size() < recipe.plates) {
    const unsigned c = static_cast<unsigned>(next(w.rng_state) % grid.size());
    if (std::find(plate_seeds.begin(), plate_seeds.end(), c) == plate_seeds.end()) plate_seeds.push_back(c);
  }
  std::vector<double> plate_weight(recipe.plates);
  for (auto& x : plate_weight) x = uniform(w.rng_state, 0.6, 1.6);
  auto plate_noise = smooth_noise(grid, w.rng_state, 4);
  for (unsigned i = 0; i < grid.size(); ++i)
    if (cont_owner[i] >= 0) plate_noise[i] = -0.8;  // Cost multiplier 1 + 2 * (-0.8) = 0.4 on land.
  const auto plate_owner = grow_regions(grid, plate_seeds, plate_weight, plate_noise, 2.0, grid.size());

  const auto age_noise = smooth_noise(grid, w.rng_state, 6);
  for (unsigned i = 0; i < grid.size(); ++i) {
    auto& c = w.cells[i];
    c.plate = static_cast<std::uint16_t>(plate_owner[i]);
    c.crust = cont_owner[i] >= 0 ? Crust::continental : Crust::oceanic;
    c.age_myr = c.crust == Crust::continental ? 1000.0 + 2000.0 * age_noise[i] : 180.0 * age_noise[i];
  }
  w.plates.resize(recipe.plates);
  assign_velocities(w, continental_share(w));
  derive_surface(w, grid);
  w.stats.continental_fraction = static_cast<double>(target) / grid.size();
  w.stats.live_plates = recipe.plates;
  return w;
}

void step(World& w, const Grid& grid) {
  const auto& r = w.recipe;
  const double dt = r.dt_myr;
  const std::vector<Cell> old = w.cells;
  const auto caps = plate_caps(w, grid);
  // Margin: a point may move at most |omega| * dt radians during the step.
  std::vector<double> rate(w.plates.size());
  std::vector<Vec3> axis(w.plates.size());
  for (std::size_t p = 0; p < w.plates.size(); ++p) {
    rate[p] = length(w.plates[p].omega_rad_per_myr);
    axis[p] = normalize(w.plates[p].omega_rad_per_myr);
  }
  // Cap test threshold: the plate's angular radius plus one grid spacing of slack.
  std::vector<double> cap_dot(w.plates.size(), -1.0);
  for (std::size_t k = 0; k < caps.size(); ++k) {
    const double reach = std::acos(std::clamp(caps[k].min_dot, -1.0, 1.0)) + 1.5 * grid.spacing_rad();
    cap_dot[k] = reach >= pi ? -1.0 : std::cos(reach);
  }

  std::vector<char> gap(grid.size(), 0);
  unsigned subducted = 0;
  struct Candidate { std::uint16_t plate; unsigned source; };
  std::vector<Candidate> cand;
  // Continent-continent contact counts per plate pair, for suturing.
  std::vector<unsigned> contact(w.plates.size() * w.plates.size(), 0);
  std::vector<std::pair<unsigned, unsigned>> collided;  // Cell, continental cells lost there.
  std::vector<std::pair<unsigned, std::uint16_t>> terranes;  // Collision cell, loser plate.
  for (unsigned i = 0; i < grid.size(); ++i) {
    const Vec3& p = grid.point(i);
    cand.clear();
    for (std::size_t k = 0; k < w.plates.size(); ++k) {
      if (!w.plates[k].alive || caps[k].cells == 0) continue;
      // Back-rotate the grid point by this plate's motion: where would its crust have come from?
      const Vec3 src = rate[k] > 0.0 ? rotate(p, axis[k], -rate[k] * dt) : p;
      if (dot(src, caps[k].centre) < cap_dot[k]) continue;
      const unsigned j = grid.nearest(src);
      if (old[j].plate == k) cand.push_back({static_cast<std::uint16_t>(k), j});
    }
    if (cand.empty()) { gap[i] = 1; continue; }
    if (cand.size() == 1) {
      w.cells[i] = old[cand[0].source];
      w.cells[i].age_myr += dt;
      continue;
    }
    // Overlap: the buoyant or younger crust stays on top; the rest subducts or collides.
    auto better = [&](const Candidate& a, const Candidate& b) {
      const Cell& ca = old[a.source];
      const Cell& cb = old[b.source];
      if (ca.crust != cb.crust) return ca.crust == Crust::continental;
      if (ca.crust == Crust::continental) {
        if ((a.plate == old[i].plate) != (b.plate == old[i].plate)) return a.plate == old[i].plate;
        return a.plate < b.plate;
      }
      if (ca.age_myr != cb.age_myr) return ca.age_myr < cb.age_myr;
      return a.plate < b.plate;
    };
    const auto win = *std::min_element(cand.begin(), cand.end(), [&](auto& a, auto& b) { return better(a, b); });
    Cell cell = old[win.source];
    cell.age_myr += dt;
    unsigned continental = 0;
    for (const auto& c : cand) {
      if (old[c.source].crust != Crust::continental) continue;
      ++continental;
      if (c.plate != win.plate) {
        ++contact[static_cast<std::size_t>(win.plate) * w.plates.size() + c.plate];
        terranes.push_back({i, c.plate});
      }
    }
    double uplift = 0.0;
    if (continental >= 2) uplift = r.collision_uplift_m_per_myr * dt;  // Continental collision.
    else uplift = r.arc_uplift_m_per_myr * dt;                        // Subduction arc (Andean or island).
    cell.orogeny_m = std::min(r.max_orogeny_m, cell.orogeny_m + uplift);
    cell.orogeny_time_myr = w.time_myr + dt;
    subducted += static_cast<unsigned>(cand.size() - 1);
    if (continental >= 2) collided.push_back({i, continental - 1});
    w.cells[i] = cell;
  }

  // Divergent gaps: new oceanic crust at a spreading ridge, owned by a neighbouring plate.
  unsigned gaps = 0, ridge = 0;
  for (char g : gap) gaps += g;
  std::vector<char> pending = gap;
  for (unsigned pass = 0; pass < grid.size(); ++pass) {
    bool any = false;
    std::vector<std::pair<unsigned, std::uint16_t>> fill;
    for (unsigned i = 0; i < grid.size(); ++i) {
      if (!pending[i]) continue;
      any = true;
      for (auto n : grid.neighbors(i)) {
        if (!pending[n]) { fill.push_back({i, w.cells[n].plate}); break; }
      }
    }
    if (!any) break;
    for (auto [i, plate] : fill) {
      // A hole whose settled neighbours all share one plate is a resampling gap inside that
      // plate, not a ridge: copy the neighbour. Only a gap between plates makes new crust.
      bool single = true;
      int copy = -1;
      for (auto n : grid.neighbors(i)) {
        if (pending[n] && gap[n]) continue;
        if (w.cells[n].plate != plate) single = false;
        if (copy < 0) copy = static_cast<int>(n);
      }
      if (single && pass == 0 && copy >= 0) {
        w.cells[i] = w.cells[static_cast<unsigned>(copy)];
      } else {
        Cell c;
        c.plate = plate;
        c.crust = Crust::oceanic;
        c.age_myr = 0.0;
        w.cells[i] = c;
        --gaps;  // Recounted below as true ridge cells.
        ++ridge;
      }
      pending[i] = 0;
    }
    if (fill.empty()) break;  // Isolated: cannot happen with a connected grid.
  }

  // Terrane accretion: continental crust of the down-going plate that reaches a collision
  // cannot subduct, so it detaches and welds onto the overriding plate (Cortial et al. 2019).
  // Later steps then see one plate there, and the colliding continent is not consumed.
  {
    const std::size_t limit = grid.size() / 25;  // At most 4% of the sphere per terrane.
    std::vector<char> seen(grid.size(), 0);
    std::vector<unsigned> queue;
    for (auto [i, loser] : terranes) {
      const std::uint16_t winner = w.cells[i].plate;
      if (winner == loser) continue;
      queue.clear();
      for (auto n : grid.neighbors(i))
        if (!seen[n] && w.cells[n].plate == loser && w.cells[n].crust == Crust::continental) { seen[n] = 1; queue.push_back(n); }
      for (std::size_t q = 0; q < queue.size() && queue.size() < limit; ++q)
        for (auto n : grid.neighbors(queue[q]))
          if (!seen[n] && w.cells[n].plate == loser && w.cells[n].crust == Crust::continental) { seen[n] = 1; queue.push_back(n); }
      for (auto c : queue) w.cells[c].plate = winner;
      if (!queue.empty()) ++w.stats.terranes;
    }
  }

  // Crustal thickening: continental crust lost in a collision widens the orogen instead of
  // vanishing, so continental area is (approximately) conserved.
  for (auto [i, lost] : collided) {
    for (auto n : grid.neighbors(i)) {
      if (lost == 0) break;
      auto& c = w.cells[n];
      if (c.crust == Crust::oceanic && c.plate == w.cells[i].plate) {
        c.crust = Crust::continental;
        c.age_myr = w.cells[i].age_myr;
        c.orogeny_m = 0.5 * w.cells[i].orogeny_m;
        c.orogeny_time_myr = w.cells[i].orogeny_time_myr;
        --lost;
      }
    }
  }

  // Resampling speckle: a cell surrounded by one other plate joins it.
  {
    std::vector<std::uint16_t> plate(grid.size());
    for (unsigned i = 0; i < grid.size(); ++i) {
      plate[i] = w.cells[i].plate;
      std::array<std::uint16_t, 6> ids{};
      for (unsigned k = 0; k < 6; ++k) ids[k] = w.cells[grid.neighbors(i)[k]].plate;
      unsigned same = 0;
      for (auto id : ids) same += id == w.cells[i].plate;
      if (same >= 2) continue;
      for (auto id : ids) {
        if (static_cast<unsigned>(std::count(ids.begin(), ids.end(), id)) >= 4) { plate[i] = id; break; }
      }
    }
    for (unsigned i = 0; i < grid.size(); ++i) w.cells[i].plate = plate[i];
  }

  // Suturing: once two continents are in sustained contact, their plates weld into one.
  // Contact accumulates with a memory of a few steps, so a collision builds a range first.
  const std::size_t np = w.plates.size();
  w.contact.resize(np * np, 0.0);
  for (std::size_t k = 0; k < np * np; ++k) w.contact[k] = 0.85 * w.contact[k] + contact[k];
  const double suture_cells = std::max(8.0, grid.size() / 200.0);
  unsigned live_now = 0;
  for (const auto& pl : w.plates) live_now += pl.alive;
  const unsigned min_live = std::max(4u, r.plates / 2);  // Keep a working plate mosaic.
  std::vector<std::size_t> area(np, 0);
  for (const auto& c : w.cells) ++area[c.plate];
  for (std::size_t a = 0; a < np; ++a) {
    for (std::size_t b = a + 1; b < np; ++b) {
      if (!w.plates[a].alive || !w.plates[b].alive) continue;
      const double n = w.contact[a * np + b] + w.contact[b * np + a];
      if (n <= 0.0) continue;
      // Buoyant continents resist subduction: collision stalls convergence by pulling the two
      // plates toward a shared motion (India-Asia slowed from ~15 to ~5 cm/yr after contact).
      {
        const double wa = static_cast<double>(area[a]), wb = static_cast<double>(area[b]);
        if (wa + wb > 0.0) {
          const Vec3 mean = scale(add(scale(w.plates[a].omega_rad_per_myr, wa), scale(w.plates[b].omega_rad_per_myr, wb)), 1.0 / (wa + wb));
          const double f = 0.08 * std::min(1.0, n / suture_cells);
          w.plates[a].omega_rad_per_myr = add(w.plates[a].omega_rad_per_myr, scale(sub(mean, w.plates[a].omega_rad_per_myr), f));
          w.plates[b].omega_rad_per_myr = add(w.plates[b].omega_rad_per_myr, scale(sub(mean, w.plates[b].omega_rad_per_myr), f));
        }
      }
      if (n < suture_cells || live_now <= min_live) continue;
      std::size_t na = 0, nb = 0;
      for (const auto& c : w.cells) { na += c.plate == a; nb += c.plate == b; }
      const std::size_t keep = na >= nb ? a : b, drop = keep == a ? b : a;
      const double wk = static_cast<double>(std::max(na, nb)), wd = static_cast<double>(std::min(na, nb));
      w.plates[keep].omega_rad_per_myr = scale(add(scale(w.plates[keep].omega_rad_per_myr, wk),
                                                   scale(w.plates[drop].omega_rad_per_myr, wd)), 1.0 / (wk + wd));
      for (auto& c : w.cells) if (c.plate == drop) c.plate = static_cast<std::uint16_t>(keep);
      w.plates[drop].alive = false;
      --live_now;
      ++w.stats.sutures;
      for (std::size_t k = 0; k < np; ++k) {
        w.contact[drop * np + k] = w.contact[k * np + drop] = 0.0;
      }
    }
  }

  // Erosion proxy: relief decays and spreads to neighbours.
  const double decay = std::exp(-dt / r.orogeny_decay_myr);
  std::vector<double> o(grid.size());
  for (unsigned i = 0; i < grid.size(); ++i) {
    double mean = 0.0;
    for (auto n : grid.neighbors(i)) mean += w.cells[n].orogeny_m;
    mean /= 6.0;
    o[i] = decay * (w.cells[i].orogeny_m + 0.15 * (mean - w.cells[i].orogeny_m));
  }
  for (unsigned i = 0; i < grid.size(); ++i) w.cells[i].orogeny_m = o[i];

  // A one-cell pocket of ocean floor enclosed by one plate's continent is sediment-filled
  // basin, not open sea.
  for (unsigned i = 0; i < grid.size(); ++i) {
    auto& c = w.cells[i];
    if (c.crust != Crust::oceanic) continue;
    bool enclosed = true;
    for (auto n : grid.neighbors(i))
      enclosed = enclosed && w.cells[n].crust == Crust::continental && w.cells[n].plate == c.plate;
    if (enclosed) c.crust = Crust::continental;
  }

  w.time_myr += dt;
  ++w.stats.steps;
  w.stats.gap_cells_last_step = ridge;
  w.stats.subducted_cells_last_step = subducted;

  derive_surface(w, grid);
  // Continental growth by arc magmatism: island arcs that reach sea level become continental
  // crust, and while the planet is below its continental budget, the most uplifted arc crust
  // touching continental margins of its own plate accretes first (at most 0.5% of the sphere per step). This balances
  // the area lost to collisional shortening, keeping the land share near its target.
  for (auto& c : w.cells)
    if (c.crust == Crust::oceanic && c.elevation_m > 0.0) c.crust = Crust::continental;
  {
    std::size_t cont = 0;
    for (const auto& c : w.cells) cont += c.crust == Crust::continental;
    const auto budget = static_cast<std::size_t>(r.continental_fraction * grid.size());
    if (cont < budget) {
      std::vector<std::pair<double, unsigned>> arcs;
      for (unsigned i = 0; i < grid.size(); ++i) {
        const auto& c = w.cells[i];
        if (c.crust != Crust::oceanic || c.trench || c.orogeny_m < 150.0) continue;
        // Accretion happens at active continental margins, so new land stays attached.
        unsigned land = 0;
        for (auto n : grid.neighbors(i)) land += w.cells[n].crust == Crust::continental && w.cells[n].plate == c.plate;
        if (land >= 2) arcs.push_back({-c.orogeny_m - 100.0 * land, i});
      }
      std::sort(arcs.begin(), arcs.end());
      const std::size_t take = std::min({budget - cont, arcs.size(), std::max<std::size_t>(1, grid.size() / 200)});
      for (std::size_t k = 0; k < take; ++k) {
        auto& c = w.cells[arcs[k].second];
        c.crust = Crust::continental;
      }
      if (take > 0) derive_surface(w, grid);
    }
  }

  // Plate bookkeeping: retire empty plates; rift an oversized one; reorganise poles.
  std::vector<std::size_t> count(w.plates.size(), 0);
  for (const auto& c : w.cells) ++count[c.plate];
  unsigned live = 0;
  for (std::size_t p = 0; p < w.plates.size(); ++p) {
    if (count[p] == 0) w.plates[p].alive = false;
    live += w.plates[p].alive;
  }
  const std::size_t largest = static_cast<std::size_t>(std::max_element(count.begin(), count.end()) - count.begin());
  const double mean_rate = speed_to_rate(r.mean_plate_speed_cm_per_yr, r.radius_m);
  if (w.plates.size() < max_plates &&
      static_cast<double>(count[largest]) / grid.size() > r.rift_area_fraction &&
      uniform(w.rng_state) < dt / r.rift_interval_myr) {
    // Split along a great circle through the plate's centroid; push the halves apart.
    const Vec3 c = plate_caps(w, grid)[largest].centre;
    Vec3 n = random_unit(w.rng_state);
    n = normalize(sub(n, scale(c, dot(n, c))));
    const auto fresh = static_cast<std::uint16_t>(w.plates.size());
    const auto wobble = smooth_noise(grid, w.rng_state, 8);  // Rifts follow weak zones, not great circles.
    for (unsigned i = 0; i < grid.size(); ++i)
      if (w.cells[i].plate == largest && dot(grid.point(i), n) + 0.35 * (wobble[i] - 0.5) > 0.0) w.cells[i].plate = fresh;
    const Vec3 push = scale(cross(c, n), 0.5 * mean_rate);  // (c x n) x c = n: drives motion along n.
    Plate split = w.plates[largest];
    split.omega_rad_per_myr = add(split.omega_rad_per_myr, push);
    w.plates[largest].omega_rad_per_myr = sub(w.plates[largest].omega_rad_per_myr, push);
    add_plate(w, split);
    ++live;
    ++w.stats.rifts;
  }

  // Subduction initiation: ocean floor older than ~180 Myr is dense enough to founder
  // (Stern 2004). The plate carrying the most such crust breaks; its ocean part becomes
  // its own plate and is driven under the neighbouring continent (passive margin turns
  // active, as the Atlantic eventually will), or, on an all-ocean plate, the older half
  // sinks beneath the younger.
  if (w.plates.size() < max_plates && uniform(w.rng_state) < dt / r.initiation_interval_myr) {
    std::vector<std::size_t> old_cells(w.plates.size(), 0), cont_cells(w.plates.size(), 0), all(w.plates.size(), 0);
    for (const auto& c : w.cells) {
      ++all[c.plate];
      if (c.crust == Crust::continental) ++cont_cells[c.plate];
      else if (c.age_myr > r.foundering_age_myr) ++old_cells[c.plate];
    }
    const std::size_t target = static_cast<std::size_t>(std::max_element(old_cells.begin(), old_cells.end()) - old_cells.begin());
    if (w.plates[target].alive && old_cells[target] > grid.size() / 100) {
      const auto fresh = static_cast<std::uint16_t>(w.plates.size());
      Vec3 sink_sum{0.0, 0.0, 0.0}, keep_sum{0.0, 0.0, 0.0};
      const bool has_continent = cont_cells[target] > all[target] / 20;
      Vec3 cut{0.0, 0.0, 1.0};
      if (!has_continent) {  // Fracture through the old region; the older side founders.
        Vec3 old_centre{0.0, 0.0, 0.0};
        for (unsigned i = 0; i < grid.size(); ++i)
          if (w.cells[i].plate == target && w.cells[i].age_myr > r.foundering_age_myr) old_centre = add(old_centre, grid.point(i));
        const Vec3 oc = normalize(old_centre);
        cut = random_unit(w.rng_state);
        cut = normalize(sub(cut, scale(oc, dot(cut, oc))));
        double side_age[2] = {0.0, 0.0};
        std::size_t side_n[2] = {0, 0};
        for (unsigned i = 0; i < grid.size(); ++i)
          if (w.cells[i].plate == target) {
            const int k = dot(grid.point(i), cut) > 0.0;
            side_age[k] += w.cells[i].age_myr;
            ++side_n[k];
          }
        if (side_n[0] && side_n[1] && side_age[0] / side_n[0] > side_age[1] / side_n[1]) cut = scale(cut, -1.0);
      }
      // With a continent, the founding ocean is the oceanic crust connected to the old floor,
      // so small enclosed seas stay with their continent.
      std::vector<char> sink(grid.size(), 0);
      if (has_continent) {
        std::vector<unsigned> queue;
        for (unsigned i = 0; i < grid.size(); ++i) {
          const auto& c = w.cells[i];
          if (c.plate == target && c.crust == Crust::oceanic && c.age_myr > r.foundering_age_myr) { sink[i] = 1; queue.push_back(i); }
        }
        for (std::size_t q = 0; q < queue.size(); ++q)
          for (auto n : grid.neighbors(queue[q]))
            if (!sink[n] && w.cells[n].plate == target && w.cells[n].crust == Crust::oceanic) { sink[n] = 1; queue.push_back(n); }
      }
      for (unsigned i = 0; i < grid.size(); ++i) {
        auto& c = w.cells[i];
        if (c.plate != target) continue;
        const bool sinks = has_continent ? sink[i] != 0 : dot(grid.point(i), cut) > 0.0;
        if (sinks) { c.plate = fresh; sink_sum = add(sink_sum, grid.point(i)); }
        else keep_sum = add(keep_sum, grid.point(i));
      }
      Plate sinking = w.plates[target];
      if (length(sink_sum) > 1e-9 && length(keep_sum) > 1e-9) {
        const Vec3 cs = normalize(sink_sum), ck = normalize(keep_sum);
        const Vec3 toward = sub(ck, scale(cs, dot(ck, cs)));
        if (length(toward) > 1e-9)
          sinking.omega_rad_per_myr = add(sinking.omega_rad_per_myr, scale(cross(cs, normalize(toward)), mean_rate));
      }
      add_plate(w, sinking);
      ++live;
      ++w.stats.initiations;
    }
  }
  const auto period = static_cast<long long>(std::floor(w.time_myr / r.reorganization_interval_myr));
  const auto before = static_cast<long long>(std::floor((w.time_myr - dt) / r.reorganization_interval_myr));
  if (period != before) {
    // Slab pull (Forsyth & Uyeda 1975): plates are dragged toward their own trenches, and
    // plates with more subducting edge move faster. A random part keeps histories varied.
    const auto share = continental_share(w);
    const auto now = plate_caps(w, grid);
    std::vector<Vec3> trench_sum(w.plates.size(), Vec3{0.0, 0.0, 0.0});
    std::vector<double> trench_cells(w.plates.size(), 0.0);
    for (unsigned i = 0; i < grid.size(); ++i)
      if (w.cells[i].trench) {
        trench_sum[w.cells[i].plate] = add(trench_sum[w.cells[i].plate], grid.point(i));
        trench_cells[w.cells[i].plate] += 1.0;
      }
    for (std::size_t p = 0; p < w.plates.size(); ++p) {
      if (!w.plates[p].alive) continue;
      const double base = mean_rate * uniform(w.rng_state, 0.6, 1.4) * (1.0 - 0.5 * share[p]);
      const Vec3 random_part = scale(random_unit(w.rng_state), base);
      Vec3 omega = random_part;
      if (trench_cells[p] > 0.0 && now[p].cells > 0) {
        const Vec3 c = now[p].centre;
        const Vec3 t = normalize(trench_sum[p]);
        const Vec3 toward = sub(t, scale(c, dot(t, c)));
        if (length(toward) > 1e-6) {
          const double pull = std::min(1.0, 8.0 * trench_cells[p] / static_cast<double>(now[p].cells));
          const Vec3 slab = scale(cross(c, normalize(toward)), mean_rate * (0.8 + 1.2 * pull));
          omega = add(scale(slab, 0.7), scale(random_part, 0.3));
        }
      }
      w.plates[p].omega_rad_per_myr = add(scale(w.plates[p].omega_rad_per_myr, 0.3), scale(omega, 0.7));
    }
    ++w.stats.reorganizations;
  }
  w.stats.live_plates = live;
  std::size_t cont = 0;
  for (const auto& c : w.cells) cont += c.crust == Crust::continental;
  w.stats.continental_fraction = static_cast<double>(cont) / grid.size();
}

World run(const Recipe& recipe, const Grid& grid) {
  World w = initialize(recipe, grid);
  while (w.time_myr + 1e-9 < recipe.duration_myr) step(w, grid);
  return w;
}

void derive_surface(World& w, const Grid& grid) {
  for (unsigned i = 0; i < grid.size(); ++i) {
    auto& c = w.cells[i];
    const Vec3& p = grid.point(i);
    c.boundary = Boundary::none;
    double strongest = 0.0;
    bool subducting = false;
    for (auto nb : grid.neighbors(i)) {
      const auto& o = w.cells[nb];
      if (o.plate == c.plate) continue;
      // Velocity of this plate relative to the neighbour's, at this point (unit-sphere rad/Myr).
      const Vec3 v = sub(cross(w.plates[c.plate].omega_rad_per_myr, p), cross(w.plates[o.plate].omega_rad_per_myr, p));
      const Vec3 d = normalize(sub(grid.point(nb), p));
      const double normal = dot(v, d);
      const double tangential = length(sub(v, scale(d, normal)));
      const double magnitude = length(v);
      if (magnitude < strongest) continue;
      strongest = magnitude;
      if (std::abs(normal) < 0.5 * tangential) c.boundary = Boundary::transform;
      else if (normal > 0.0) c.boundary = Boundary::convergent;
      else c.boundary = Boundary::divergent;
      subducting = c.boundary == Boundary::convergent && c.crust == Crust::oceanic &&
                   (o.crust == Crust::continental || o.age_myr < c.age_myr);
    }
    c.trench = subducting;
    if (c.crust == Crust::oceanic) {
      c.elevation_m = -ocean_depth_m(c.age_myr) + c.orogeny_m;
      if (subducting) c.elevation_m -= 2500.0;  // Trench on the down-going plate.
    } else {
      bool coast = false;
      for (auto nb : grid.neighbors(i)) coast = coast || w.cells[nb].crust == Crust::oceanic;
      c.elevation_m = coast ? 50.0 + 0.6 * c.orogeny_m : 400.0 + c.orogeny_m;
    }
  }
}

namespace {

// Seeded 3D gradient noise (improved-Perlin style, own hash), range about [-1, 1].
double hash01(std::int64_t x, std::int64_t y, std::int64_t z, std::uint64_t seed) {
  std::uint64_t h = seed ^ (static_cast<std::uint64_t>(x) * 0x9E3779B97F4A7C15ull) ^
                    (static_cast<std::uint64_t>(y) * 0xC2B2AE3D27D4EB4Full) ^ (static_cast<std::uint64_t>(z) * 0x165667B19E3779F9ull);
  return static_cast<double>(next(h) >> 11) * 0x1.0p-53;
}
double grad_dot(std::int64_t x, std::int64_t y, std::int64_t z, std::uint64_t seed, double dx, double dy, double dz) {
  const double u = hash01(x, y, z, seed) * two_pi, v = hash01(x, y, z, seed ^ 0xABCDEFull) * 2.0 - 1.0;
  const double r = std::sqrt(1.0 - v * v);
  return r * std::cos(u) * dx + r * std::sin(u) * dy + v * dz;
}
double fade(double t) { return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); }
double noise3(const Vec3& p, std::uint64_t seed) {
  const double fx = std::floor(p[0]), fy = std::floor(p[1]), fz = std::floor(p[2]);
  const auto x = static_cast<std::int64_t>(fx), y = static_cast<std::int64_t>(fy), z = static_cast<std::int64_t>(fz);
  const double dx = p[0] - fx, dy = p[1] - fy, dz = p[2] - fz;
  const double u = fade(dx), v = fade(dy), t = fade(dz);
  auto lerp = [](double a, double b, double k) { return a + (b - a) * k; };
  const double c000 = grad_dot(x, y, z, seed, dx, dy, dz), c100 = grad_dot(x + 1, y, z, seed, dx - 1, dy, dz);
  const double c010 = grad_dot(x, y + 1, z, seed, dx, dy - 1, dz), c110 = grad_dot(x + 1, y + 1, z, seed, dx - 1, dy - 1, dz);
  const double c001 = grad_dot(x, y, z + 1, seed, dx, dy, dz - 1), c101 = grad_dot(x + 1, y, z + 1, seed, dx - 1, dy, dz - 1);
  const double c011 = grad_dot(x, y + 1, z + 1, seed, dx, dy - 1, dz - 1), c111 = grad_dot(x + 1, y + 1, z + 1, seed, dx - 1, dy - 1, dz - 1);
  return 1.7 * lerp(lerp(lerp(c000, c100, u), lerp(c010, c110, u), v), lerp(lerp(c001, c101, u), lerp(c011, c111, u), v), t);
}
double fbm(const Vec3& p, std::uint64_t seed, unsigned octaves) {
  double sum = 0.0, amp = 0.5, norm = 0.0;
  Vec3 q = p;
  for (unsigned o = 0; o < octaves; ++o) {
    sum += amp * noise3(q, seed + o * 7919);
    norm += amp;
    amp *= 0.5;
    q = scale(q, 2.03);
  }
  return norm > 0.0 ? sum / norm : 0.0;
}

// Fractal sum with a fixed normalisation (the infinite series' total, 1.0), so adding an
// octave adds finer detail without rescaling the coarser ones. Detail levels then telescope:
// level L+1 is level L plus one band, which keeps coastlines from swimming during zoom.
double fbm_detail(const Vec3& p, std::uint64_t seed, unsigned octaves) {
  double sum = 0.0, amp = 0.5;
  Vec3 q = p;
  for (unsigned o = 0; o < octaves; ++o) {
    sum += amp * noise3(q, seed + o * 7919);
    amp *= 0.5;
    q = scale(q, 2.03);
  }
  return sum;
}

// Barycentric weights of `d` in the grid's local triangle fan: (centre, a, b) and weights.
struct Bary { unsigned i, a, b; double wi, wa, wb; };
Bary locate(const Grid& grid, const Vec3& d) {
  const unsigned i = grid.nearest(d);
  const Vec3& p = grid.point(i);
  const auto& nb = grid.neighbors(i);
  const Vec3 e1 = normalize(sub(grid.point(nb[0]), scale(p, dot(grid.point(nb[0]), p))));
  const Vec3 e2 = cross(p, e1);
  std::array<std::pair<double, unsigned>, 6> fan{};
  for (unsigned k = 0; k < 6; ++k) {
    const Vec3 q = sub(grid.point(nb[k]), p);
    fan[k] = {std::atan2(dot(q, e2), dot(q, e1)), nb[k]};
  }
  std::sort(fan.begin(), fan.end());
  Bary best{i, i, i, 1.0, 0.0, 0.0};
  double best_min = -1e300;
  for (unsigned k = 0; k < 6; ++k) {
    const unsigned ia = fan[k].second, ib = fan[(k + 1) % 6].second;
    const Vec3 &a = grid.point(ia), &b = grid.point(ib);
    const double v0 = dot(d, cross(a, b)), v1 = dot(d, cross(b, p)), v2 = dot(d, cross(p, a));
    const double sum = v0 + v1 + v2;
    if (sum <= 0.0) continue;
    const double m = std::min({v0, v1, v2}) / sum;
    // Containing triangle has all weights >= 0; otherwise keep the least-outside one, clamped.
    if (m > best_min) {
      best_min = m;
      const double c0 = std::max(0.0, v0), c1 = std::max(0.0, v1), c2 = std::max(0.0, v2), cs = c0 + c1 + c2;
      best = {i, ia, ib, c0 / cs, c1 / cs, c2 / cs};
    }
  }
  return best;
}

}  // namespace

double sample_elevation(const World& w, const Grid& grid, const Vec3& d) {
  const Bary t = locate(grid, d);
  return t.wi * w.cells[t.i].elevation_m + t.wa * w.cells[t.a].elevation_m + t.wb * w.cells[t.b].elevation_m;
}

SurfaceField bake_surface(const World& w, const Grid& grid) {
  SurfaceField f;
  const unsigned n = grid.size();
  f.seed = w.recipe.seed ^ 0xC0A57ull;
  f.spacing_rad = grid.spacing_rad();
  f.land.resize(n);
  for (unsigned i = 0; i < n; ++i) f.land[i] = w.cells[i].crust == Crust::continental ? 1.0 : 0.0;
  // Two smoothing passes turn the cell-shaped mask into a soft field whose 0.5 contour is
  // a smooth curve, not the grid's polygon outline.
  std::vector<double> t(n);
  for (int pass = 0; pass < 2; ++pass) {
    for (unsigned i = 0; i < n; ++i) {
      double s = f.land[i] * 2.0;
      for (auto k : grid.neighbors(i)) s += f.land[k];
      t[i] = s / 8.0;
    }
    f.land.swap(t);
  }
  // Keep the sim's truth at every cell centre: land cells stay above the contour and sea
  // cells below it, so one-cell islands and straits survive as small rounded features.
  for (unsigned i = 0; i < n; ++i)
    f.land[i] = w.cells[i].crust == Crust::continental ? std::max(f.land[i], 0.6) : std::min(f.land[i], 0.4);
  // Each side's elevation, extended across the coast so interpolation never mixes a
  // mountain with an abyss: under the sea, land_m continues the shore; under land, sea_m
  // continues the shelf.
  f.land_m.assign(n, 0.0);
  f.sea_m.assign(n, 0.0);
  std::vector<char> has_land(n, 0), has_sea(n, 0);
  for (unsigned i = 0; i < n; ++i) {
    if (w.cells[i].crust == Crust::continental) { f.land_m[i] = std::max(20.0, w.cells[i].elevation_m); has_land[i] = 1; }
    else { f.sea_m[i] = std::min(-20.0, w.cells[i].elevation_m); has_sea[i] = 1; }
  }
  for (int pass = 0; pass < 3; ++pass) {
    auto nl = has_land, ns = has_sea;
    for (unsigned i = 0; i < n; ++i) {
      double sl = 0.0, ss = 0.0;
      int cl = 0, cs = 0;
      for (auto k : grid.neighbors(i)) {
        if (has_land[k]) { sl += f.land_m[k]; ++cl; }
        if (has_sea[k]) { ss += f.sea_m[k]; ++cs; }
      }
      if (!has_land[i]) { f.land_m[i] = cl ? std::max(20.0, 0.5 * sl / cl) : 20.0; nl[i] = cl > 0; }
      if (!has_sea[i]) { f.sea_m[i] = cs ? std::min(-20.0, 0.5 * ss / cs) : -120.0; ns[i] = cs > 0; }
    }
    has_land.swap(nl);
    has_sea.swap(ns);
  }
  // Soften both relief fields once, so linear interpolation shows no triangle facets.
  for (auto* v : {&f.land_m, &f.sea_m}) {
    std::vector<double> o(n);
    for (unsigned i = 0; i < n; ++i) {
      double s = 2.0 * (*v)[i];
      for (auto k : grid.neighbors(i)) s += (*v)[k];
      o[i] = s / 8.0;
    }
    v->swap(o);
  }
  return f;
}

double sample_surface(const SurfaceField& f, const Grid& grid, const Vec3& d, unsigned octaves) {
  const Bary t = locate(grid, d);
  auto interp = [&](const std::vector<double>& v) { return t.wi * v[t.i] + t.wa * v[t.a] + t.wb * v[t.b]; };
  double land = interp(f.land);
  // Fractal coast: domain-warped noise whose largest feature is about two grid cells, with
  // octaves continuing below the grid spacing. Coastlines are self-similar across scales.
  const double freq = 1.0 / (2.0 * f.spacing_rad);
  if (octaves > 0) {
    const Vec3 p = scale(d, freq);
    const Vec3 warp{fbm(add(p, Vec3{11.3, 0.0, 0.0}), f.seed + 1, 3), fbm(add(p, Vec3{0.0, 7.1, 0.0}), f.seed + 2, 3),
                    fbm(add(p, Vec3{0.0, 0.0, 3.7}), f.seed + 3, 3)};
    land += 0.35 * fbm_detail(add(p, scale(warp, 0.8)), f.seed, octaves);
  }
  const double lm = interp(f.land_m), sm = interp(f.sea_m);
  // Distance from the coast in field units sets how fast each side leaves sea level. Both
  // sides pass through 0 m at the coast, so the shore is a slope, never a step.
  const double c = land - 0.5;
  if (c >= 0.0) {
    const double k = std::min(1.0, c / 0.25);
    double h = 20.0 * std::min(1.0, c / 0.05) + k * k * (3.0 - 2.0 * k) * lm;
    if (octaves > 0) h += 0.15 * lm * k * fbm_detail(scale(d, freq * 3.0), f.seed + 99, octaves);
    return h;
  }
  const double k = std::min(1.0, -c / 0.25);
  double h = -20.0 * std::min(1.0, -c / 0.05) + k * k * (3.0 - 2.0 * k) * sm;
  if (octaves > 0) h += 0.06 * std::abs(sm) * k * fbm_detail(scale(d, freq * 4.0), f.seed + 199, octaves);  // Abyssal hills.
  return h;
}

double sample_cells(const std::vector<double>& values, const Grid& grid, const Vec3& d) {
  const Bary t = locate(grid, d);
  return t.wi * values.at(t.i) + t.wa * values.at(t.a) + t.wb * values.at(t.b);
}

std::uint64_t fingerprint(const World& w) {
  std::uint64_t h = 0xcbf29ce484222325ull;
  auto mix = [&](std::uint64_t v) {
    for (int b = 0; b < 8; ++b) { h ^= (v >> (8 * b)) & 0xFF; h *= 0x100000001b3ull; }
  };
  for (const auto& c : w.cells) {
    mix(c.plate);
    mix(static_cast<std::uint64_t>(c.crust));
    mix(static_cast<std::uint64_t>(std::llround(c.elevation_m)));
  }
  return h;
}

}  // namespace planet::tectonics
