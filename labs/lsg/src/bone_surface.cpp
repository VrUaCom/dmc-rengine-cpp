#include "rengine/lsg/bone_shape.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace rengine::lsg::living {
// One point in every box of a grid that the surface goes through, drawn onto the surface along its own direction; the points
// of the four boxes around an edge that the surface cuts are joined. Closed wherever the formula is.
Surface bone_surface(const Bone& bone, float edge) {
  if (!(edge > 0)) throw std::invalid_argument("bone surface: no size");
  // Two cells around a bone are empty, and a box more keeps the surface inside the grid.
  const float corner[3]{bone.corner.x, bone.corner.y, bone.corner.z};
  float low[3], h[3]; int n[3];
  for (std::size_t a = 0; a < 3; ++a) {
    const float from = corner[a] + bone.cell, to = corner[a] + static_cast<float>(bone.size[a] - 2) * bone.cell;
    const int inner = std::max(2, static_cast<int>(std::ceil((to - from) / edge)));
    h[a] = (to - from) / static_cast<float>(inner);
    n[a] = inner + 3;
    low[a] = from - h[a];
  }
  const auto place = [&](float x, float y, float z) {
    const float q[3]{low[0] + h[0] * x, low[1] + h[1] * y, low[2] + h[2] * z};
    Vec p = bone.middle;
    for (std::size_t a = 0; a < 3; ++a) { p.x += bone.axes[a].x * q[a]; p.y += bone.axes[a].y * q[a]; p.z += bone.axes[a].z * q[a]; }
    return p;
  };
  const auto index = [&](int i, int j, int k) { return static_cast<std::size_t>((i * n[1] + j) * n[2] + k); };
  const auto f = [](int i) { return static_cast<float>(i); };
  std::vector<float> value(index(n[0] - 1, n[1] - 1, n[2] - 1) + 1);
  for (int i = 0; i < n[0]; ++i) for (int j = 0; j < n[1]; ++j) for (int k = 0; k < n[2]; ++k) {
    const bool rim = i == 0 || j == 0 || k == 0 || i == n[0] - 1 || j == n[1] - 1 || k == n[2] - 1;
    value[index(i, j, k)] = rim ? 1.f : bone.distance(place(f(i), f(j), f(k)));
  }
  // A mirrored bone has a mirrored grid.
  const Vec &e = bone.axes[0], &g = bone.axes[1], &r = bone.axes[2];
  const bool mirrored = e.x * (g.y * r.z - g.z * r.y) + e.y * (g.z * r.x - g.x * r.z) + e.z * (g.x * r.y - g.y * r.x) < 0;
  Surface out;
  std::vector<int> point(value.size(), -1);
  for (int i = 0; i + 1 < n[0]; ++i) for (int j = 0; j + 1 < n[1]; ++j) for (int k = 0; k + 1 < n[2]; ++k) {
    float sum[3]{}; int cuts = 0;
    for (int e = 0; e < 12; ++e) {
      const int axis = e / 4, u = (axis + 1) % 3, v = (axis + 2) % 3;
      int a[3]{}; a[u] = e & 1; a[v] = e >> 1 & 1;
      int b[3]{a[0], a[1], a[2]}; b[axis] = 1;
      const float x = value[index(i + a[0], j + a[1], k + a[2])], y = value[index(i + b[0], j + b[1], k + b[2])];
      if ((x < 0) == (y < 0)) continue;
      ++cuts;
      for (int c = 0; c < 3; ++c) sum[c] += f(a[c]) + (c == axis ? x / (x - y) : 0.f);
    }
    if (!cuts) continue;
    Vec p = place(f(i) + sum[0] / f(cuts), f(j) + sum[1] / f(cuts), f(k) + sum[2] / f(cuts));
    for (int step = 0; step < 2; ++step) {                           // no further than the box, so that no triangle turns over
      Vec way; const float d = std::clamp(bone.distance(p, &way), -.35f * edge, .35f * edge);
      p = {p.x - way.x * d, p.y - way.y * d, p.z - way.z * d};
    }
    point[index(i, j, k)] = static_cast<int>(out.points.size() / 3);
    out.points.insert(out.points.end(), {p.x, p.y, p.z});
  }
  for (int i = 0; i + 1 < n[0]; ++i) for (int j = 0; j + 1 < n[1]; ++j) for (int k = 0; k + 1 < n[2]; ++k)
    for (int axis = 0; axis < 3; ++axis) {
      int to[3]{i, j, k};
      if (to[(axis + 1) % 3] == 0 || to[(axis + 2) % 3] == 0) continue;  // an edge of the outermost boxes, where all is outside
      ++to[axis];
      const bool inside = value[index(i, j, k)] < 0;
      if (inside == (value[index(to[0], to[1], to[2])] < 0)) continue;
      const int u = (axis + 1) % 3, v = (axis + 2) % 3;
      int four[4];
      for (int q = 0; q < 4; ++q) {
        int c[3]{i, j, k};
        if (q == 0 || q == 3) --c[u];
        if (q < 2) --c[v];
        four[q] = point[index(c[0], c[1], c[2])];
      }
      if (inside == mirrored) std::swap(four[1], four[3]);
      for (const int q : {0, 1, 2, 0, 2, 3}) out.triangles.push_back(four[q]);
    }
  return out;
}
}  // namespace rengine::lsg::living
