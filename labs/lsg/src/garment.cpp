#include "rengine/lsg/garment.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <stdexcept>
#include <utility>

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
int count(std::size_t n) { return static_cast<int>(n); }
Vec at(std::span<const float> a, int i) { return {a[z(3 * i)], a[z(3 * i + 1)], a[z(3 * i + 2)]}; }
void put(std::span<float> a, int i, Vec v) { a[z(3 * i)] = v.x; a[z(3 * i + 1)] = v.y; a[z(3 * i + 2)] = v.z; }

void add_normals(std::span<const float> x, std::span<const int> tri, std::span<float> out) {
  for (std::size_t t = 0; t + 2 < tri.size(); t += 3) {
    const Vec a = at(x, tri[t]), n = cross(at(x, tri[t + 1]) - a, at(x, tri[t + 2]) - a);
    for (std::size_t k = 0; k < 3; ++k) put(out, tri[t + k], at(out, tri[t + k]) + n);
  }
}
using Link = std::pair<int, int>;
Link link(int a, int b) { return {std::min(a, b), std::max(a, b)}; }

// Nearest point of a triangle, as shares of its corners.
std::array<float, 3> nearest(Vec p, Vec a, Vec b, Vec c) {
  const Vec ab = b - a, ac = c - a, ap = p - a;
  const float d1 = dot(ab, ap), d2 = dot(ac, ap);
  if (d1 <= 0 && d2 <= 0) return {1, 0, 0};
  const Vec bp = p - b;
  const float d3 = dot(ab, bp), d4 = dot(ac, bp);
  if (d3 >= 0 && d4 <= d3) return {0, 1, 0};
  const float vc = d1 * d4 - d3 * d2;
  if (vc <= 0 && d1 >= 0 && d3 <= 0) { const float t = d1 / std::max(1e-9f, d1 - d3); return {1 - t, t, 0}; }
  const Vec cp = p - c;
  const float d5 = dot(ab, cp), d6 = dot(ac, cp);
  if (d6 >= 0 && d5 <= d6) return {0, 0, 1};
  const float vb = d5 * d2 - d1 * d6;
  if (vb <= 0 && d2 >= 0 && d6 <= 0) { const float t = d2 / std::max(1e-9f, d2 - d6); return {1 - t, 0, t}; }
  const float va = d3 * d6 - d5 * d4;
  if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) { const float t = (d4 - d3) / std::max(1e-9f, d4 - d3 + d5 - d6); return {0, 1 - t, t}; }
  const float sum = va + vb + vc;
  if (!(sum > 1e-12f)) return {1, 0, 0};
  return {va / sum, vb / sum, vc / sum};
}
// What was cut may fall apart, as hands hang at the height of the hips. The garment is the largest connected piece.
template <class Roots>
std::vector<int> largest(Roots& all, const std::vector<int>& faces, const std::vector<int>& source, std::vector<char>& cover) {
  std::vector<int> piece(all.size());
  for (std::size_t i = 0; i < piece.size(); ++i) piece[i] = count(i);
  const auto top = [&](int i) { while (piece[z(i)] != i) i = piece[z(i)] = piece[z(piece[z(i)])]; return i; };
  for (std::size_t t = 0; t < faces.size(); t += 3) { piece[z(top(faces[t]))] = top(faces[t + 1]); piece[z(top(faces[t + 2]))] = top(faces[t + 1]); }
  std::map<int, int> sizes;
  for (std::size_t t = 0; t < faces.size(); t += 3) ++sizes[top(faces[t])];
  if (sizes.empty()) throw std::invalid_argument("garment: nothing to cut");
  const int keep = std::ranges::max_element(sizes, {}, &std::pair<const int, int>::second)->first;
  std::vector<int> renamed(all.size(), -1);
  Roots roots;
  std::vector<int> kept;
  for (std::size_t t = 0; t < faces.size(); t += 3) {
    if (top(faces[t]) != keep) continue;
    cover[z(source[t / 3])] = 1;
    for (std::size_t k = 0; k < 3; ++k) {
      int& to = renamed[z(faces[t + k])];
      if (to < 0) { to = count(roots.size()); roots.push_back(all[z(faces[t + k])]); }
      kept.push_back(to);
    }
  }
  all = std::move(roots);
  return kept;
}
}  // namespace

