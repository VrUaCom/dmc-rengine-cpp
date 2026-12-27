#include "rengine/lsg/bone_shape.hpp"

#include "living_places.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string_view>

namespace rengine::lsg::living {
namespace {
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float t) { return {a.x * t, a.y * t, a.z * t}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float norm(Vec a) { return std::sqrt(dot(a, a)); }
Vec unit(Vec a) { return a * (1 / std::max(norm(a), 1e-6f)); }
std::size_t z(int i) { return static_cast<std::size_t>(i); }
float fade(float from, float to, float x) { x = std::clamp((x - from) / (to - from), 0.f, 1.f); return x * x * (3 - 2 * x); }
Vec flip(Vec v) { return {-v.x, v.y, v.z}; }
// Flesh and skin on either side. The two thighs meet at the middle of the body: what swells inwards stops before it.
Vec follow(const LongBone& thigh, Vec p) {
  const float side = p.x >= 0 ? 1.f : -1.f, x = std::abs(p.x);
  Vec q = thigh.apply({x, p.y, p.z});
  if (q.x < x) q.x = x + (q.x - x) * fade(0, 55, x);
  q.x *= side;
  return q;
}

// Points on the surface of a bone, one for every cell it crosses.
std::vector<Vec> surface(const Bone& b) {
  std::vector<Vec> out;
  for (int i = 1; i < b.size[0] - 1; ++i) for (int j = 1; j < b.size[1] - 1; ++j) for (int k = 1; k < b.size[2] - 1; ++k) {
    const Vec v = b.corner + Vec{static_cast<float>(i), static_cast<float>(j), static_cast<float>(k)} * b.cell;
    Vec p = b.middle + b.axes[0] * v.x + b.axes[1] * v.y + b.axes[2] * v.z, g;
    float d = b.distance(p, &g);
    if (std::abs(d) > .6f * b.cell) continue;
    for (int n = 0; n < 2; ++n) { p = p - g * d; d = b.distance(p, &g); }
    if (std::abs(d) < .1f) out.push_back(p);
  }
  return out;
}
constexpr float kFrom = .22f, kTo = .78f;                          // the part of the shaft that gives the length
}  // namespace

LongBone::LongBone(const Bone& bone, BoneGene gene) : gene_{gene} {
  gene_.length = std::clamp(gene.length, .75f, 1.3f); gene_.shaft = std::clamp(gene.shaft, .6f, 1.6f); gene_.knee = std::clamp(gene.knee, .8f, 1.3f);
  const auto points = surface(bone);
  down_ = bone.axes[0].y < 0 ? bone.axes[0] : bone.axes[0] * -1.f;
  float low = 1e9f, high = -1e9f;
  for (const Vec p : points) { const float t = dot(p - bone.middle, down_); low = std::min(low, t); high = std::max(high, t); }
  top_ = bone.middle + down_ * low; long_ = high - low;
  side_ = unit(Vec{1, 0, 0} - down_ * down_.x); front_ = cross(side_, down_);
  if (front_.z < 0) front_ = front_ * -1.f;
  // The middle of every slice. Near the hip a slice also cuts the neck, so there the axis goes straight on.
  const auto at = [&](int i) { return (static_cast<float>(i) + .5f) / kRings; };
  for (int i = 0; i < kRings; ++i) {
    float n = 0, x = 0, y = 0;
    for (float a = -60; a <= 60; a += 2) for (float b = -60; b <= 60; b += 2)
      if (bone.distance(top_ + down_ * (long_ * at(i)) + side_ * a + front_ * b) < 0) { ++n; x += a; y += b; }
    if (n > 0) { ring_[z(i)].x = x / n; ring_[z(i)].y = y / n; }
  }
  constexpr int a = 6, b = 10;
  for (int i = 0; i < a; ++i) {
    const float t = static_cast<float>(i - a) / (b - a);
    ring_[z(i)].x = std::lerp(ring_[a].x, ring_[b].x, t); ring_[z(i)].y = std::lerp(ring_[a].y, ring_[b].y, t);
  }
  // The head of the bone is a ball. The scan says where: its surface looks away from one point.
  Vec guess{}; float most = 1e9f;
  for (const Vec p : points) if (p.x < most) { most = p.x; guess = p; }
  head_ = guess + Vec{20, 0, 0}; head_radius_ = 22;
  for (int turn = 0; turn < 30; ++turn) {
    Vec pull{}; float size = 0, n = 0;
    for (const Vec p : points) {
      const Vec v = p - head_; const float d = norm(v);
      if (std::abs(d - head_radius_) > 5 || dot(v, unit(top_ + down_ * (.16f * long_) - head_)) > .35f * d) continue;
      pull = pull + v * ((d - head_radius_) / d); size += d; ++n;
    }
    if (n < 10) break;
    head_ = head_ + pull * (1.6f / n); head_radius_ = size / n;
  }
  neck_ = centre(.13f);
  // Rays from the axis to the first way out give the rings; towards the neck they stop where the shaft would end.
  constexpr int rays = 48;
  for (int i = 0; i < kRings; ++i) {
    auto& ring = ring_[z(i)];
    const Vec middle = centre(at(i));
    std::array<float, rays> r{};
    for (int j = 0; j < rays; ++j) {
      const float angle = 2 * std::numbers::pi_v<float> * static_cast<float>(j) / rays;
      const Vec way = side_ * std::cos(angle) + front_ * std::sin(angle);
      const float limit = at(i) < .2f && dot(way, head_ - middle) > 0 ? 17.f : 48.f;
      float t = 0;
      while (t < limit) { const float d = bone.distance(middle + way * t); if (d > -.05f) break; t += std::max(.1f, -.9f * d); }
      r[z(j)] = std::min(t, limit);
    }
    for (int k = 0; k <= kWaves; ++k) {
      float c = 0, s = 0;
      for (int j = 0; j < rays; ++j) { const float q = 2 * std::numbers::pi_v<float> * static_cast<float>(k * j) / rays; c += r[z(j)] * std::cos(q); s += r[z(j)] * std::sin(q); }
      const float scale = (k ? 2.f : 1.f) / rays;
      if (k == 0) ring.wave[0] = c * scale; else { ring.wave[z(2 * k - 1)] = c * scale; ring.wave[z(2 * k)] = s * scale; }
    }
  }
  // How thick the neck is, measured across it in two places.
  const Vec way = unit(neck_ - head_), up = unit(cross(way, front_)), out = cross(way, up);
  const auto across = [&](float t) {
    const Vec middle = head_ + (neck_ - head_) * t; float sum = 0;
    for (int j = 0; j < 16; ++j) {
      const float q = std::numbers::pi_v<float> * static_cast<float>(j) / 8;
      const Vec ray = up * std::cos(q) + out * std::sin(q); float r = 0;
      while (r < 22) { const float d = bone.distance(middle + ray * r); if (d > -.05f) break; r += std::max(.1f, -.9f * d); }
      sum += std::min(r, 22.f);
    }
    return sum / 16;
  };
  neck_from_ = across(.55f); neck_to_ = across(.85f);
  shift_ = down_ * (long_ * (gene_.length - 1));
}

Vec LongBone::centre(float along) const noexcept {
  const float x = std::clamp(along * kRings - .5f, 0.f, kRings - 1.001f);
  const auto i = static_cast<std::size_t>(x); const float t = x - static_cast<float>(i), w = t * t * (3 - 2 * t);
  return top_ + down_ * (long_ * along) + side_ * std::lerp(ring_[i].x, ring_[i + 1].x, w) + front_ * std::lerp(ring_[i].y, ring_[i + 1].y, w);
}
float LongBone::thick(float along) const noexcept {
  const float x = std::clamp(along * kRings - .5f, 0.f, kRings - 1.001f);
  const auto i = static_cast<std::size_t>(x);
  return std::max(6.f, std::lerp(ring_[i].wave[0], ring_[i + 1].wave[0], x - static_cast<float>(i)));
}
float LongBone::wider(float along) const noexcept {
  const float shaft = fade(.12f, .30f, along) * (1 - fade(.72f, .88f, along)), knee = fade(.76f, .92f, along) * (1 - fade(1.f, 1.15f, along));
  return 1 + (gene_.shaft - 1) * shaft + (gene_.knee - 1) * knee;
}

// Around the axis the bone swells and what lies on it is moved outwards by as much; along it the shaft gives way.
Vec LongBone::apply(Vec p) const noexcept {
  const float along = dot(p - top_, down_) / long_;
  const Vec c = centre(along), v = p - c;
  const float r = norm(v) / thick(along);
  return p + v * ((wider(along) - 1) / std::sqrt(.5f + .5f * r * r)) + shift_ * fade(kFrom, kTo, along);
}
Vec LongBone::undo(Vec q) const noexcept {
  const float seen = dot(q - top_, down_) / long_, extra = gene_.length - 1;
  float a = std::min(0.f, seen) - .1f, b = seen + .5f;            // the map only ever goes down the bone
  for (int i = 0; i < 26; ++i) { const float m = .5f * (a + b); (m + extra * fade(kFrom, kTo, m) < seen ? a : b) = m; }
  const float along = .5f * (a + b), size = thick(along), more = wider(along) - 1;
  const Vec c = centre(along), v = q - shift_ * fade(kFrom, kTo, along) - c;
  const float far = norm(v) / size;
  float r = far;                                                   // far = r (1 + more / sqrt(.5 + .5 r r))
  for (int i = 0; i < 6; ++i) {
    const float s = .5f + .5f * r * r, k = 1 / std::sqrt(s);
    r = std::max(0.f, r - (r * (1 + more * k) - far) / std::max(.2f, 1 + more * .5f * k / s));
  }
  return far > 1e-5f ? c + v * (r / far) : c;
}

LongBone::Place LongBone::place(Vec p) const noexcept {
  const float along = dot(p - top_, down_) / long_;
  const Vec v = p - centre(along);
  return {along, std::atan2(dot(v, front_), dot(v, side_)), norm(v)};
}

Bone LongBone::changed(const Bone& bone) const {
  Bone b = bone;
  Vec low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
  for (const Vec p : surface(bone)) {
    const Vec v = apply(p) - bone.middle, q{dot(v, b.axes[0]), dot(v, b.axes[1]), dot(v, b.axes[2])};
    low = {std::min(low.x, q.x), std::min(low.y, q.y), std::min(low.z, q.z)}; high = {std::max(high.x, q.x), std::max(high.y, q.y), std::max(high.z, q.z)};
  }
  const Vec half = (high - low) * .5f, m = (low + high) * .5f;
  b.middle = bone.middle + b.axes[0] * m.x + b.axes[1] * m.y + b.axes[2] * m.z;
  const auto cells = [&](float h) { return 2 * static_cast<int>(std::ceil(h / b.cell)) + 5; };
  b.size = {cells(half.x), cells(half.y), cells(half.z)};
  b.corner = Vec{static_cast<float>(b.size[0] - 1), static_cast<float>(b.size[1] - 1), static_cast<float>(b.size[2] - 1)} * (-.5f * b.cell);
  write_numbers(b, [&](Vec p) { return bone.distance(undo(p)); });
  return b;
}

float LongBone::brief(Vec p) const noexcept {
  const float along = dot(p - top_, down_) / long_, x = std::clamp(along * kRings - .5f, 0.f, kRings - 1.001f);
  const auto i = static_cast<std::size_t>(x); const float t = x - static_cast<float>(i);
  const Vec v = p - centre(along);
  const float a = std::atan2(dot(v, front_), dot(v, side_)), away = norm(v);
  float r = 0, next = 0, turn = 0;
  for (int k = 0; k <= kWaves; ++k) {
    const float c = std::cos(static_cast<float>(k) * a), s = std::sin(static_cast<float>(k) * a);
    const auto wave = [&](const Ring& ring, bool sine) { return k == 0 ? (sine ? 0.f : ring.wave[0]) : ring.wave[z(sine ? 2 * k : 2 * k - 1)]; };
    const float c0 = wave(ring_[i], false), s0 = wave(ring_[i], true), c1 = wave(ring_[i + 1], false), s1 = wave(ring_[i + 1], true);
    r += std::lerp(c0, c1, t) * c + std::lerp(s0, s1, t) * s; next += (c1 - c0) * c + (s1 - s0) * s;
    turn += static_cast<float>(k) * (std::lerp(s0, s1, t) * c - std::lerp(c0, c1, t) * s);
  }
  const float slope = next * kRings / long_, twist = turn / std::max(r, 4.f);
  const float tube = std::max((away - r) / std::sqrt(1 + slope * slope + twist * twist), (std::abs(along - .5f) - .5f) * long_);
  const Vec e = neck_ - head_;
  const float n = std::clamp(dot(p - head_, e) / dot(e, e), 0.f, 1.f);
  const float neck = norm(p - head_ - e * n) - std::lerp(neck_from_, neck_to_, fade(.55f, .85f, n)), ball = norm(p - head_) - head_radius_;
  const auto blend = [](float u, float w, float k) { const float h = std::max(k - std::abs(u - w), 0.f) / k; return std::min(u, w) - .25f * k * h * h; };
  return blend(blend(tube, neck, 9), ball, 4);
}

Body reshaped(Body body, const LongBone& thigh) {
  const auto map = [&](Vec p) { return follow(thigh, p); };
  const auto whole = [&](Vec p) { return p + (p.x >= 0 ? thigh.shift() : flip(thigh.shift())); };
  const auto under = [](int j) { return j == 2 || j == 3 || j == 7 || j == 8 || j == kToes || j == kToes + 1; };
  for (auto& b : body.bones) {
    if (b.name == "femL") b = thigh.changed(b);
    else if (b.name == "femR") {                                   // the mirror of the left one, number for number
      const auto left = std::ranges::find(body.bones, std::string_view{"femL"}, &Bone::name);
      const int joint = b.joint;
      b = *left; b.name = "femR"; b.joint = joint; b.middle = flip(b.middle);
      for (auto& a : b.axes) a = flip(a);
    }
    else if (b.joint == kKneecapLeft || b.joint == kKneecapRight) b.middle = map(b.middle);
    else if (under(b.joint)) b.middle = whole(b.middle);
  }
  const auto way = [](const Muscle& m) { float sum = 0; for (std::size_t i = 1; i < m.path.size(); ++i) sum += norm(m.path[i].rest - m.path[i - 1].rest); return sum; };
  for (auto& m : body.muscles) {
    const float before = way(m);
    for (auto& p : m.path) {
      if (under(p.joint)) p.rest = whole(p.rest);
      else if (p.joint == 1 || p.joint == 6 || p.joint == kKneecapLeft || p.joint == kKneecapRight) p.rest = map(p.rest);
    }
    m.volume *= way(m) / std::max(before, 1.f);                    // a longer muscle is as thick as before
  }
  for (auto& h : body.hinges) h.centre = map(h.centre);
  for (auto& f : body.fine) f.centre = map(f.centre);
  for (auto& s : body.soft) s.centre = map(s.centre);
  for (auto& c : body.calm) c.centre = map(c.centre);
  for (auto& d : body.depots) d.centre = map(d.centre);
  for (auto& s : body.sheets) { s.from = map(s.from); s.to = map(s.to); }
  return body;
}

std::vector<float> reshaped(std::span<const float> skin, const LongBone& thigh) {
  std::vector<float> out(skin.begin(), skin.end());
  for (std::size_t v = 0; v + 2 < out.size(); v += 3) {
    const Vec p = follow(thigh, {out[v], out[v + 1], out[v + 2]});
    out[v] = p.x; out[v + 1] = p.y; out[v + 2] = p.z;
  }
  return out;
}

// What hangs below the thigh keeps its turn and starts from the new end of the bone.
void repose(std::vector<Pose>& poses, const LongBone& thigh) {
  const auto turned = [](const Pose& p, Vec v) { return Vec{dot(p.row[0], v), dot(p.row[1], v), dot(p.row[2], v)}; };
  for (const int side : {0, 1}) {
    const Vec d = side ? flip(thigh.shift()) : thigh.shift();
    const Vec from = turned(poses[z(1 + 5 * side)], d);
    for (const int j : {2 + 5 * side, 3 + 5 * side, kToes + side, kKneecapLeft + side}) if (z(j) < poses.size()) poses[z(j)].move = poses[z(j)].move + from - turned(poses[z(j)], d);
  }
}

std::vector<Grip> grips(const Body& body) {
  std::vector<Grip> out;
  for (std::size_t m = 0; m < body.muscles.size(); ++m) for (const bool end : {false, true}) {
    const Point& p = end ? body.muscles[m].path.back() : body.muscles[m].path.front();
    Grip g{static_cast<int>(m), end, -1, 1e9f, p.rest};
    for (std::size_t b = 0; b < body.bones.size(); ++b) {
      if (body.bones[b].joint != p.joint || body.bones[b].segment == "wall") continue;
      if (const float d = std::abs(body.bones[b].distance(p.rest)); d < g.above) { g.above = d; g.bone = static_cast<int>(b); }
    }
    if (g.bone >= 0) out.push_back(g);
  }
  return out;
}
}  // namespace rengine::lsg::living
