#include "skin_layers.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <unordered_map>

// The last two steps of the skin: contact (folds, seats) and inertia (what shakes).
namespace rengine::lsg::living {
namespace {
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float norm(Vec a) { return std::sqrt(dot(a, a)); }
Vec unit(Vec a) { return a * (1 / std::max(1e-9f, norm(a))); }
std::size_t z(int i) { return static_cast<std::size_t>(i); }
Vec at(std::span<const float> a, int i) { return {a[z(3 * i)], a[z(3 * i + 1)], a[z(3 * i + 2)]}; }
void put(std::span<float> a, int i, Vec v) { a[z(3 * i)] = v.x; a[z(3 * i + 1)] = v.y; a[z(3 * i + 2)] = v.z; }
// One pass over the crumpled points: each goes towards the middle of its neighbours. A function of its own and not a part of the
// lambda that calls it: there the optimizer of MSVC 14.52 read the skin from a wrong address (Windows tests, close_folds).
void even_out(const Skin& skin, const std::vector<int>& held, const std::vector<float>& crumple, std::vector<Vec>& middle, std::span<float> x) {
  for (const int v : held) {
    if (crumple[z(v)] < .02f) continue;
    const int from = skin.first[z(v)], to = skin.first[z(v + 1)];
    Vec sum{};
    for (int e = from; e < to; ++e) {
      const std::size_t u = 3 * z(skin.edges[z(e)]);
      sum.x += x[u]; sum.y += x[u + 1]; sum.z += x[u + 2];
    }
    middle[z(v)] = sum * (1 / static_cast<float>(std::max(1, to - from)));
  }
  for (const int v : held) if (crumple[z(v)] >= .02f) put(x, v, at(x, v) * (1 - .6f * crumple[z(v)]) + middle[z(v)] * (.6f * crumple[z(v)]));
}
}  // namespace

float Solid::distance(Vec p, Vec* outward) const noexcept {
  const Vec v = p - centre;
  const float q[3]{dot(v, axes[0]), dot(v, axes[1]), dot(v, axes[2])}, h[3]{half.x - round, half.y - round, half.z - round};
  float o[3], out = 0, in = -1e9f; int face = 0;
  for (int a = 0; a < 3; ++a) {
    const float e = std::abs(q[a]) - h[a];
    if (e > in) { in = e; face = a; }
    o[a] = std::max(e, 0.f); out += o[a] * o[a];
  }
  out = std::sqrt(out);
  if (outward) {
    Vec n{};
    for (int a = 0; a < 3; ++a) n = n + axes[z(a)] * (std::copysign(1.f, q[a]) * (out > 0 ? o[a] / out : a == face ? 1.f : 0.f));
    *outward = n;
  }
  return (out > 0 ? out : in) - round;
}

std::vector<float> skin_normals(std::span<const float> skin, std::span<const int> tri) {
  std::vector<float> out(skin.size());
  for (std::size_t t = 0; t + 2 < tri.size(); t += 3) {
    const Vec a = at(skin, tri[t]), n = cross(at(skin, tri[t + 1]) - a, at(skin, tri[t + 2]) - a);
    for (std::size_t k = 0; k < 3; ++k) put(out, tri[t + k], at(out, tri[t + k]) + n);
  }
  for (int v = 0; v < static_cast<int>(out.size() / 3); ++v) put(out, v, unit(at(out, v)));
  return out;
}

void swell(const Skin& skin, std::span<float> x, std::vector<float> source, const std::vector<float>& fixed, double lost, int passes, float most) {
  const int n = static_cast<int>(source.size());
  // The bottom of a fold is lifted as well, out of the fold: directions are evened out over a patch.
  auto normal = skin_normals(x, skin.inner);
  for (int pass = 0; pass < 6; ++pass) {
    auto even = normal;
    for (int v = 0; v < n; ++v) {
      if (skin.hold[z(v)] <= 0) continue;
      Vec sum = at(normal, v);
      for (int e = skin.first[z(v)]; e < skin.first[z(v + 1)]; ++e) sum = sum + at(normal, skin.edges[z(e)]);
      put(even, v, unit(sum));
    }
    normal.swap(even);
  }
  std::vector<float> area(z(n)), next(z(n));
  for (std::size_t t = 0; t + 2 < skin.inner.size(); t += 3) {
    const int i = skin.inner[t], j = skin.inner[t + 1], k = skin.inner[t + 2];
    const float s = norm(cross(at(x, j) - at(x, i), at(x, k) - at(x, i))) / 6;
    for (const int v : {i, j, k}) area[z(v)] += s;
  }
  for (int pass = 0; pass < passes; ++pass) {
    for (int v = 0; v < n; ++v) {
      if (skin.hold[z(v)] <= 0) continue;
      float sum = 0; const int from = skin.first[z(v)], to = skin.first[z(v + 1)];
      for (int e = from; e < to; ++e) sum += source[z(skin.edges[z(e)])];
      next[z(v)] = .25f * source[z(v)] + .75f * sum / static_cast<float>(std::max(1, to - from));
    }
    source.swap(next);
  }
  double room = 0;
  for (int v = 0; v < n; ++v) {
    // Over a shin or a kneecap there is little that could give.
    source[z(v)] *= (1 - fixed[z(v)]) * skin.hold[z(v)] * std::clamp((skin.fat[z(v)] + skin.meat[z(v)] - 4) / 25, 0.f, 1.f);
    room += static_cast<double>(source[z(v)] * area[z(v)]);
  }
  if (room <= 0) return;
  float share = static_cast<float>(lost / room);
  std::vector<float> rise(z(n));
  for (int turn = 0; turn < 4; ++turn) {                            // what does not fit under the limit goes to the others
    double held = 0;
    for (int v = 0; v < n; ++v) { rise[z(v)] = most * std::tanh(share * source[z(v)] / most); held += static_cast<double>(rise[z(v)] * area[z(v)]); }
    if (held <= 0) return;
    share *= std::min(1.6f, static_cast<float>(lost / held));
  }
  // The swelling is a smooth mound that ends at the fold.
  for (int pass = 0; pass < 4; ++pass) {
    for (int v = 0; v < n; ++v) {
      if (skin.hold[z(v)] <= 0) continue;
      float sum = 0; const int from = skin.first[z(v)], to = skin.first[z(v + 1)];
      for (int e = from; e < to; ++e) sum += rise[z(skin.edges[z(e)])];
      next[z(v)] = (1 - fixed[z(v)]) * (.5f * rise[z(v)] + .5f * sum / static_cast<float>(std::max(1, to - from)));
    }
    rise.swap(next);
  }
  for (int v = 0; v < n; ++v) if (rise[z(v)] > 0) put(x, v, at(x, v) + at(normal, v) * rise[z(v)]);
}
double volume(std::span<const float> x, std::span<const int> tri) {
  double sum = 0;
  const Vec o = tri.empty() ? Vec{} : at(x, tri[0]);
  for (std::size_t t = 0; t + 2 < tri.size(); t += 3) sum += static_cast<double>(dot(at(x, tri[t]) - o, cross(at(x, tri[t + 1]) - o, at(x, tri[t + 2]) - o)));
  return sum / 6;
}

int Solver::fold(const Skin& skin, std::span<float> x, Level level) const {
  if (level == Level::skinning) return 0;
  std::vector<char> touched;
  // Where skin lies in skin the volume between counts twice: this is what the body really holds.
  const double held = volume(x, skin.triangles), home = volume(skin.rest, skin.triangles);
  const std::vector<float> before(x.begin(), x.end());
  const int count = close_folds(skin, x, level == Level::full, touched);
  const double lost = std::max(held, home) - volume(x, skin.triangles);
  if (count > 0 && lost > 0) {
    std::vector<float> source(skin.hold.size());
    for (int v = 0; v < static_cast<int>(source.size()); ++v) {
      float now = 0, then = 0;
      for (int e = skin.first[z(v)]; e < skin.first[z(v + 1)]; ++e) { now += norm(at(before, skin.edges[z(e)]) - at(before, v)); then += skin.length[z(e)]; }
      source[z(v)] = norm(at(x, v) - at(before, v)) + (then > 0 ? 12 * std::max(0.f, 1 - now / then) : 0.f);   // pushed back, or squeezed together
    }
    swell(skin, x, std::move(source), std::vector<float>(skin.hold.size()), .95 * lost, 40, 18);
    close_folds(skin, x, level == Level::full, touched);
  }
  return count;
}

int Solver::contact(const Skin& skin, std::span<float> x) const {
  if (rays_ == 0) return 0;
  std::vector<char> touched;
  const std::vector<float> before(x.begin(), x.end());
  if (close_folds(skin, x, rays_ >= 20, touched) > 0) {
    if (const double lost = volume(before, skin.triangles) - volume(x, skin.triangles); lost > 0) {
      std::vector<float> source(skin.hold.size());
      for (int v = 0; v < static_cast<int>(source.size()); ++v) source[z(v)] = norm(at(x, v) - at(before, v));
      swell(skin, x, std::move(source), std::vector<float>(skin.hold.size()), .95 * lost, 30, 12);
      close_folds(skin, x, rays_ >= 20, touched);
    }
  }
  std::vector<int> held;
  for (int v = 0; v < static_cast<int>(skin.hold.size()); ++v) if (skin.hold[z(v)] > 0) held.push_back(v);
  // Solids. Tissue is almost incompressible: what a seat takes away comes out around it.
  for (const auto& solid : solids_) {
    std::vector<float> bulge(skin.hold.size());
    const double before = volume(x, skin.triangles);
    std::vector<float> pressed(skin.hold.size());
    for (const int v : held) {
      Vec out;
      const float d = solid.distance(at(x, v), &out);
      if (d >= 0) continue;
      pressed[z(v)] = touched[z(v)] = 1;
      bulge[z(v)] = -d;
      put(x, v, at(x, v) + out * -d);
    }
    const double lost = before - volume(x, skin.triangles);
    if (lost <= 0) continue;
    // The muscles below have already widened; the fat brings the rest.
    swell(skin, x, std::move(bulge), pressed, .6 * lost, 16, 14);
    for (const int v : held) {
      Vec out;
      if (const float d = solid.distance(at(x, v), &out); d < 0) put(x, v, at(x, v) + out * -d);
    }
  }
  return static_cast<int>(std::count(touched.begin(), touched.end(), 1));
}

int Solver::close_folds(const Skin& skin, std::span<float> x, bool fine, std::vector<char>& touched, std::span<const float> stiff) const {
  const int n = static_cast<int>(skin.hold.size());
  // A second call after a change looks only around the folds that the first one found.
  std::vector<char> around;
  if (touched.size() == skin.hold.size()) {
    around = touched;
    for (int ring = 0; ring < 5; ++ring) {
      auto wider = around;
      for (int v = 0; v < n; ++v) if (around[z(v)]) for (int e = skin.first[z(v)]; e < skin.first[z(v + 1)]; ++e) wider[z(skin.edges[z(e)])] = 1;
      around.swap(wider);
    }
  }
  std::vector<int> held;
  for (int v = 0; v < n; ++v) if (skin.hold[z(v)] > 0 && (around.empty() || around[z(v)])) held.push_back(v);
  touched = std::vector<char>(skin.hold.size());
  std::vector<int> blunt;                         // hands and feet: always as they are, but in the way of others
  for (int v = 0; v < n; ++v) if (skin.blunt[z(v)]) blunt.push_back(v);

  // A crumpled triangle cannot be pushed anywhere sensible: first even out the skin that is squeezed together.
  std::vector<Vec> even(z(n));
  std::vector<float> crumple(z(n));
  const auto relax = [&](int passes, bool after) {
    const auto normal = skin_normals(x, skin.inner);
    for (const int v : held) {
      const Vec a = at(normal, v); const int from = skin.first[z(v)], to = skin.first[z(v + 1)];
      float worst = 1;
      for (int e = from; e < to; ++e) worst = std::min(worst, dot(a, at(normal, skin.edges[z(e)])));
      float then = 1;
      for (int e = from; e < to; ++e) then = std::min(then, dot(at(skin.normal, v), at(skin.normal, skin.edges[z(e)])));
      crumple[z(v)] = std::clamp((then - worst - .35f) / .5f, 0.f, 1.f) * std::min(1.f, 4 * skin.hold[z(v)]);
      if (after && !touched[z(v)]) crumple[z(v)] *= .5f;
    }
    for (int pass = 0; pass < 2; ++pass) for (const int v : held)
      for (int e = skin.first[z(v)]; e < skin.first[z(v + 1)]; ++e) crumple[z(v)] = std::max(crumple[z(v)], .7f * crumple[z(skin.edges[z(e)])]);
    for (int pass = 0; pass < passes; ++pass) even_out(skin, held, crumple, even, x);
  };
  relax(fine ? 10 : 5, false);

  // Folds. Two pieces of skin that were far apart or not facing at rest, and now stand behind each other,
  // belong on one surface between them. A limb seen from both sides looks the same, but did so at rest too.
  constexpr float cell = 24;
  const auto key = [](Vec p) {
    const auto k = [](float a) { return static_cast<std::int64_t>(std::floor(a / cell)) & 0xFFFFF; };
    return (k(p.x) << 40) | (k(p.y) << 20) | k(p.z);
  };
  std::vector<std::pair<std::int64_t, int>> grid(held.size());
  std::unordered_map<std::int64_t, int> start;
  std::vector<Vec> push(z(n)), next(z(n));
  constexpr int chunk = 256;
  std::vector<int> active = held;                 // after the first round only what stands near a fold
  std::vector<char> close(z(n));
  const int rounds = fine ? 4 : 2;
  // stiff: 0..1, how firmly skin lies on bone now. What it meets yields the more, and it the less.
  const auto firm = [&](int v) { return stiff.empty() ? 0.f : stiff[z(v)]; };
  // The skin moves as a sheet: a push spreads over about 18 mm, and so neighbours move together.
  std::vector<float> pull(skin.edges.size());
  for (const int v : held) {
    const int from = skin.first[z(v)], to = skin.first[z(v + 1)];
    for (int e = from; e < to; ++e) {
      const float l = norm(at(x, skin.edges[z(e)]) - at(x, v));
      pull[z(e)] = std::min(24.f, 18.f * 18.f / std::max(l * l, 9.f)) / static_cast<float>(to - from);
    }
  }
  for (int round = 0; round < rounds; ++round) {
    if (active.empty()) break;
    const int chunks = (static_cast<int>(active.size()) + chunk - 1) / chunk;
    auto normal = skin_normals(x, skin.triangles);
    // A crease crumples single triangles; the direction of a whole patch is what counts.
    for (int pass = 0; pass < 3; ++pass) {
      auto even = normal;
      for (const int v : active) {
        Vec sum = at(normal, v);
        for (int e = skin.first[z(v)]; e < skin.first[z(v + 1)]; ++e) sum = sum + at(normal, skin.edges[z(e)]);
        put(even, v, unit(sum));
      }
      normal.swap(even);
    }
    grid.resize(active.size() + blunt.size());
    for (std::size_t i = 0; i < grid.size(); ++i) { const int v = i < active.size() ? active[i] : blunt[i - active.size()]; grid[i] = {key(at(x, v)), v}; }
    std::sort(grid.begin(), grid.end());
    start.clear();
    for (std::size_t i = 0; i < grid.size(); ++i) start.try_emplace(grid[i].first, static_cast<int>(i));
    std::fill(push.begin(), push.end(), Vec{});
    each(chunks, [&](int c) {
      for (int i = c * chunk; i < std::min<int>((c + 1) * chunk, static_cast<int>(active.size())); ++i) {
        const int v = active[z(i)];
        const Vec p = at(x, v), a = at(normal, v), home = at(skin.rest, v);
        float best = 1e9f, depth = 0, share = .6f; Vec way{};
        // Look where the other side would be: ahead of the skin is free air, behind it the other body.
        for (int gx = -1; gx <= 1; ++gx) for (int gy = -1; gy <= 1; ++gy) for (int gz = -1; gz <= 1; ++gz) {
          const auto found = start.find(key(p + Vec{cell * static_cast<float>(gx), cell * static_cast<float>(gy), cell * static_cast<float>(gz)}));
          if (found == start.end()) continue;
          for (std::size_t g = z(found->second); g < grid.size() && grid[g].first == found->first; ++g) {
            const int u = grid[g].second;
            const Vec b = at(normal, u);
            if (dot(a, b) > -.15f) continue;
            const Vec apart = p - at(x, u);
            const float behind = dot(apart, b), beside = norm(apart - b * behind);
            if (std::abs(behind) < 25 && norm(at(skin.rest, u) - home) > 30) close[z(v)] = 1;
            if (behind > .5f || beside > 22 || beside - .3f * behind >= best) continue;
            const Vec then = home - at(skin.rest, u);
            const float far = norm(then);
            if (far < 30 || dot(then, at(skin.normal, u)) < -.35f * far) continue;
            best = beside - .3f * behind; depth = .5f - behind; way = unit(b - a); share = skin.blunt[z(u)] ? 1.f : (.6f + .4f * firm(u)) * (1 - firm(v));
          }
        }
        if (best < 1e8f) { push[z(v)] = way * (share * std::min(depth, 20.f)); touched[z(v)] = 1; }
      }
    });
    if (round == 0) {
      active.clear();
      for (const int v : held) if (close[z(v)]) active.push_back(v);
    }
    next = push;
    for (int sweep = 0; sweep < 10; ++sweep)
      for (const int v : held) {
        Vec sum = push[z(v)]; float weight = 1;
        for (int e = skin.first[z(v)]; e < skin.first[z(v + 1)]; ++e) { sum = sum + next[z(skin.edges[z(e)])] * pull[z(e)]; weight += pull[z(e)]; }
        next[z(v)] = sum * (1 / weight);
      }
    push.swap(next);
    for (const int v : held) put(x, v, at(x, v) + push[z(v)] * (1 - firm(v)));
  }

  relax(fine ? 5 : 3, true);

  return static_cast<int>(std::count(touched.begin(), touched.end(), 1));
}

void Flow::start(std::span<const float> now, float dt) {
  if (!(dt > 0) || body_.size() != now.size() || last_.size() != now.size()) known_ = false;
  else for (std::size_t i = 0; i < now.size(); ++i) last_[i] += now[i] - body_[i];
  body_.assign(now.begin(), now.end());
  dt_ = dt;
}
void Flow::ride(std::span<const float> before, std::span<const float> after) {
  // The skin of the next frame starts from the joints again, so there the same way has to be taken back.
  if (known_) for (std::size_t i = 0; i < last_.size(); ++i) last_[i] += after[i] - before[i];
  for (std::size_t i = 0; i < body_.size(); ++i) body_[i] += after[i] - before[i];
}
void Flow::step(std::span<float> x) {
  if (known_) {
    const float share = 1 - std::exp(-dt_ / std::max(settle, 1e-3f)), most = fastest * dt_;
    for (int v = 0; v < static_cast<int>(x.size() / 3); ++v) {
      const Vec from = at(last_, v);
      Vec d = (at(x, v) - from) * share;
      if (const float l = norm(d); l > most) d = d * (most / l);
      put(x, v, from + d);
    }
  }
  last_.assign(x.begin(), x.end());
  known_ = true;
}

void Inertia::step(const Solver& solver, const Skin& skin, std::span<float> x, float dt, const Genes& genes) {
  const int n = static_cast<int>(skin.hold.size());
  if (!(dt > 0) || place_.size() != z(n)) ready_ = 0;
  if (ready_ == 0) {
    for (auto* a : {&place_, &speed_, &offset_, &rate_, &next_}) a->assign(z(n), Vec{});
    for (int v = 0; v < n; ++v) place_[z(v)] = at(x, v);
    ready_ = 1;
    return;
  }
  dt = std::min(dt, .1f);
  const auto normal = skin_normals(x, skin.triangles);
  const Tissue& give = genes.tissue;
  const float even = 1 - std::exp(-45 * dt * std::sqrt(give.skin));
  // The usual skin is part of the usual speeds: only what differs from it is added, as the square of a frequency.
  const float sheet = 370 * (give.skin * std::pow(.25f + .75f * genes.tight, 2.f) - 1);
  std::vector<char> seat;
  for (const auto& m : solver.body().muscles) seat.push_back(std::string_view(m.group) == "glutes");
  for (int v = 0; v < n; ++v) {
    const Vec p = at(x, v), speed = (p - place_[z(v)]) * (1 / dt);
    Vec push = ready_ > 1 ? (speed_[z(v)] - speed) * (1 / dt) : Vec{};   // mm/s2, felt from inside
    place_[z(v)] = p; speed_[z(v)] = speed;
    const float hold = skin.hold[z(v)], breast = skin.depth[z(v)];
    if (hold <= 0 && breast <= 0) continue;
    const float tense = std::clamp(solver.tension_at(skin, v), 0.f, 1.f);
    const float fat = hold * std::clamp(skin.fat[z(v)] * genes.fat, 0.f, 60.f), meat = hold * skin.meat[z(v)];
    // A quarter of a shear wave stands in the layers: four times the time it needs to cross them.
    const float soft = breast * std::sqrt(genes.fat);
    const int lead = skin.near[z(v * Skin::kNear)];
    const float firm = lead >= 0 && lead < static_cast<int>(seat.size()) && seat[z(lead)] ? give.buttock : 1.f;
    const float loose = std::sqrt(give.fat / firm), stiff_meat = std::sqrt(give.muscle * firm);
    const float across = .001f * (fat * loose / 1.3f + meat / (std::lerp(2.f, 8.f, tense) * stiff_meat) + soft * std::sqrt(give.fat / give.breast) / skin.speed[z(v)]);
    const auto pace = [&](float crossing) {
      const float free = 2 * std::numbers::pi_v<float> / (4 * std::max(crossing, .004f));
      return sheet == 0 ? free : std::sqrt(std::max(.4f * free * free, free * free + sheet));
    };
    // Gravity is part of the resting shape. When the body turns, tissue hangs a new way.
    if (const int e = skin.first[z(v)]; e < skin.first[z(v + 1)]) {
      const int u = skin.edges[z(e)];
      const auto frame = [&](std::span<const float> s, std::span<const float> m) {
        const Vec up = at(m, v), side = unit(at(s, u) - at(s, v) - up * dot(at(s, u) - at(s, v), up));
        return std::array<Vec, 3>{up, side, cross(up, side)};
      };
      const auto now = frame(x, normal), then = frame(skin.rest, skin.normal);
      constexpr Vec down{0, -9810, 0};
      push = push + down;
      for (std::size_t k = 0; k < 3; ++k) push = push - now[k] * dot(then[k], down);
    }
    const float strongest = 60000;
    if (const float s = norm(push); s > strongest) push = push * (strongest / s);
    // Exact answer of the oscillator for a push that is constant during the frame.
    const auto swing = [&](float w, Vec pushed, Vec offset, Vec rate) {
      const float damp = std::min(.95f, (.2f + .25f * tense * hold) * give.damping) * w;
      const Vec goal = pushed * (1 / (w * w));
      const float wd = std::sqrt(std::max(1e-6f, w * w - damp * damp)), fade = std::exp(-damp * dt), c = std::cos(wd * dt), s = std::sin(wd * dt);
      const Vec from = offset - goal, b = (rate + from * damp) * (1 / wd);
      return std::array<Vec, 2>{goal + (from * c + b * s) * fade, (b * (wd * c) - from * (wd * s) - (from * c + b * s) * damp) * fade};
    };
    const float w = pace(across);
    Vec o, r;
    if (give.side == 1) { const auto now = swing(w, push, offset_[z(v)], rate_[z(v)]); o = now[0]; r = now[1]; }
    else {                                                           // along the skin at a pace of its own
      const Vec a = at(normal, v);
      const auto up = [&](Vec q) { return a * dot(q, a); };
      const Vec push_up = up(push), offset_up = up(offset_[z(v)]), rate_up = up(rate_[z(v)]);
      const float deep = .001f * (fat * loose / 1.3f + soft * std::sqrt(give.fat / give.breast) / skin.speed[z(v)]);
      const auto rise = swing(w, push_up, offset_up, rate_up), slide = swing(pace(across + deep * (std::sqrt(give.side) - 1)), push - push_up, offset_[z(v)] - offset_up, rate_[z(v)] - rate_up);
      o = rise[0] + slide[0]; r = rise[1] + slide[1];
    }
    // Tissue shears easily and is hard to press; it gets stiffer as it stretches.
    const float most = (.35f * (fat + .4f * meat * (1 - tense)) + .55f * soft) * std::min(1.5f, .6f + .4f / std::sqrt(give.skin)) + .2f, length = norm(o);
    if (length > .5f * most) {
      const float bent = .5f * most + .5f * most * std::tanh((length - .5f * most) / (.5f * most));
      o = o * (bent / length); r = r * (bent / length);
    }
    offset_[z(v)] = o; rate_[z(v)] = r;
  }
  // Neighbours pull each other, so waves travel and a breast moves as one.
  for (auto* field : {&offset_, &rate_})
    for (int pass = 0; pass < 2; ++pass) {
      for (int v = 0; v < n; ++v) {
        next_[z(v)] = (*field)[z(v)];
        if (skin.hold[z(v)] <= 0 && skin.depth[z(v)] <= 0) continue;
        Vec sum{}; const int from = skin.first[z(v)], to = skin.first[z(v + 1)];
        for (int e = from; e < to; ++e) sum = sum + (*field)[z(skin.edges[z(e)])];
        next_[z(v)] = (*field)[z(v)] * (1 - .6f * even) + sum * (.6f * even / static_cast<float>(std::max(1, to - from)));
      }
      field->swap(next_);
    }
  for (int v = 0; v < n; ++v) {
    if (skin.hold[z(v)] <= 0 && skin.depth[z(v)] <= 0) continue;
    const Vec a = at(normal, v), o = offset_[z(v)];
    const float stiff = .55f * std::clamp(1 - skin.depth[z(v)] / 15, 0.f, 1.f);
    put(x, v, at(x, v) + o - a * (stiff * dot(o, a)));
  }
  ready_ = 2;
}
}  // namespace rengine::lsg::living
