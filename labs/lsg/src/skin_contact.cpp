#include "rengine/lsg/living_body.hpp"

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

int Solver::contact(const Skin& skin, std::span<float> x) const {
  const int n = static_cast<int>(skin.hold.size());
  if (rays_ == 0) return 0;
  std::vector<int> held;
  for (int v = 0; v < n; ++v) if (skin.hold[z(v)] > 0) held.push_back(v);
  std::vector<char> touched(z(n));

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
    for (int pass = 0; pass < passes; ++pass) {
      for (const int v : held) {
        if (crumple[z(v)] < .02f) continue;
        Vec sum{}; const int from = skin.first[z(v)], to = skin.first[z(v + 1)];
        for (int e = from; e < to; ++e) sum = sum + at(x, skin.edges[z(e)]);
        even[z(v)] = sum * (1 / static_cast<float>(std::max(1, to - from)));
      }
      for (const int v : held) if (crumple[z(v)] >= .02f) put(x, v, at(x, v) * (1 - .6f * crumple[z(v)]) + even[z(v)] * (.6f * crumple[z(v)]));
    }
  };
  relax(rays_ >= 20 ? 10 : 5, false);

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
  const int rounds = rays_ >= 20 ? 4 : 2;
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
    auto normal = skin_normals(x, skin.inner);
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
    grid.resize(active.size());
    for (std::size_t i = 0; i < active.size(); ++i) grid[i] = {key(at(x, active[i])), active[i]};
    std::sort(grid.begin(), grid.end());
    start.clear();
    for (std::size_t i = 0; i < grid.size(); ++i) start.try_emplace(grid[i].first, static_cast<int>(i));
    std::fill(push.begin(), push.end(), Vec{});
    each(chunks, [&](int c) {
      for (int i = c * chunk; i < std::min<int>((c + 1) * chunk, static_cast<int>(active.size())); ++i) {
        const int v = active[z(i)];
        const Vec p = at(x, v), a = at(normal, v), home = at(skin.rest, v);
        float best = 1e9f, depth = 0; Vec way{};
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
            best = beside - .3f * behind; depth = .5f - behind; way = unit(b - a);
          }
        }
        if (best < 1e8f) { push[z(v)] = way * (.6f * std::min(depth, 20.f)); touched[z(v)] = 1; }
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
    for (const int v : held) put(x, v, at(x, v) + push[z(v)]);
  }

  relax(rays_ >= 20 ? 5 : 3, true);

  // Solids. Tissue is almost incompressible: what a seat takes away comes out around it.
  for (const auto& solid : solids_) {
    std::vector<float> area(z(n)), bulge(z(n)), smooth(z(n));
    double lost = 0;
    const auto normal = skin_normals(x, skin.inner);
    for (std::size_t t = 0; t + 2 < skin.inner.size(); t += 3) {
      const int i = skin.inner[t], j = skin.inner[t + 1], k = skin.inner[t + 2];
      const float s = norm(cross(at(x, j) - at(x, i), at(x, k) - at(x, i))) / 6;
      for (const int v : {i, j, k}) area[z(v)] += s;
    }
    std::vector<char> pressed(z(n));
    for (const int v : held) {
      Vec out;
      const float d = solid.distance(at(x, v), &out);
      if (d >= 0) continue;
      pressed[z(v)] = touched[z(v)] = 1;
      bulge[z(v)] = -d;
      lost += static_cast<double>(-d * area[z(v)] * std::max(0.f, -dot(out, at(normal, v))));
      put(x, v, at(x, v) + out * -d);
    }
    if (lost <= 0) continue;
    for (int pass = 0; pass < 14; ++pass) {
      for (const int v : held) {
        float sum = 0; const int from = skin.first[z(v)], to = skin.first[z(v + 1)];
        for (int e = from; e < to; ++e) sum += bulge[z(skin.edges[z(e)])];
        smooth[z(v)] = .3f * bulge[z(v)] + .7f * sum / static_cast<float>(std::max(1, to - from));
      }
      bulge.swap(smooth);
    }
    double room = 0;
    for (const int v : held) if (!pressed[z(v)]) room += static_cast<double>(bulge[z(v)] * area[z(v)]);
    // The muscles below have already widened; the fat brings the rest.
    const float share = room > 0 ? std::min(4.f, static_cast<float>(.5 * lost / room)) : 0.f;
    for (const int v : held) {
      if (pressed[z(v)]) continue;
      Vec p = at(x, v) + at(normal, v) * (14 * std::tanh(share * bulge[z(v)] / 14)), out;
      if (const float d = solid.distance(p, &out); d < 0) p = p + out * -d;
      put(x, v, p);
    }
  }
  return static_cast<int>(std::count(touched.begin(), touched.end(), 1));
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
  const float even = 1 - std::exp(-45 * dt);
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
    const float across = .001f * (fat / 1.3f + meat / std::lerp(2.f, 8.f, tense) + soft / skin.speed[z(v)]);
    const float w = 2 * std::numbers::pi_v<float> / (4 * std::max(across, .004f)), damp = (.2f + .25f * tense * hold) * w;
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
    const Vec goal = push * (1 / (w * w));
    const float wd = std::sqrt(std::max(1e-6f, w * w - damp * damp)), fade = std::exp(-damp * dt), c = std::cos(wd * dt), s = std::sin(wd * dt);
    const Vec from = offset_[z(v)] - goal, rate = rate_[z(v)];
    const Vec b = (rate + from * damp) * (1 / wd);
    Vec o = goal + (from * c + b * s) * fade;
    Vec r = (b * (wd * c) - from * (wd * s) - (from * c + b * s) * damp) * fade;
    // Tissue shears easily and is hard to press; it gets stiffer as it stretches.
    const float most = .35f * (fat + .4f * meat * (1 - tense)) + .55f * soft + .2f, length = norm(o);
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