LegCut shorts_cut() { return {}; }
LegCut leggings_cut() {
  LegCut c;
  c.hem = 165; c.ease = 0; c.flare = 0; c.band = 40; c.snug = .1f; c.grip = .35f;
  c.cloth = {.18f, 260, .6f, .7f, 1.f};
  return c;
}

struct Garment::Seam {
  std::function<float(int)> room, hold;                      // for a corner of the cloth: mm to the body, and 0..1 how firmly it holds on to it
  std::function<float(int)> height;                          // for a vertex of the skin: mm inside the edge
  std::function<bool(int)> covered;                          // ... whether nothing of it is ever seen
  std::function<float(int)> press;                           // ... mm that it is drawn deeper
  std::span<const float> form{};
  float snug{}, waistband{};
  int smooth{24}, openings{3};
  bool level{true}, fine{true};                              // level: an edge keeps its height
};
Garment Garment::legwear(std::span<const float> skin, std::span<const int> tri, const LegCut& cut) {
  if (skin.size() % 3 != 0 || tri.size() % 3 != 0 || !(cut.waist > cut.hem + 2 * cut.band) || !(cut.band >= 0) || !(cut.ease >= 0) || !(cut.flare >= 0) || !(cut.snug >= 0 && cut.snug <= .3f) || !(cut.grip >= 0 && cut.grip <= 1) ||
      !(cut.cloth.weight > 0 && cut.cloth.stretch > 0 && cut.cloth.bend > 0 && cut.cloth.thickness > 0))
    throw std::invalid_argument("garment: wrong cut");
  const int n = count(skin.size() / 3);
  for (const int i : tri) if (i < 0 || i >= n) throw std::invalid_argument("garment: wrong triangle");
  Garment g;
  g.cloth_ = cut.cloth;
  g.skin_faces_.assign(tri.begin(), tri.end());

  // Cut the skin along both planes. New corners lie on its edges and know their place there.
  std::vector<int> index(z(n), -1);
  std::map<std::pair<Link, int>, int> crossing;
  const auto corner = [&](int v) {
    if (index[z(v)] < 0) { index[z(v)] = count(g.roots_.size()); g.roots_.push_back({v, v, v, 1, 0, 0}); }
    return index[z(v)];
  };
  struct End { int a, b; float t, y; };          // a point of an edge
  const auto name = [&](const End& e, int plane) {
    if (plane < 0) return corner(e.a);
    const auto [it, fresh] = crossing.try_emplace({link(e.a, e.b), plane}, count(g.roots_.size()));
    if (fresh) g.roots_.push_back({e.a, e.b, e.b, 1 - e.t, e.t, 0});
    return it->second;
  };
  std::vector<int> faces, source;
  for (std::size_t t = 0; t + 2 < tri.size(); t += 3) {
    std::vector<int> outline;
    for (std::size_t k = 0; k < 3; ++k) {
      const int a = tri[t + k], b = tri[t + (k + 1) % 3];
      const float ya = skin[z(3 * a + 1)], yb = skin[z(3 * b + 1)];
      if (ya >= cut.hem && ya <= cut.waist) outline.push_back(name({a, a, 0, ya}, -1));
      const std::array<float, 2> planes{ya < yb ? cut.hem : cut.waist, ya < yb ? cut.waist : cut.hem};
      for (const float y : planes)
        if ((ya < y && yb > y) || (ya > y && yb < y)) {
          const int lo = std::min(a, b), hi = std::max(a, b);
          const float yl = skin[z(3 * lo + 1)], yh = skin[z(3 * hi + 1)];
          outline.push_back(name({lo, hi, (y - yl) / (yh - yl), y}, y == cut.hem ? 0 : 1));
        }
    }
    for (std::size_t k = 2; k < outline.size(); ++k) {
      if (outline[0] == outline[k - 1] || outline[k] == outline[k - 1] || outline[0] == outline[k]) continue;
      faces.insert(faces.end(), {outline[0], outline[k - 1], outline[k]});
      source.push_back(count(t / 3));
    }
  }
  if (faces.empty()) throw std::invalid_argument("garment: no skin between waist and hem");

  std::vector<char> cover(tri.size() / 3);
  auto kept = largest(g.roots_, faces, source, cover);
  const auto high = [&g, skin](int i) { const auto& r = g.roots_[z(i)]; return skin[z(3 * r.a + 1)] * r.u + skin[z(3 * r.b + 1)] * r.v + skin[z(3 * r.c + 1)] * r.w; };
  Seam seam;
  seam.room = [&](int i) { const float down = (cut.waist - high(i)) / (cut.waist - cut.hem); return cut.cloth.thickness + cut.ease * std::min(1.f, 3 * down) + cut.flare * down * down; };
  seam.hold = [&](int i) { return std::max(cut.grip, std::clamp((high(i) - cut.waist + cut.band) / std::max(1.f, .25f * cut.band), 0.f, 1.f)); };
  seam.covered = [&](int v) { const float y = skin[z(3 * v + 1)]; return y > cut.hem + 45 && y < cut.waist - 15; };
  seam.press = [&](int v) { const float y = skin[z(3 * v + 1)]; return 5 * std::clamp(std::min(y - cut.hem + 6, cut.waist - y) / 14, 0.f, 1.f); };
  seam.snug = cut.snug; seam.waistband = .06f;
  g.sew(skin, tri, std::move(kept), cover, seam);
  return g;
}

