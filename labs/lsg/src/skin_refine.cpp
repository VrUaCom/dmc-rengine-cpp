#include "rengine/lsg/living_body.hpp"

#include <algorithm>
#include <cmath>
#include <map>

namespace rengine::lsg::living {
namespace {
Vec at(std::span<const float> a, int i) { const auto k = static_cast<std::size_t>(3 * i); return {a[k], a[k + 1], a[k + 2]}; }
Vec mix(Vec a, Vec b) { return {.5f * (a.x + b.x), .5f * (a.y + b.y), .5f * (a.z + b.z)}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
}  // namespace

Refined refine(std::span<const float> skin, std::span<const int> tri, std::span<const Fine> places) {
  Refined out;
  out.base = static_cast<int>(skin.size() / 3);
  out.triangles.assign(tri.begin(), tri.end());
  std::vector<float> x(skin.begin(), skin.end());
  for (int pass = 0; pass < 4; ++pass) {
    std::map<std::pair<int, int>, int> middle;                    // split edges; shared, so no cracks appear
    const auto split = [&](int a, int b) {
      const auto [i, j] = std::minmax(a, b);
      if (const auto f = middle.find({i, j}); f != middle.end()) return f->second;
      const Vec p = at(x, i), q = at(x, j), m = mix(p, q);
      const float length = std::hypot(p.x - q.x, p.y - q.y, p.z - q.z);
      for (const auto& f : places) {
        const float far = std::hypot(m.x - f.centre.x, m.y - f.centre.y, m.z - f.centre.z) / f.radius;
        if (far > 1 || length <= f.edge * (1 + far * far)) continue;
        const int n = static_cast<int>(x.size() / 3);
        out.parents.push_back({i, j});
        for (const float v : {m.x, m.y, m.z}) x.push_back(v);
        return middle[{i, j}] = n;
      }
      return middle[{i, j}] = -1;
    };
    std::vector<int> next;
    for (std::size_t t = 0; t < out.triangles.size(); t += 3) {
      int c[3]{out.triangles[t], out.triangles[t + 1], out.triangles[t + 2]};
      int m[3]{split(c[0], c[1]), split(c[1], c[2]), split(c[2], c[0])};
      const int cuts = (m[0] >= 0) + (m[1] >= 0) + (m[2] >= 0);
      const auto add = [&](int a, int b, int d) { next.insert(next.end(), {a, b, d}); };
      const auto turn = [&] { std::rotate(c, c + 1, c + 3); std::rotate(m, m + 1, m + 3); };
      if (cuts == 0) add(c[0], c[1], c[2]);
      else if (cuts == 1) {
        while (m[0] < 0) turn();
        add(c[0], m[0], c[2]); add(m[0], c[1], c[2]);
      } else if (cuts == 2) {
        while (m[2] >= 0) turn();
        add(m[0], c[1], m[1]);
        const Vec a = at(x, c[0]), b = at(x, m[1]), d = at(x, m[0]), e = at(x, c[2]);
        // The shorter diagonal keeps the triangles even.
        if (std::hypot(a.x - b.x, a.y - b.y, a.z - b.z) < std::hypot(d.x - e.x, d.y - e.y, d.z - e.z)) { add(c[0], m[0], m[1]); add(c[0], m[1], c[2]); }
        else { add(c[0], m[0], c[2]); add(m[0], m[1], c[2]); }
      } else { add(c[0], m[0], m[2]); add(m[0], c[1], m[1]); add(m[2], m[1], c[2]); add(m[0], m[1], m[2]); }
    }
    const bool done = next.size() == out.triangles.size();
    out.triangles.swap(next);
    if (done) break;
  }
  return out;
}

void Refined::apply(std::vector<float>& skin, std::vector<float>& normals) const {
  skin.resize(static_cast<std::size_t>(3 * base)); normals.resize(static_cast<std::size_t>(3 * base));
  for (const auto& [i, j] : parents) {
    const Vec p = at(skin, i), q = at(skin, j), a = at(normals, i), b = at(normals, j), e{q.x - p.x, q.y - p.y, q.z - p.z};
    // Middle of the cubic curve that leaves both ends at right angles to their normals.
    const float limit = .15f * std::sqrt(dot(e, e));
    const float u = std::clamp(dot(e, a), -limit, limit) / 8, v = std::clamp(-dot(e, b), -limit, limit) / 8;
    const Vec m = mix(p, q);
    for (const float k : {m.x - u * a.x - v * b.x, m.y - u * a.y - v * b.y, m.z - u * a.z - v * b.z}) skin.push_back(k);
    const Vec n = mix(a, b);
    const float l = 1 / std::max(1e-6f, std::sqrt(dot(n, n)));
    for (const float k : {n.x * l, n.y * l, n.z * l}) normals.push_back(k);
  }
}
}  // namespace rengine::lsg::living
