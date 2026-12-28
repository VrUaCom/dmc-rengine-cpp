#include "rengine/lsg/joint_skin.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <queue>
#include <stdexcept>
#include <utility>

namespace rengine::lsg::living {
namespace {
constexpr float kPi = std::numbers::pi_v<float>, kPressed = .95f;    // the least share of its rest thickness
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float norm(Vec a) { return std::sqrt(dot(a, a)); }
std::size_t z(int i) { return static_cast<std::size_t>(i); }
Vec at(std::span<const float> a, int i) { return {a[z(3 * i)], a[z(3 * i + 1)], a[z(3 * i + 2)]}; }
Vec turned(const Pose& p, Vec v) { return {dot(p.row[0], v), dot(p.row[1], v), dot(p.row[2], v)}; }
Vec back(const Pose& p, Vec v) { return p.row[0] * v.x + p.row[1] * v.y + p.row[2] * v.z; }
float smooth(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
float ramp(float x) { x = std::clamp(x, 0.f, 1.f); return .8f * x + .2f * smooth(x); }       // never steeper than 1.1
}  // namespace

Turn::Turn(const Hinge& hinge, const Pose& above, const Pose& below) : hinge_(hinge) {
  // Columns of the turn of `below` seen from `above`.
  const Vec x = back(above, turned(below, {1, 0, 0})), y = back(above, turned(below, {0, 1, 0})), w = back(above, turned(below, {0, 0, 1}));
  angle_ = std::acos(std::clamp(.5f * (x.x + y.y + w.z - 1), -1.f, 1.f));
  const Vec raw{y.z - w.y, w.x - x.z, x.y - y.x};
  axis_ = norm(raw) > 1e-5f ? raw * (1 / norm(raw)) : Vec{1, 0, 0};
  down_ = hinge.along - axis_ * dot(hinge.along, axis_);
  level_ = norm(down_);                                          // 0 when the limb only twists about itself
  down_ = level_ > 1e-3f ? down_ * (1 / level_) : Vec{0, -1, 0};
  toward_ = cross(axis_, down_);
  // Inside the bend the skin is squeezed over this range of angles; what still meets is pressed flat by contact().
  // The range is wider than the angle itself, or the skin would turn over through itself in the crease.
  const float half = .5f * std::max(kPi / 3.6f, 1.15f * angle_), middle = std::min(1.4f, kPi - .1f - half);
  from_ = middle - half; to_ = middle + half;
  const Vec there = turned(below, hinge.centre) + below.move, here = turned(above, hinge.centre) + above.move;
  shift_ = back(above, there - here);
}

float Turn::share(Vec rest) const noexcept {
  const Vec v = rest - hinge_.centre;
  const float along = dot(v, hinge_.along) / hinge_.reach, linear = smooth(.5f + .5f * along);
  const float a = std::atan2(dot(v, toward_), dot(v, down_));
  const float turn = a >= 0 ? 1 - ramp((a - from_) / (to_ - from_)) : 1 - ramp((-a - .5f) / 2.1f);
  // Far from the joint everything is rigid; a plain twist runs along the limb.
  float s = std::lerp(linear, turn, smooth((level_ - .2f) / .5f));
  s = std::lerp(s, 1.f, smooth((along - .45f) / .5f));
  return std::lerp(s, 0.f, smooth((-along - .45f) / .5f));
}

Vec Turn::place(const Pose& above, Vec rest, float share) const noexcept {
  const float a = angle_ * share, c = std::cos(a), s = std::sin(a);
  Vec v = rest - hinge_.centre;
  // Outside the bend skin and flesh are stretched, and what is stretched gets thinner.
  const Vec flat = v - axis_ * dot(v, axis_);
  const float turn = std::atan2(dot(v, toward_), dot(v, down_)), at = std::clamp((-turn - .3f) / 2.5f, 0.f, 1.f);
  v = v - flat * (.13f * std::min(angle_, 2.f) * std::pow(4 * at * (1 - at), 1.5f) * smooth(1.6f - norm(flat) / hinge_.reach) * level_);
  // Inside the bend it is squeezed along the skin, and as it keeps its volume it comes out: the crease stays shallow.
  const float in = std::clamp((turn - from_ * .5f) / (to_ - from_ * .5f + .3f), 0.f, 1.f);
  v = v + flat * (.15f * smooth((angle_ - .5f) / 1.2f) * smooth(4 * in * (1 - in)) * smooth(1.6f - norm(flat) / hinge_.reach) * level_);
  v = v * c + cross(axis_, v) * s + axis_ * (dot(axis_, v) * (1 - c));
  return turned(above, hinge_.centre + v + shift_ * share) + above.move;
}

JointSkin::JointSkin(std::span<const float> rest, std::span<const int> tri, std::span<const std::uint8_t> index, std::span<const float> weight,
                     std::vector<Hinge> hinges, std::span<const Limb> limbs)
    : rest_(rest.begin(), rest.end()), weight_(weight.begin(), weight.end()), index_(index.begin(), index.end()), hinges_(std::move(hinges)) {
  const int n = static_cast<int>(rest.size() / 3);
  if (index.size() != z(4 * n) || weight.size() != z(4 * n) || limbs.size() != hinges_.size()) throw std::invalid_argument("joint skin: sizes differ");
  for (const int i : tri) if (i < 0 || i >= n) throw std::invalid_argument("joint skin: wrong triangle");
  // Way along the skin from the midline: both legs start there with nothing, so the skin between them stays whole.
  std::vector<std::vector<int>> next(z(n));
  for (std::size_t t = 0; t + 2 < tri.size(); t += 3)
    for (std::size_t k = 0; k < 3; ++k) { next[z(tri[t + k])].push_back(tri[t + (k + 1) % 3]); next[z(tri[t + (k + 1) % 3])].push_back(tri[t + k]); }
  std::vector<float> way(z(n), 1e9f);
  std::priority_queue<std::pair<float, int>, std::vector<std::pair<float, int>>, std::greater<>> open;
  for (int v = 0; v < n; ++v) if (std::abs(at(rest, v).x) < 1) { way[z(v)] = 0; open.push({0, v}); }
  while (!open.empty()) {
    const auto [d, v] = open.top(); open.pop();
    if (d > way[z(v)] || d > 200) continue;
    for (const int o : next[z(v)]) if (const float q = d + norm(at(rest, v) - at(rest, o)); q < way[z(o)]) { way[z(o)] = q; open.push({q, o}); }
  }
  next_.resize(z(n));
  for (int v = 0; v < n; ++v) { auto& own = next[z(v)]; std::ranges::sort(own); own.erase(std::ranges::unique(own).begin(), own.end()); next_[z(v)] = std::move(own); }
  near_.resize(hinges_.size()); below_.resize(hinges_.size());
  for (std::size_t h = 0; h < hinges_.size(); ++h) {
    std::vector<char> other(256);
    below_[h].assign(256, 0);
    for (const int j : limbs[h].joints) below_[h][z(j)] = 1;
    for (const int j : limbs[h].others) other[z(j)] = 1;
    for (int v = 0; v < n; ++v) {
      const Vec d = at(rest, v) - hinges_[h].centre;
      const float along = dot(d, hinges_[h].along), wide = norm(d - hinges_[h].along * along);
      if (std::abs(along) >= hinges_[h].reach || wide > 2.2f * hinges_[h].reach) continue;
      bool mine = limbs[h].middle;
      for (int k = 4 * v; k < 4 * v + 4; ++k) mine = mine || (weight[z(k)] > 0 && (index[z(k)] == hinges_[h].above || index[z(k)] == hinges_[h].below));
      for (int k = 4 * v; k < 4 * v + 4; ++k) mine = mine && !(weight[z(k)] > 0 && other[index[z(k)]]);
      // The other half of the body belongs to the twin of this hinge.
      if (!mine || (limbs[h].middle && at(rest, v).x * hinges_[h].centre.x <= 0)) continue;
      float part = limbs[h].middle ? smooth(way[z(v)] / 175) : 1.f;
      if (limbs[h].rooted) {
        float own = 0;
        for (int k = 4 * v; k < 4 * v + 4; ++k) if (below_[h][index[z(k)]]) own += weight[z(k)];
        part = smooth(own / .4f);
      }
      near_[h].push_back({v, smooth((1 - std::abs(along) / hinges_[h].reach) / .2f), part});
    }
  }
}

void JointSkin::flesh(std::span<const Bone> bones, int above, int below) {
  for (std::size_t h = 0; h < hinges_.size(); ++h) {
    if (hinges_[h].above != above || hinges_[h].below != below) continue;
    Held held;
    for (const auto& b : bones) if (b.joint == above || b.joint == below) held.bones.push_back(b);
    for (const auto& [v, inside, part] : near_[h]) {
      float gap = 1e9f;
      for (const auto& b : held.bones) gap = std::min(gap, b.distance(at(rest_, v)));
      if (gap > 3 && gap < 70) held.points.push_back({v, kPressed * gap, smooth(inside * part * 2)});
    }
    held_.push_back(std::move(held));
  }
}

// Flesh keeps its volume: a fold may press it, but not to nothing, and the skin does not come down on the bone.
void JointSkin::hold(std::span<const Pose> poses, std::span<float> skin) const {
  std::vector<Vec> push, even;
  for (const auto& held : held_) {
    push.assign(rest_.size() / 3, {}); even = push;
    for (int round = 0; round < 3; ++round) {
      bool any = false;
      for (const auto& [v, least, share] : held.points) {
        float gap = 1e9f; Vec out{};
        for (const auto& b : held.bones) {
          Vec way{}; const Pose& p = poses[z(b.joint)];
          if (const float d = b.distance(back(p, at(skin, v) - p.move), &way); d < gap) { gap = d; out = turned(p, way); }
        }
        push[z(v)] = gap < least ? out * ((least - gap) * share) : Vec{};
        any = any || gap < least - .5f;
      }
      if (!any) break;
      for (const auto& q : held.points) {
        Vec sum{};
        for (const int o : next_[z(q.vertex)]) sum = sum + push[z(o)];
        even[z(q.vertex)] = push[z(q.vertex)] * .5f + sum * (.5f / static_cast<float>(std::max<std::size_t>(1, next_[z(q.vertex)].size())));
      }
      for (const auto& q : held.points) { const Vec p = at(skin, q.vertex) + even[z(q.vertex)]; const auto i = z(3 * q.vertex); skin[i] = p.x; skin[i + 1] = p.y; skin[i + 2] = p.z; }
    }
  }
}

void JointSkin::pose(std::span<const Pose> poses, std::span<float> skin, std::span<const Vec> reach, float depth) const {
  if (!reach.empty() && 3 * reach.size() != rest_.size()) throw std::invalid_argument("joint skin: reach differs");
  const auto home = [&](int v) { return reach.empty() ? at(rest_, v) : at(rest_, v) + reach[z(v)] * depth; };
  const auto put = [&](int v, Vec p) { skin[z(3 * v)] = p.x; skin[z(3 * v + 1)] = p.y; skin[z(3 * v + 2)] = p.z; };
  const auto mix = [&](int v, const std::vector<char>* without) {
    Pose p; p.row = {}; float sum = 0;
    for (int k = 4 * v; k < 4 * v + 4; ++k) {
      const float w = weight_[z(k)];
      if (!(w > 0) || (without && (*without)[index_[z(k)]])) continue;
      const auto& q = poses[index_[z(k)]];
      for (std::size_t r = 0; r < 3; ++r) p.row[r] = p.row[r] + q.row[r] * w;
      p.move = p.move + q.move * w; sum += w;
    }
    return std::pair{p, sum};
  };
  for (int v = 0; v < static_cast<int>(rest_.size() / 3); ++v) { const Pose p = mix(v, nullptr).first; put(v, turned(p, home(v)) + p.move); }
  for (std::size_t h = 0; h < hinges_.size(); ++h) {
    const Pose& above = poses[z(hinges_[h].above)];
    const Turn turn(hinges_[h], above, poses[z(hinges_[h].below)]);
    for (const auto& [v, inside, part] : near_[h]) {
      const Vec p = home(v);
      const float s = turn.share(p) * part;
      Vec q = turn.place(above, p, s);
      // What bends above the hinge, such as the spine, goes on in what stays with it.
      if (auto [upper, sum] = mix(v, &below_[h]); sum > 0) q = q + (turned(upper, p) * (1 / sum) + upper.move * (1 / sum) - turned(above, p) - above.move) * (1 - s);
      put(v, at(skin, v) * (1 - inside) + q * inside);
    }
  }
  hold(poses, skin);
}
}  // namespace rengine::lsg::living