Garment Garment::suit(std::span<const float> skin, std::span<const int> tri, std::span<const float> inside, std::span<const float> form, int openings, const SuitCut& cut) {
  if (skin.size() % 3 != 0 || tri.size() % 3 != 0 || inside.size() * 3 != skin.size() || !(form.empty() || form.size() == skin.size()) || openings < 1 || !(cut.ease >= 0) || !(cut.snug >= 0 && cut.snug <= .3f) || !(cut.hem >= 0) ||
      !(cut.cloth.weight > 0 && cut.cloth.stretch > 0 && cut.cloth.bend > 0 && cut.cloth.thickness > 0))
    throw std::invalid_argument("garment: wrong cut");
  const int n = count(inside.size());
  for (const int i : tri) if (i < 0 || i >= n) throw std::invalid_argument("garment: wrong triangle");
  Garment g;
  g.cloth_ = cut.cloth;
  g.skin_faces_.assign(tri.begin(), tri.end());
  // Along the line where `inside` is 0. A vertex on the line itself counts as inside.
  std::vector<int> index(z(n), -1);
  std::map<Link, int> crossing;
  std::vector<int> faces, source;
  for (std::size_t t = 0; t + 2 < tri.size(); t += 3) {
    std::vector<int> outline;
    for (std::size_t k = 0; k < 3; ++k) {
      const int a = tri[t + k], b = tri[t + (k + 1) % 3];
      const bool in = inside[z(a)] >= 0;
      if (in) {
        if (index[z(a)] < 0) { index[z(a)] = count(g.roots_.size()); g.roots_.push_back({a, a, a, 1, 0, 0}); }
        outline.push_back(index[z(a)]);
      }
      if (in == (inside[z(b)] >= 0)) continue;
      const Link e = link(a, b);
      const auto [it, fresh] = crossing.try_emplace(e, count(g.roots_.size()));
      if (fresh) {
        // Not nearer to a vertex than a tenth, or the cloth gets triangles without a width.
        const float s = std::clamp(inside[z(e.first)] / (inside[z(e.first)] - inside[z(e.second)]), .1f, .9f);
        g.roots_.push_back({e.first, e.second, e.second, 1 - s, s, 0});
      }
      outline.push_back(it->second);
    }
    for (std::size_t k = 2; k < outline.size(); ++k) { faces.insert(faces.end(), {outline[0], outline[k - 1], outline[k]}); source.push_back(count(t / 3)); }
  }
  std::vector<char> cover(tri.size() / 3);
  auto kept = largest(g.roots_, faces, source, cover);
  const auto deep = [&g, inside](int i) { const auto& r = g.roots_[z(i)]; return inside[z(r.a)] * r.u + inside[z(r.b)] * r.v + inside[z(r.c)] * r.w; };
  Seam seam;
  seam.room = [&](int i) { return cut.cloth.thickness + cut.ease * std::clamp(deep(i) / 45, 0.f, 1.f); };
  const auto high = [&g, skin](int i) { const auto& r = g.roots_[z(i)]; return skin[z(3 * r.a + 1)] * r.u + skin[z(3 * r.b + 1)] * r.v + skin[z(3 * r.c + 1)] * r.w; };
  seam.hold = [&](int i) { return cut.hem > 0 && high(i) > cut.hangs ? std::clamp((cut.hem - deep(i)) / (.5f * cut.hem), 0.f, 1.f) : 0.f; };
  seam.covered = [&](int v) { return inside[z(v)] > 30; };
  seam.press = [&](int v) { return 5 * std::clamp(inside[z(v)] / 14, 0.f, 1.f); };
  seam.form = form; seam.snug = cut.snug; seam.smooth = form.empty() ? 24 : 4; seam.openings = openings; seam.level = false; seam.fine = cut.fine;
  g.sew(skin, tri, std::move(kept), cover, seam);
  return g;
}

