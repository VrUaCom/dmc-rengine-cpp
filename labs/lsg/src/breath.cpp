#include "rengine/lsg/breath.hpp"
#include "living_places.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <string>

namespace rengine::lsg::living {
namespace {
constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kRise = 13, kBulge = 14;                           // mm in a full breath: breastbone, middle of the belly
constexpr float kAxis = -80;                                       // the line the belly swells from
constexpr float kDome = 27000, kBelly = 125;                       // mm2 of the dome, and how far the wall of the belly is from its axis
std::size_t z(int i) { return static_cast<std::size_t>(i); }
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float norm(Vec a) { return std::sqrt(dot(a, a)); }
float smooth(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
Vec applied(const Pose& p, Vec v) { return Vec{dot(p.row[0], v), dot(p.row[1], v), dot(p.row[2], v)} + p.move; }
// The middle of every solid cell of a bone.
template <class Use> void inside(const Bone& b, Use use) {
  for (int i = 0; i < b.size[0]; ++i) for (int j = 0; j < b.size[1]; ++j) for (int k = 0; k < b.size[2]; ++k) {
    const Vec q = b.corner + Vec{static_cast<float>(i), static_cast<float>(j), static_cast<float>(k)} * b.cell;
    const Vec p = b.middle + b.axes[0] * q.x + b.axes[1] * q.y + b.axes[2] * q.z;
    if (b.distance(p) < 0) use(p);
  }
}
}  // namespace

// How far out the wall of the belly comes at a height and at an angle from the front, 0..1.
float Breath::swell(float height, float angle) const {
  const float whole = top_ - low_;
  return smooth((height - low_) / (.44f * whole)) * smooth((top_ - height) / (.34f * whole)) * smooth((2.1f - std::abs(angle)) / 1.5f);
}

Pose Breath::pose(const Mover& m, float depth) noexcept {
  const float c = std::cos(m.angle * depth), s = std::sin(m.angle * depth);
  const auto turn = [&](Vec v) { return v * c + cross(m.axis, v) * s + m.axis * (dot(m.axis, v) * (1 - c)); };
  const Vec x = turn({1, 0, 0}), y = turn({0, 1, 0}), w = turn({0, 0, 1});
  Pose p; p.row = {{{x.x, y.x, w.x}, {x.y, y.y, w.y}, {x.z, y.z, w.z}}};
  p.move = m.pivot + m.move * depth - turn(m.pivot);
  return p;
}

Breath::Breath(const Body& body, BreathGenes genes) : bone_count_(body.bones.size()) {
  const auto number = [](const std::string& name, const char* kind) { return name.starts_with(kind) ? std::atoi(name.c_str() + std::string(kind).size()) : -1; };
  const auto find = [&](const std::string& name) { for (std::size_t i = 0; i < body.bones.size(); ++i) if (body.bones[i].name == name) return static_cast<int>(i); return -1; };
  const auto add = [&](int bone, const Mover& m) { bones_.push_back(body.bones[z(bone)]); movers_.push_back(m); movers_.back().bone = bone; moving_.push_back(bone); };
  const Vec up{0, 1, 0};
  // The ribs.
  std::array<std::array<Mover, 12>, 2> rib{};
  std::array<std::array<Vec, 12>, 2> front{};
  std::array<int, 12> seen{};
  for (std::size_t i = 0; i < body.bones.size(); ++i) {
    const Bone& b = body.bones[i];
    const int k = number(b.name, "rib");
    if (k < 0 || k > 11) continue;
    const int side = b.name.back() == 'L' ? 0 : 1;
    const float out = side ? -1.f : 1.f;
    Vec head{1e9f, 0, 0}, end{};
    float close = 1e9f, far = 0;
    inside(b, [&](Vec p) { if (std::abs(p.x) < std::abs(head.x)) head = p; });
    const int gristle = find("cost" + std::to_string(k) + (side ? "R" : "L"));
    inside(b, [&](Vec p) {
      if (gristle >= 0) { if (const float d = body.bones[z(gristle)].distance(p); d < close) { close = d; end = p; } }
      else if (const float d = p.z - .6f * p.y; far == 0 || d > far) { far = d; end = p; }
    });
    // The neck of the rib points outwards and back, the more so the lower the rib.
    const float turn = std::lerp(28.f, 48.f, static_cast<float>(k) / 11) * kPi / 180;
    Mover m{static_cast<int>(i), head, {-std::cos(turn), 0, out * std::sin(turn)}, {}, 0};
    if (side) m.axis.x = -std::cos(turn);
    const float lever = cross(m.axis, end - head).y;
    constexpr std::array<float, 12> share{1, 1, 1, 1, 1, 1, 1, .95f, .85f, .7f, .4f, .3f};
    m.angle = std::min(.16f, genes.chest * kRise * share[z(k)] / std::max(30.f, lever));
    rib[z(side)][z(k)] = m; front[z(side)][z(k)] = end; seen[z(k)] |= 1 << side;
    add(static_cast<int>(i), m);
  }
  const auto gone = [&](int side, int k) { return applied(pose(rib[z(side)][z(k)], 1), front[z(side)][z(k)]) - front[z(side)][z(k)]; };
  // The breastbone rides on the ends of the first six pairs: up and forwards, and a little steeper.
  Mover chest{};
  if (const int s = find("stern"); s >= 0) {
    Vec sum{}, mid{}; float n = 0, a = 0, q = 0;
    for (int k = 0; k < 6; ++k) if (seen[z(k)] == 3) for (int side : {0, 1}) { sum = sum + gone(side, k); mid = mid + front[z(side)][z(k)]; ++n; }
    if (n > 0) {
      sum = sum * (1 / n); mid = mid * (1 / n);
      for (int k = 0; k < 6; ++k) if (seen[z(k)] == 3) for (int side : {0, 1}) { const float y = front[z(side)][z(k)].y - mid.y; a += y * (gone(side, k).z - sum.z); q += y * y; }
      chest = {s, {0, mid.y, mid.z}, {1, 0, 0}, {0, sum.y, sum.z}, a / std::max(1.f, q)};
    }
    add(s, chest);
  }
  const auto sternum = [&](Vec p) { return applied(pose(chest, 1), p); };
  // What hangs between two moving ends: turned from one line into the other.
  const auto between = [&](int bone, Vec a, Vec b, Vec c, Vec d) {
    const Vec u = (b - a) * (1 / std::max(1.f, norm(b - a))), v = (d - c) * (1 / std::max(1.f, norm(d - c))), w = cross(u, v);
    const float s = norm(w), l = .5f;
    add(bone, {bone, a + (b - a) * l, s > 1e-6f ? w * (1 / s) : up, c + (d - c) * l - (a + (b - a) * l), std::asin(std::min(1.f, s))});
  };
  for (std::size_t i = 0; i < body.bones.size(); ++i) {
    const Bone& b = body.bones[i];
    const int side = b.name.empty() || b.name.back() == 'L' ? 0 : 1;
    if (const int k = number(b.name, "cost"); k >= 0 && k < 12 && seen[z(k)] == 3) {
      Vec mid{1e9f, 0, 0};
      inside(b, [&](Vec p) { if (std::abs(p.x) < std::abs(mid.x)) mid = p; });
      const Vec end = front[z(side)][z(k)];
      between(static_cast<int>(i), end, mid, end + gone(side, k), sternum(mid));
    } else if (b.name == "clL" || b.name == "clR") {
      Vec mid{1e9f, 0, 0}, far{};
      inside(b, [&](Vec p) { if (std::abs(p.x) < std::abs(mid.x)) mid = p; if (std::abs(p.x) > std::abs(far.x)) far = p; });
      // The outer end hangs in the shoulder and stays, so the bone turns about it.
      const Vec there = sternum(mid), u = mid - far, v = there - far, w = cross(u, v);
      const float s = norm(w) / std::max(1.f, norm(u) * norm(v));
      add(static_cast<int>(i), {static_cast<int>(i), far, norm(w) > 1e-3f ? w * (1 / norm(w)) : up, {}, std::asin(std::min(1.f, s))});
    } else if ((b.segment == "trunk" && b.name.starts_with("sp")) || b.name.starts_with("sc") || b.name.starts_with("ilium") || b.name == "sac") {
      add(static_cast<int>(i), {}); moving_.pop_back(); moving_.push_back(-1);   // it stays, and holds what lies on it
    }
  }
  // The closed walls between the ribs keep muscles out of the chest: each goes as its ribs do on the whole.
  for (std::size_t i = 0; i < body.bones.size(); ++i) {
    const Bone& b = body.bones[i];
    if (b.segment != "wall") continue;
    // Behind, where the ribs are held by the spine, it stays.
    Mover m{static_cast<int>(i), {0, b.middle.y + 30, -118}, {-1, 0, 0}, {}, 0}; float n = 0;
    for (int k = 0; k < 10; ++k) if (seen[z(k)] == 3 && std::abs(.5f * (front[0][z(k)].y + rib[0][z(k)].pivot.y) - b.middle.y) < 60) { m.angle += gone(0, k).y / std::max(40.f, front[0][z(k)].z + 118); ++n; }
    if (n > 0) m.angle /= n;
    walls_.push_back(m);
  }
  // Where the soft wall of the belly and the dome are, on this body.
  float hips = 1, ribs = 1;
  if (const int i = find("iliumL"); i >= 0) { low_ = body.bones[z(i)].middle.y - 10; hips = std::abs(body.bones[z(i)].middle.x) / 82; }
  if (const int i = find("cost6L"); i >= 0) top_ = body.bones[z(i)].middle.y + 28;
  if (const int i = find("cost4L"); i >= 0) crown_ = body.bones[z(i)].middle.y;
  if (const int i = find("rib9L"); i >= 0) { foot_ = body.bones[z(i)].middle.y - 1; ribs = std::abs(body.bones[z(i)].middle.x) / 71; }
  // The belly takes what the dome of the diaphragm pushes away.
  belly_ = genes.belly * kBulge;
  double pushed = 0;
  for (float y = low_; y < top_; y += 5) for (float a = -2.1f; a < 2.1f; a += .05f) pushed += static_cast<double>(belly_ * swell(y, a) * 5 * .05f * kBelly * .5f * (hips + ribs));
  dome_ = static_cast<float>(pushed) / (kDome * ribs * ribs);

  for (const auto& m : body.muscles) {
    const std::string name = m.name;
    const bool dome = name.starts_with("diaphragm");
    pulls_.push_back(dome || name.starts_with("intercostal outer") ? 1 : 0);
    auto& p = points_.emplace_back(m.path.size());
    for (std::size_t i = 0; i < m.path.size(); ++i) {
      const int j = m.path[i].joint;
      // The spine, the chest, the blades and collars breathe along; arms, legs, head and hands do not.
      if (j == 0 || (j >= kSpine && j < kHead) || (j >= 72 && j < 76)) p[i] = shift(m.path[i].rest, dome && i > 0);   // the edge of the dome holds on to the ribs
      // The vault flattens, but it does not turn inside out below its own edge.
      if (dome && i > 0 && norm(m.dome) > 0) p[i].y = std::max(p[i].y, std::min(0.f, m.path[0].rest.y + p[0].y - m.path[i].rest.y));
    }
  }
}

Vec Breath::shift(Vec p) const { return shift(p, false); }
Vec Breath::shift(Vec p, bool dome) const {
  // From the bones around, the nearest first.
  Vec sum{}; float all = 0, close = 1e9f;
  for (std::size_t i = 0; i < bones_.size(); ++i) {
    const float d = std::max(0.f, bones_[i].distance(p));
    if (d > 110) continue;
    close = std::min(close, d);
    const float w = 1 / ((d * d + 36) * (d * d + 36));
    all += w;
    if (moving_[i] >= 0) sum = sum + (applied(pose(movers_[i], 1), p) - p) * w;
  }
  const float hold = all > 0 ? smooth((105 - close) / 75) : 0;
  Vec out = all > 0 ? sum * (hold / all) : Vec{};
  // Under the ribs the wall is soft.
  const float angle = std::atan2(p.x, p.z - kAxis), wide = std::hypot(p.x, p.z - kAxis);
  if (wide > 1) {
    const float s = belly_ * swell(p.y, angle) * smooth(wide / 70);
    out = out + Vec{p.x / wide, 0, (p.z - kAxis) / wide} * s;
  }
  if (dome) out.y = std::lerp(out.y, -dome_, smooth((p.y - foot_) / (crown_ - foot_)));
  return out;
}

std::vector<Vec> Breath::reach(std::span<const float> skin, std::span<const std::uint8_t> index, std::span<const float> weight) const {
  std::vector<Vec> out(skin.size() / 3);
  for (std::size_t v = 0; v < out.size(); ++v) {
    const Vec p{skin[3 * v], skin[3 * v + 1], skin[3 * v + 2]};
    float trunk = 0;
    for (std::size_t k = 4 * v; k < 4 * v + 4; ++k) { const int j = index[k]; if (j == 0 || (j >= kSpine && j < kHead) || (j >= 72 && j < 76)) trunk += weight[k]; }
    if (trunk > .01f) out[v] = shift(p, false) * trunk;
  }
  return out;
}

Give Breath::at(float depth) const {
  Give g;
  g.bones.resize(bone_count_);
  for (std::size_t i = 0; i < movers_.size(); ++i) if (moving_[i] >= 0) g.bones[z(moving_[i])] = pose(movers_[i], depth);
  for (const auto& m : walls_) g.bones[z(m.bone)] = pose(m, depth);
  g.points = points_;
  for (auto& p : g.points) for (Vec& v : p) v = v * depth;
  return g;
}

std::vector<float> Breath::tension(float depth, float effort) const {
  std::vector<float> out(pulls_.size(), .5f);
  for (std::size_t m = 0; m < out.size(); ++m) if (pulls_[m]) out[m] = std::clamp(.35f + .5f * effort * std::clamp(.4f + depth, 0.f, 1.f), 0.f, 1.f);
  return out;
}

float breath_curve(float phase) noexcept {
  const float t = phase / (2 * kPi) - std::floor(phase / (2 * kPi));
  return t < .4f ? .5f - .5f * std::cos(kPi * t / .4f) : .5f + .5f * std::cos(kPi * std::pow((t - .4f) / .6f, .75f));
}
}  // namespace rengine::lsg::living
