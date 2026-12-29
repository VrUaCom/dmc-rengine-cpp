#include "rengine/lsg/balance.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace rengine::lsg::living {
namespace {
std::size_t z(int i) { return static_cast<std::size_t>(i); }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
}  // namespace

// Lines along x through the skin: between going in and coming out lies the body. Each sample belongs to the joint of the nearest bone.
Weights weigh(const Solver& solver, std::span<const float> skin, std::span<const int> triangles, float step) {
  Weights out;
  std::array<std::array<double, 3>, kRigJoints> sum{};
  std::array<double, kRigJoints> mass{};
  const auto& body = solver.body();
  float low[2]{1e9f, 1e9f}, high[2]{-1e9f, -1e9f};
  for (std::size_t i = 0; i < skin.size(); i += 3) for (std::size_t k = 0; k < 2; ++k) { low[k] = std::min(low[k], skin[i + 1 + k]); high[k] = std::max(high[k], skin[i + 1 + k]); }
  // Not on round numbers, so that no line goes through a corner of the skin.
  low[0] += .4137f * step; low[1] += .3719f * step;
  const int rows = static_cast<int>((high[0] - low[0]) / step) + 1, columns = static_cast<int>((high[1] - low[1]) / step) + 1;
  std::vector<std::vector<std::pair<float, int>>> lines(z(rows * columns));
  for (std::size_t t = 0; t < triangles.size(); t += 3) {
    std::array<Vec, 3> p;
    for (std::size_t k = 0; k < 3; ++k) { const std::size_t v = 3 * z(triangles[t + k]); p[k] = {skin[v], skin[v + 1], skin[v + 2]}; }
    const auto first = [&](float v, float from) { return std::max(0, static_cast<int>(std::ceil((v - from) / step))); };
    const auto [down, up] = std::minmax({p[0].y, p[1].y, p[2].y});
    const auto [back, front] = std::minmax({p[0].z, p[1].z, p[2].z});
    for (int r = first(down, low[0]); r < rows && low[0] + step * static_cast<float>(r) <= up; ++r)
      for (int c = first(back, low[1]); c < columns && low[1] + step * static_cast<float>(c) <= front; ++c) {
        const float y = low[0] + step * static_cast<float>(r), w = low[1] + step * static_cast<float>(c);
        std::array<float, 3> area;
        for (std::size_t k = 0; k < 3; ++k) { const Vec &a = p[(k + 1) % 3], &b = p[(k + 2) % 3]; area[k] = (a.y - y) * (b.z - w) - (a.z - w) * (b.y - y); }
        const bool one = area[0] > 0 && area[1] > 0 && area[2] > 0, other = area[0] < 0 && area[1] < 0 && area[2] < 0;
        if (one || other) lines[z(r * columns + c)].emplace_back((area[0] * p[0].x + area[1] * p[1].x + area[2] * p[2].x) / (area[0] + area[1] + area[2]), one ? 1 : -1);
      }
  }
  const float litres = step * step * step * 1e-6f;
  for (int r = 0; r < rows; ++r) for (int c = 0; c < columns; ++c) {
    auto& line = lines[z(r * columns + c)];
    std::ranges::sort(line);
    int depth = 0;
    for (std::size_t i = 0; i + 1 < line.size(); ++i) {
      depth += line[i].second;
      if (depth == 0) continue;                                      // outside; which way round the skin is wound does not matter
      for (float x = std::ceil(line[i].first / step - .5f) * step + .5f * step; x < line[i + 1].first; x += step) {
        const Vec p{x, low[0] + step * static_cast<float>(r), low[1] + step * static_cast<float>(c)};
        float near = 1e9f; int bone = 0;
        for (int b = 0; b < static_cast<int>(body.bones.size()); ++b) {
          const Bone& one = body.bones[z(b)];
          const Vec d{p.x - one.middle.x, p.y - one.middle.y, p.z - one.middle.z};
          float away = 0;                                            // to the box of the bone: most are too far to be asked
          for (std::size_t a = 0; a < 3; ++a) {
            const float at = dot(d, one.axes[a]), from = a == 0 ? one.corner.x : a == 1 ? one.corner.y : one.corner.z, to = from + one.cell * static_cast<float>(one.size[a] - 1);
            const float over = std::max({0.f, from - at, at - to});
            away += over * over;
          }
          if (away >= near * near && near > 0) continue;
          if (const float now = solver.bone_distance(b, p); now < near) { near = now; bone = b; }
        }
        float density = kRestDensity;
        if (near < 0) density = kBoneDensity;
        else for (int m = 0; m < static_cast<int>(body.muscles.size()); ++m) if (solver.muscle_distance(m, p) < 0) { density = kMuscleDensity; break; }
        int joint = body.bones[z(bone)].joint;                       // what no rig moves goes with the bone it hangs on
        if (joint == kKneecapLeft || joint == kKneecapRight) joint = joint == kKneecapLeft ? 2 : 7;
        else if (joint >= kRigJoints) joint = 23;                     // shoulder blades and collar bones ride on the chest
        const double w = density * litres;
        mass[z(joint)] += w; sum[z(joint)][0] += w * p.x; sum[z(joint)][1] += w * p.y; sum[z(joint)][2] += w * p.z;
      }
    }
  }
  double whole = 0;
  for (std::size_t j = 0; j < mass.size(); ++j) {
    out.mass[j] = static_cast<float>(mass[j]); whole += mass[j];
    if (mass[j] > 0) out.centre[j] = {static_cast<float>(sum[j][0] / mass[j]), static_cast<float>(sum[j][1] / mass[j]), static_cast<float>(sum[j][2] / mass[j])};
  }
  out.whole = static_cast<float>(whole);
  return out;
}

Vec centre_of_mass(const Weights& weights, std::span<const Pose> joints) {
  Vec sum;
  for (std::size_t j = 0; j < weights.mass.size(); ++j) {
    const Pose p = j < joints.size() ? joints[j] : Pose{};
    const float share = weights.mass[j] / weights.whole;
    sum.x += share * (dot(p.row[0], weights.centre[j]) + p.move.x); sum.y += share * (dot(p.row[1], weights.centre[j]) + p.move.y); sum.z += share * (dot(p.row[2], weights.centre[j]) + p.move.z);
  }
  return sum;
}
}  // namespace rengine::lsg::living