float Garment::drawn() const {
  std::vector<float> all;
  for (const auto& t : ties_) if (t.thread && t.length > 2) all.push_back(norm(at(place_, t.b) - at(place_, t.a)) / t.length - 1);
  if (all.empty()) return 0;
  const auto most = all.begin() + static_cast<std::ptrdiff_t>(all.size() * 19 / 20);
  std::nth_element(all.begin(), most, all.end());
  return *most;
}
std::vector<float> Garment::taken(std::span<const float> skin) const {
  if (3 * skin.size() != now_.size()) throw std::invalid_argument("garment: another skin");
  std::vector<float> out;
  for (const auto& r : roots_) out.push_back(skin[z(r.a)] * r.u + skin[z(r.b)] * r.v + skin[z(r.c)] * r.w);
  return out;
}
float Garment::away() const {
  float most = 0;
  for (int i = 0; i < count(touch_.size()); ++i) {
    const auto& t = touch_[z(i)];
    const Vec p = at(before_, region_faces_[z(3 * t.triangle)]) * t.u + at(before_, region_faces_[z(3 * t.triangle + 1)]) * t.v + at(before_, region_faces_[z(3 * t.triangle + 2)]) * t.w;
    most = std::max(most, norm(at(place_, i) - p));
  }
  return most;
}

