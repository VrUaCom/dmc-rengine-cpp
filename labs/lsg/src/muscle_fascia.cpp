#include "rengine/lsg/living_body.hpp"

#include <algorithm>
#include <cmath>

// The fascia as a program of its own. Contact alone only pushes muscles apart, one pair at a time, and in a deep bend
// that leaves them crumpled and torn from each other. Fascia is what holds them together: a web that knows how the body
// was put together at rest and pulls every section back towards that order, never along the muscle, so it still slides.
//
//   taut    a muscle under its own tone takes the shortest way; it may be bent only as much as at rest or as what it lies on
//   sheet   bundles of one wide muscle stay side by side, so that it folds as a sheet and not as loose strings
//   tie     neighbours that lay on each other stay on each other: a bend opens no gap between them
namespace rengine::lsg::living {
namespace {
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float norm(Vec a) { return std::sqrt(dot(a, a)); }
std::size_t z(int i) { return static_cast<std::size_t>(i); }

Vec nearest(const Shape& b, Vec p) {
  const int n = static_cast<int>(b.sections.size());
  int k = 0; float best = 1e18f;
  for (int i = 0; i < n; ++i) { const Vec d = b.sections[z(i)].centre - p; if (const float q = dot(d, d); q < best) { best = q; k = i; } }
  Vec at = b.sections[z(k)].centre;
  for (int i = std::max(0, k - 1); i <= std::min(k, n - 2); ++i) {
    const Vec u = b.sections[z(i)].centre, e = b.sections[z(i + 1)].centre - u, q = u + e * std::clamp(dot(p - u, e) / std::max(1e-6f, dot(e, e)), 0.f, 1.f);
    if (const Vec d = q - p; dot(d, d) < best) { best = dot(d, d); at = q; }
  }
  return at;
}
Vec hollow(const Shape& a, int i) { return (a.sections[z(i - 1)].centre + a.sections[z(i + 1)].centre) * .5f - a.sections[z(i)].centre; }
float step(const Shape& a, int i) { return .5f * (norm(a.sections[z(i + 1)].centre - a.sections[z(i)].centre) + norm(a.sections[z(i)].centre - a.sections[z(i - 1)].centre)); }
}  // namespace

// What the web remembers of the resting body.
void Solver::weave() {
  web_.assign(shapes_.size(), {});
  for (int m = 0; m < static_cast<int>(shapes_.size()); ++m) {
    const auto& a = shapes_[z(m)];
    const int n = static_cast<int>(a.sections.size());
    auto& web = web_[z(m)];
    web.bend.resize(z(n));
    for (int i = 1; i + 1 < n; ++i) { const float h = step(a, i); web.bend[z(i)] = 2 * norm(hollow(a, i)) / std::max(1.f, h * h); }
    for (const int o : {m - 1, m + 1}) {
      if (!body_.muscles[z(m)].fan || o < 0 || o >= static_cast<int>(shapes_.size()) || body_.muscles[z(o)].fan != body_.muscles[z(m)].fan) continue;
      auto& gap = web.gap[o > m];
      for (const auto& s : a.sections) gap.push_back(norm(nearest(shapes_[z(o)], s.centre) - s.centre));
    }
  }
  for (auto& t : touches_) {
    const Vec p = shapes_[z(t.a)].sections[z(static_cast<int>(std::lround(t.s * static_cast<float>(shapes_[z(t.a)].sections.size() - 1))))].centre;
    t.gap = norm(nearest(shapes_[z(t.b)], p) - p);
  }
}

// Adds to the pushes of one round of contact what the web pulls.
void Solver::fascia(std::vector<std::array<Vec, 24>>& push, int from) const {
  if (web_.size() != shapes_.size() || rays_ == 0) return;
  const auto& f = body_.fascia;
  // Ties are listed by muscle.
  std::vector<int> first(shapes_.size() + 1);
  for (const auto& t : touches_) ++first[z(t.a + 1)];
  for (std::size_t m = 1; m < first.size(); ++m) first[m] += first[m - 1];
  each(static_cast<int>(shapes_.size()), [&](int m) {
    if (still(z(m)) && from == 0) return;
    const auto& a = shapes_[z(m)];
    const auto& web = web_[z(m)];
    const int n = static_cast<int>(a.sections.size());
    const float scale = static_cast<float>(web.bend.size() - 1) / static_cast<float>(n - 1);
    std::array<Vec, 24> pull{};
    const auto rest = [&](const std::vector<float>& v, int i) { return v[z(std::min(static_cast<int>(std::lround(static_cast<float>(i) * scale)), static_cast<int>(v.size()) - 1))]; };
    for (int i = 1; i + 1 < n; ++i) {
      const Vec p = a.sections[z(i)].centre, bow = hollow(a, i);
      const float h = step(a, i), allowed = .5f * h * h * (1.05f * rest(web.bend, i) + f.slack), now = norm(bow);
      if (now > allowed) pull[z(i)] = pull[z(i)] + bow * (f.taut * (now - allowed) / now);
      for (const int side : {0, 1}) {
        if (web.gap[z(side)].empty()) continue;
        const Vec d = nearest(shapes_[z(m + (side ? 1 : -1))], p) - p;
        const float gap = norm(d), want = 1.05f * rest(web.gap[z(side)], i);
        if (gap > want) pull[z(i)] = pull[z(i)] + d * (.5f * f.sheet * (gap - want) / gap);
      }
    }
    for (int k = first[z(m)]; k < first[z(m + 1)]; ++k) {
      const auto& t = touches_[z(k)];
      const int i = std::clamp(static_cast<int>(std::lround(t.s * static_cast<float>(n - 1))), 1, n - 2);
      const Vec p = a.sections[z(i)].centre, d = nearest(shapes_[z(t.b)], p) - p;
      const float gap = norm(d), open = gap - 1.1f * t.gap - 1;
      if (open > 0) pull[z(i)] = pull[z(i)] + d * (std::min(f.tie * open, 3.f) / gap);
    }
    for (int i = 1; i + 1 < n; ++i) {
      Vec along = a.sections[z(i + 1)].centre - a.sections[z(i - 1)].centre;
      along = along * (1 / std::max(1e-6f, norm(along)));
      Vec& q = pull[z(i)];
      q = q - along * dot(q, along);
      if (const float l = norm(q); l > 8) q = q * (8 / l);
      push[z(m)][z(i)] = push[z(m)][z(i)] + q;
    }
  });
}
}  // namespace rengine::lsg::living