void Garment::sew(std::span<const float> skin, std::span<const int> tri, std::vector<int> kept, const std::vector<char>& cover, const Seam& seam) {
  Garment& g = *this;
  const int n = count(skin.size() / 3);
  std::vector<Root> roots = std::move(g.roots_);
  // Every triangle becomes four: cloth folds finer than skin.
  std::map<Link, int> half;
  const auto middle = [&](int a, int b) {
    const auto [it, fresh] = half.try_emplace(link(a, b), count(roots.size()));
    if (fresh) {
      // Shares of up to three skin vertices; an edge of the cut never needs more.
      std::map<int, float> sum;
      for (const int i : {a, b}) { const Root r = roots[z(i)]; sum[r.a] += .5f * r.u; sum[r.b] += .5f * r.v; sum[r.c] += .5f * r.w; }
      Root r{sum.begin()->first, sum.begin()->first, sum.begin()->first, 0, 0, 0};
      int k = 0;
      for (const auto& [v, w] : sum) if (w > 0) { (k == 0 ? r.a : k == 1 ? r.b : r.c) = v; (k == 0 ? r.u : k == 1 ? r.v : r.w) = w; ++k; }
      if (k > 3) throw std::logic_error("garment: an edge outside a triangle");
      roots.push_back(r);
    }
    return it->second;
  };
  if (!seam.fine) g.faces_ = kept;
  else for (std::size_t t = 0; t < kept.size(); t += 3) {
    const int a = kept[t], b = kept[t + 1], c = kept[t + 2], d = middle(a, b), e = middle(b, c), f = middle(c, a);
    g.faces_.insert(g.faces_.end(), {a, d, f, d, b, e, f, e, c, d, e, f});
  }
  g.roots_ = std::move(roots);
  const int m = count(g.roots_.size());

  // Edges, the openings, and the pairs across an edge that resist bending.
  std::map<Link, std::array<int, 2>> across;
  std::map<Link, int> used;
  for (std::size_t t = 0; t < g.faces_.size(); t += 3)
    for (std::size_t k = 0; k < 3; ++k) {
      const Link e = link(g.faces_[t + k], g.faces_[t + (k + 1) % 3]);
      const int i = used[e]++;
      if (i > 1) throw std::invalid_argument("garment: the skin branches");
      across[e][z(i)] = g.faces_[t + (k + 2) % 3];
    }
  std::vector<int> loop(z(m));
  for (int i = 0; i < m; ++i) loop[z(i)] = i;
  const auto end = [&](int i) { while (loop[z(i)] != i) i = loop[z(i)] = loop[z(loop[z(i)])]; return i; };
  std::vector<char> rim(z(m));
  for (const auto& [e, k] : used) if (k == 1) { loop[z(end(e.first))] = end(e.second); rim[z(e.first)] = rim[z(e.second)] = 1; }
  for (int i = 0; i < m; ++i) g.openings_ += rim[z(i)] && end(i) == i;
  if (g.openings_ != seam.openings) throw std::invalid_argument("garment: the cut has other openings than it should");

  // The pattern: a smooth shape that spans hollows of the body instead of following them.
  std::vector<std::vector<int>> next(z(m));
  for (const auto& [e, k] : used) { next[z(e.first)].push_back(e.second); next[z(e.second)].push_back(e.first); }
  std::vector<float> shape(z(3 * m)), even;
  const auto cut_to = seam.form.empty() ? skin : seam.form;
  for (int i = 0; i < m; ++i) { const auto& r = g.roots_[z(i)]; put(shape, i, at(cut_to, r.a) * r.u + at(cut_to, r.b) * r.v + at(cut_to, r.c) * r.w); }
  const std::vector<float> body = shape;
  std::vector<float> out(shape.size());
  const auto smooth = [&](int passes) {
    for (int pass = 0; pass < passes; ++pass) {
      even = shape;
      for (int i = 0; i < m; ++i) {
        Vec sum{}; int k = 0;
        for (const int o : next[z(i)]) if (!rim[z(i)] || rim[z(o)]) { sum = sum + at(shape, o); ++k; }
        put(even, i, at(shape, i) * .4f + sum * (.6f / static_cast<float>(std::max(1, k))));
        if (rim[z(i)] && seam.level) even[z(3 * i + 1)] = body[z(3 * i + 1)];
      }
      shape.swap(even);
    }
  };
  smooth(seam.smooth);
  add_normals(shape, g.faces_, out);
  g.lift_.resize(z(m)); g.hold_.resize(z(m));
  for (int i = 0; i < m; ++i) {
    const Vec p = at(shape, i), q = at(body, i), side = unit(at(out, i));
    const float room = seam.room(i);
    put(shape, i, p + side * (std::max(0.f, dot(q - p, side)) + room));
    g.lift_[z(i)] = room;
    g.hold_[z(i)] = seam.hold(i);
  }
  smooth(4);

  g.mass_.resize(z(m));
  for (std::size_t t = 0; t < g.faces_.size(); t += 3) {
    const Vec a = at(shape, g.faces_[t]);
    const float area = .5f * norm(cross(at(shape, g.faces_[t + 1]) - a, at(shape, g.faces_[t + 2]) - a));
    for (std::size_t k = 0; k < 3; ++k) g.mass_[z(g.faces_[t + k])] += area * 1e-6f * g.cloth_.weight / 3;
  }
  for (float& w : g.mass_) w = std::max(w, 1e-7f);
  for (const auto& [e, k] : used) {
    const float band = std::min(g.hold_[z(e.first)], g.hold_[z(e.second)]);
    // The waistband is sewn from elastic: a little short, so it grips.
    g.ties_.push_back({e.first, e.second, norm(at(shape, e.first) - at(shape, e.second)) * (1 - std::max(seam.snug, seam.waistband * band)), 1 / g.cloth_.stretch, true});
    if (k == 2) {
      const auto& o = across[e];
      g.ties_.push_back({o[0], o[1], norm(at(shape, o[0]) - at(shape, o[1])), 1 / g.cloth_.bend, false});
    }
  }

  // The skin that can touch the cloth: some way above the waist and below the hem.
  std::vector<char> close(z(n));
  for (const auto& r : g.roots_) close[z(r.a)] = close[z(r.b)] = close[z(r.c)] = 1;
  for (int ring = 0; ring < 5; ++ring) {
    auto wider = close;
    for (std::size_t t = 0; t < tri.size(); t += 3)
      if (close[z(tri[t])] || close[z(tri[t + 1])] || close[z(tri[t + 2])]) wider[z(tri[t])] = wider[z(tri[t + 1])] = wider[z(tri[t + 2])] = 1;
    close.swap(wider);
  }
  for (int v = 0; v < n; ++v) if (close[z(v)]) g.region_.push_back(v);
  g.first_.assign(z(n + 1), 0);
  for (std::size_t t = 0; t < tri.size(); t += 3) {
    if (!close[z(tri[t])] || !close[z(tri[t + 1])] || !close[z(tri[t + 2])]) continue;
    g.region_faces_.insert(g.region_faces_.end(), {tri[t], tri[t + 1], tri[t + 2]});
    for (std::size_t k = 0; k < 3; ++k) ++g.first_[z(tri[t + k] + 1)];
  }
  for (int v = 0; v < n; ++v) g.first_[z(v + 1)] += g.first_[z(v)];
  g.around_.resize(g.region_faces_.size());
  auto fill = g.first_;
  for (std::size_t t = 0; t < g.region_faces_.size(); ++t) g.around_[z(fill[z(g.region_faces_[t])]++)] = count(t / 3);

  std::vector<Link> pairs;
  for (std::size_t t = 0; t < g.region_faces_.size(); t += 3)
    for (std::size_t k = 0; k < 3; ++k) { const int a = g.region_faces_[t + k], b = g.region_faces_[t + (k + 1) % 3]; pairs.push_back({a, b}); pairs.push_back({b, a}); }
  std::ranges::sort(pairs);
  pairs.erase(std::ranges::unique(pairs).begin(), pairs.end());
  g.begin_.assign(z(n + 1), 0);
  for (const auto& [a, b] : pairs) { ++g.begin_[z(a + 1)]; g.beside_.push_back(b); }
  for (int v = 0; v < n; ++v) g.begin_[z(v + 1)] += g.begin_[z(v)];

  // Skin well inside the edges may be left out of the drawing.
  g.hidden_.assign(tri.size() / 3, 0);
  for (std::size_t t = 0; t < cover.size(); ++t) {
    bool inside = cover[t] != 0;
    for (std::size_t k = 0; k < 3; ++k) inside = inside && seam.covered(tri[3 * t + k]);
    g.hidden_[t] = inside;
  }
  std::vector<char> under(z(n));
  for (std::size_t t = 0; t < cover.size(); ++t) if (cover[t]) for (std::size_t k = 0; k < 3; ++k) under[z(tri[3 * t + k])] = 1;
  for (const int v : g.region_) {
    g.tuck_.push_back(under[z(v)] ? seam.press(v) : 0.f);
  }
  g.place_ = shape;
  if (!seam.form.empty()) g.start_ = shape;
  g.speed_.assign(shape.size(), 0); g.old_ = shape;
  g.normal_.assign(z(3 * n), 0); g.now_.assign(z(3 * n), 0); g.before_.assign(z(3 * n), 0);
  g.skin_.assign(z(3 * n), 0);
  g.last_.resize(z(m)); g.touch_.resize(z(m));
}

std::vector<float> Garment::normals() const {
  std::vector<float> out(place_.size());
  add_normals(place_, faces_, out);
  for (int i = 0; i < count(out.size() / 3); ++i) put(out, i, unit(at(out, i)));
  return out;
}

// The nearest place on the skin, by walking downhill over it from the last one. It never jumps to the other leg.
void Garment::find(std::span<const float> skin) {
  for (const int v : region_) put(normal_, v, {});
  add_normals(skin, region_faces_, normal_);
  for (const int v : region_) put(normal_, v, unit(at(normal_, v)));
  for (int i = 0; i < count(last_.size()); ++i) {
    const Vec p = at(place_, i);
    const auto off = [&](int v) { const Vec d = at(skin, v) - p; return dot(d, d); };
    const auto walk = [&](int v) {
      float best = off(v);
      for (int k = 0; k < 40; ++k) {
        int to = v;
        for (int e = first_[z(v)]; e < first_[z(v + 1)]; ++e)
          for (int c = 0; c < 3; ++c) { const int o = region_faces_[z(3 * around_[z(e)] + c)]; if (const float d = off(o); d < best) { best = d; to = o; } }
        if (to == v) break;
        v = to;
      }
      return v;
    };
    // Far from where it was cut it does not trust the last place: it may have gone through a limb and hang on the wrong side.
    const auto& r = roots_[z(i)];
    const bool lost = norm(at(skin, r.a) * r.u + at(skin, r.b) * r.v + at(skin, r.c) * r.w - p) > .9f * leash(i);
    const int b = walk(r.a), a = lost ? b : walk(last_[z(i)]), v = last_[z(i)] = off(a) <= off(b) ? a : b;
    float best = 1e18f;
    for (int e = first_[z(v)]; e < first_[z(v + 1)]; ++e) {
      const int t = around_[z(e)];
      const Vec x = at(skin, region_faces_[z(3 * t)]), y = at(skin, region_faces_[z(3 * t + 1)]), w = at(skin, region_faces_[z(3 * t + 2)]);
      const auto s = nearest(p, x, y, w);
      const Vec d = x * s[0] + y * s[1] + w * s[2] - p;
      if (dot(d, d) < best) { best = dot(d, d); touch_[z(i)] = {t, s[0], s[1], s[2]}; }
    }
  }
}

void Garment::tuck(std::span<float> skin) const {
  if (skin.size() != now_.size()) throw std::invalid_argument("garment: another skin");
  std::vector<float> normal(skin.size());
  add_normals(skin, region_faces_, normal);
  for (std::size_t i = 0; i < region_.size(); ++i) put(skin, region_[i], at(skin, region_[i]) - unit(at(normal, region_[i])) * tuck_[i]);
}

// What the cloth lies on: the skin with its narrow hollows bridged, as a stretched cloth does. Only outward.
void Garment::fill(std::span<const float> skin, std::vector<float>& out) const {
  std::copy(skin.begin(), skin.end(), out.begin());
  std::vector<float> normal(skin.size()), even(skin.size());
  add_normals(skin, region_faces_, normal);
  for (const int v : region_) put(normal, v, unit(at(normal, v)));
  for (int pass = 0; pass < 3; ++pass) {               // in a crease the direction of the whole patch counts
    for (const int v : region_) {
      Vec sum = at(normal, v);
      for (int e = begin_[z(v)]; e < begin_[z(v + 1)]; ++e) sum = sum + at(normal, beside_[z(e)]);
      put(even, v, unit(sum));
    }
    normal.swap(even);
  }
  for (int pass = 0; pass < 10; ++pass)
    for (const int v : region_) {
      const int from = begin_[z(v)], to = begin_[z(v + 1)];
      if (from == to) continue;
      Vec sum{};
      for (int e = from; e < to; ++e) sum = sum + at(out, beside_[z(e)]);
      const Vec p = at(out, v), side = at(normal, v);
      const float under = dot(sum * (1 / static_cast<float>(to - from)) - p, side);
      if (under > .3f) put(out, v, p + side * (.8f * (under - .3f)));
    }
}

void Garment::dress(std::span<const float> skin) {
  for (const int v : region_) put(normal_, v, {});
  add_normals(skin, region_faces_, normal_);
  for (int i = 0; i < count(roots_.size()); ++i) {
    const auto& r = roots_[z(i)];
    const Vec side = unit(at(normal_, r.a) * r.u + at(normal_, r.b) * r.v + at(normal_, r.c) * r.w);
    put(place_, i, at(skin, r.a) * r.u + at(skin, r.b) * r.v + at(skin, r.c) * r.w + side * lift_[z(i)]);
    last_[z(i)] = r.a;
  }
  // Sewn to a form, it is put on as it was cut: from the outside it finds the skin, and no crease catches it.
  if (!start_.empty()) place_ = start_;
  std::fill(speed_.begin(), speed_.end(), 0.f);
}

// One small step of position based dynamics with compliance, which gives the same cloth at any step size.
void Garment::advance(std::span<const float> skin, std::span<const float> from, float dt) {
  const int m = count(roots_.size());
  const float keep = std::exp(-1.5f * dt), soft = 1 / (dt * dt);          // air slows cloth down
  old_ = place_;
  for (int i = 0; i < m; ++i) {
    const Vec v = at(speed_, i) * keep + Vec{0, -9810 * dt, 0};
    put(place_, i, at(place_, i) + v * dt);
  }
  for (const auto& t : ties_) {
    const Vec d = at(place_, t.b) - at(place_, t.a);
    const float l = norm(d), wa = 1 / mass_[z(t.a)], wb = 1 / mass_[z(t.b)];
    if (l < 1e-6f) continue;
    const Vec pull = d * ((l - t.length) / (l * (wa + wb + t.give * soft)));
    put(place_, t.a, at(place_, t.a) + pull * wa);
    put(place_, t.b, at(place_, t.b) - pull * wb);
  }
  for (int i = 0; i < m; ++i) {
    const auto& t = touch_[z(i)];
    const int a = region_faces_[z(3 * t.triangle)], b = region_faces_[z(3 * t.triangle + 1)], c = region_faces_[z(3 * t.triangle + 2)];
    Vec p = at(place_, i);
    const auto& r = roots_[z(i)];
    const Vec home = at(skin, r.a) * r.u + at(skin, r.b) * r.v + at(skin, r.c) * r.w;
    // The band grips the skin it was cut from.
    if (hold_[z(i)] > 0) p = p + (home - p) * (hold_[z(i)] * (1 - std::exp(-60 * dt)));
    // No garment slides further over the body than its cut has room. This also brings back what a leap of the body tore off.
    if (const float way = norm(p - home), most = leash(i); way > most) p = home + (p - home) * (most / way);
    const Vec ground = at(skin, a) * t.u + at(skin, b) * t.v + at(skin, c) * t.w;
    const Vec out = unit(at(normal_, a) * t.u + at(normal_, b) * t.v + at(normal_, c) * t.w);
    const float deep = cloth_.thickness - dot(p - ground, out);
    if (deep > 0) {
      p = p + out * deep;
      const Vec carried = ground - (at(from, a) * t.u + at(from, b) * t.v + at(from, c) * t.w);
      Vec slip = p - at(old_, i) - carried;
      slip = slip - out * dot(slip, out);
      // Coulomb: friction stops at most its share of how hard the cloth is pressed on.
      const float s = norm(slip), grip = cloth_.friction * deep + .02f * cloth_.friction;
      p = p - slip * (s > grip ? grip / s : 1);
    }
    put(place_, i, p);
  }
  for (std::size_t k = 0; k < place_.size(); ++k) speed_[k] = std::clamp((place_[k] - old_[k]) / dt, -2e4f, 2e4f);
}

void Garment::step(std::span<const float> skin, float dt) {
  if (skin.size() != now_.size()) throw std::invalid_argument("garment: another skin");
  constexpr float small = 1.f / 600;
  fill(skin, skin_);
  if (!worn_) {
    dress(skin_);
    before_ = skin_;
    for (int k = 0; k < 120; ++k) {
      if (k % 5 == 0) find(skin_);
      advance(skin_, skin_, small);
      for (float& v : speed_) v *= .9f;
    }
    worn_ = true;
    return;
  }
  if (!(dt > 0)) return;
  dt = std::min(dt, .05f);
  const int steps = std::max(1, static_cast<int>(std::ceil(dt / small - .01f)));
  auto from = before_;
  for (int k = 1; k <= steps; ++k) {
    const float t = static_cast<float>(k) / static_cast<float>(steps);
    for (const int v : region_) put(now_, v, at(before_, v) * (1 - t) + at(skin_, v) * t);
    if (k % 4 == 1) find(now_);
    advance(now_, from, dt / static_cast<float>(steps));
    for (const int v : region_) put(from, v, at(now_, v));
  }
  before_ = skin_;
}
}  // namespace rengine::lsg::living
