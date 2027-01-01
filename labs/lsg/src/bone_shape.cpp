#include "rengine/lsg/bone_shape.hpp"

#include "living_places.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <string>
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
Vec follow(const Segment& thigh, Vec p) {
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
template <class Map> Bone remade(const Bone& bone, const Map& map) { return living::remade(bone, [&](Vec p) { return map.apply(p); }, [&](Vec p) { return map.undo(p); }); }
}  // namespace

Bone remade(const Bone& bone, const std::function<Vec(Vec)>& apply, const std::function<Vec(Vec)>& undo) {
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

LongBone::LongBone(const Bone& bone, BoneGene gene) : gene_{gene} {
  gene_.length = std::clamp(gene.length, .7f, 1.4f); gene_.shaft = std::clamp(gene.shaft, .6f, 1.6f); gene_.knee = std::clamp(gene.knee, .8f, 1.3f);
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
  const bool thigh = bone.role.part == Part::femur;
  constexpr int a = 6, b = 10;
  for (int i = 0; thigh && i < a; ++i) {
    const float t = static_cast<float>(i - a) / (b - a);
    ring_[z(i)].x = std::lerp(ring_[a].x, ring_[b].x, t); ring_[z(i)].y = std::lerp(ring_[a].y, ring_[b].y, t);
  }
  // The head of the bone is a ball. The scan says where: its surface looks away from one point.
  if (thigh) {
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
  }
  // Rays from the axis to the first way out give the rings; towards the neck they stop where the shaft would end.
  constexpr int rays = 48;
  for (int i = 0; i < kRings; ++i) {
    auto& ring = ring_[z(i)];
    const Vec middle = centre(at(i));
    std::array<float, rays> r{};
    for (int j = 0; j < rays; ++j) {
      const float angle = 2 * std::numbers::pi_v<float> * static_cast<float>(j) / rays;
      const Vec way = side_ * std::cos(angle) + front_ * std::sin(angle);
      const float limit = thigh && at(i) < .2f && dot(way, head_ - middle) > 0 ? 17.f : 48.f;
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
  shift_ = down_ * (long_ * (gene_.length - 1));
  if (!thigh) return;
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

Bone LongBone::changed(const Bone& bone) const { return remade(bone, *this); }
Bone Segment::changed(const Bone& bone) const { return remade(bone, *this); }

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

Segment::Segment(const Bone& bone, const Bone* beside, BoneGene gene) : main_{bone, gene} {
  if (beside) beside_.emplace(*beside, BoneGene{1, gene.shaft, 1});
}

namespace {
constexpr float kSpineFront = -85, kChestLow = 1030, kChestHigh = 1150, kNeckLow = 1430, kNeckHigh = 1510;
struct Stretch { float from, to; };
constexpr Stretch kLoin{1000, 1145}, kRibs{1145, 1435}, kNeck{1435, 1550}, kHips{840, 1006};
// Between the middles of the vertebrae.
constexpr std::array<float, 25> kCut{1006, 1034, 1061, 1088, 1114, 1143, 1170, 1196, 1223, 1250, 1277, 1305, 1335, 1363, 1389, 1414, 1437, 1458, 1478, 1497, 1516, 1534, 1554, 1574, 1588};
// 0 before the part and its whole length after it; even in between, with soft ends.
float along(const Stretch& p, float y) {
  constexpr float soft = .15f;
  const float t = std::clamp((y - p.from) / (p.to - p.from), 0.f, 1.f), top = 1 / (1 - soft);
  const float way = t < soft ? .5f * top * t * t / soft : t > 1 - soft ? 1 - .5f * top * (1 - t) * (1 - t) / soft : top * (t - .5f * soft);
  return way * (p.to - p.from);
}
// Away from the middle: nothing on it, all of it further out. k: how much wider; near: where that begins; at: where it is exact.
float spread(float x, float k, float near, float at) { return x + k * (at + near) / at * x * x / (x + near); }
float narrow(float q, float k, float near, float at) {
  const float c = k * (at + near) / at, b = near - q;                // (1 + c) x x + (near - q) x - near q = 0
  return (-b + std::sqrt(std::max(0.f, b * b + 4 * (1 + c) * near * q))) / (2 * (1 + c));
}
}  // namespace

Trunk::Trunk(TrunkGenes genes, const Places& at) : g_{genes}, at_{at} {
  for (float* v : {&g_.loin, &g_.chest, &g_.neck, &g_.wide, &g_.deep, &g_.hips, &g_.hip_high, &g_.hip_deep}) *v = std::clamp(*v, .7f, 1.4f);
  for (float& v : g_.taller) v = std::clamp(v, -.3f, .4f);
}
bool Trunk::usual() const noexcept { return g_.loin == 1 && g_.chest == 1 && g_.neck == 1 && g_.wide == 1 && g_.deep == 1 && g_.hips == 1 && g_.hip_high == 1 && g_.hip_deep == 1 && g_.taller == decltype(g_.taller){}; }
float Trunk::higher(float y) const noexcept {
  float to = y + (g_.loin - 1) * along(kLoin, y) + (g_.chest - 1) * along(kRibs, y) + (g_.neck - 1) * along(kNeck, y);
  if (g_.hip_high != 1) to += (g_.hip_high - 1) * (along(kHips, y) - along(kHips, at_.hip.y));   // the hips stay where the legs hold them
  for (std::size_t i = 0; i < g_.taller.size(); ++i) if (g_.taller[i] != 0) to += g_.taller[i] * along({kCut[i], kCut[i + 1]}, y);
  return to;
}
float Trunk::width(float y) const noexcept { return std::lerp(g_.hips, g_.wide, fade(kChestLow, kChestHigh, y)) - 1; }
float Trunk::depth(float y) const noexcept { return std::lerp(g_.hip_deep, g_.deep, fade(kChestLow, kChestHigh, y)) - 1; }
float Trunk::behind(float y) const noexcept { return (g_.hip_deep - 1) * (1 - fade(kChestLow, kChestHigh, y)); }
Vec Trunk::apply(Vec p) const noexcept {
  const float neck = 1 - fade(kNeckLow, kNeckHigh, p.y), front = p.z - kSpineFront;
  const float x = spread(std::abs(p.x), width(p.y) * neck, 25, 130);
  return {std::copysign(x, p.x), higher(p.y), front > 0 ? kSpineFront + spread(front, depth(p.y) * neck, 25, 100) : behind(p.y) != 0 ? kSpineFront - spread(-front, behind(p.y), 25, 100) : p.z};
}
Vec Trunk::undo(Vec q) const noexcept {
  float a = q.y - 500, b = q.y + 500;                              // the map only ever goes up
  for (int i = 0; i < 26; ++i) { const float m = .5f * (a + b); (higher(m) < q.y ? a : b) = m; }
  const float y = .5f * (a + b), neck = 1 - fade(kNeckLow, kNeckHigh, y), front = q.z - kSpineFront;
  return {std::copysign(narrow(std::abs(q.x), width(y) * neck, 25, 130), q.x), y, front > 0 ? kSpineFront + narrow(front, depth(y) * neck, 25, 100) : behind(y) != 0 ? kSpineFront - narrow(-front, behind(y), 25, 100) : q.z};
}
Vec Trunk::shift(Vec joint) const noexcept { return apply(joint) - joint; }
Vec Trunk::leg(Vec p) const noexcept {
  const float x = std::abs(p.x);
  return {std::copysign(x + shift(at_.hip).x * fade(0, 60, x), p.x), p.y, p.z + (g_.hip_deep != 1 ? shift(at_.hip).z : 0)};
}

namespace {
// How a joint goes with the trunk.
enum class Goes { with, leg, arm, head };
Goes goes(int joint);
// The pieces in the order of Figure::part_: the joint of each on the left, the first joint below it, and its two bones.
struct Piece { int joint; Part main, beside; };
constexpr std::array<Piece, 4> kPieces{{{2, Part::tibia, Part::fibula}, {1, Part::femur, Part::none}, {kFore, Part::ulna, Part::radius}, {kUpper, Part::humerus, Part::none}}};
int left_of(int j) {                                               // the twin on the left of a joint of a limb
  if (j >= 6 && j <= 10) return j - 5;
  if (j >= kHand + 16 && j < kToes) return j - 16;
  if (j == kToes + 1 || j == kKneecapRight) return j - 1;
  return j;
}
bool on_right(int j) { return left_of(j) != j; }
bool hand(int left) { return left >= kHand && left < kHand + 16; }
// 0: not part of it, 1: on this piece, 2: hangs below it.
int belongs(std::size_t piece, int joint) {
  const int j = left_of(joint);
  switch (piece) {
    case 0: return j == 2 ? 1 : j == 3 || j == kToes ? 2 : 0;
    case 1: return j == 1 || j == kKneecapLeft ? 1 : j == 2 || j == 3 || j == kToes ? 2 : 0;
    case 2: return j == kFore ? 1 : hand(j) ? 2 : 0;
    default: return j == kUpper ? 1 : j == kFore || hand(j) ? 2 : 0;
  }
}
Goes goes(int joint) {
  const int j = left_of(joint);
  if (j == kHead) return Goes::head;
  if (j == kUpper || j == kFore || hand(j)) return Goes::arm;
  return (j >= 1 && j <= 3) || j == kToes || j == kKneecapLeft ? Goes::leg : Goes::with;
}
// How much of a push at its outer end a place along the collar bone takes, before and after.
float reach_of(Vec p, Vec from, Vec to) { const Vec e = to - from; return std::clamp(dot(p - from, e) / dot(e, e), 0.f, 1.f); }
}  // namespace

Vec Figure::carried(int joint, Vec p) const noexcept {
  switch (goes(joint)) {
    case Goes::with: {
      p = trunk_.apply(p);
      if (joint < kBladeLeft || sizes_.collar() == 1) return p;
      const bool right = joint == kBladeRight || joint == kCollarRight;
      if (right) p = flip(p);
      p = p + push_ * (joint < kCollarLeft ? 1.f : reach_of(p, trunk_.apply(usual_->at.collar), trunk_.apply(usual_->at.tip)));
      return right ? flip(p) : p;
    }
    case Goes::leg: return trunk_.leg(p);
    case Goes::head: return sizes_.head(p) + trunk_.shift({0, 1600, -80});
    default: { const Vec d = trunk_.shift(trunk_.at().shoulder) + push_; return p + (on_right(joint) ? flip(d) : d); }
  }
}

Places Figure::places() const noexcept {
  const Places& usual = usual_->at;
  const Vec arm = trunk_.shift(usual.shoulder) + push_, leg = trunk_.shift(usual.hip);
  Places now = usual;
  now.hip = usual.hip + leg; now.knee = part_[1].apply(usual.knee) + leg; now.shoulder = usual.shoulder + arm; now.elbow = part_[3].apply(usual.elbow) + arm;
  return now;
}

Figure::Figure(const Body& usual, Limbs limbs) : usual_{&usual}, trunk_{limbs.trunk, usual.at}, inner_{std::clamp(limbs.inner, 0.f, 1.f)}, form_{limbs.form}, face_{limbs.face, usual.at}, sizes_{usual, limbs.sizes} {
  if (sizes_.collar() != 1) push_ = (trunk_.apply(usual.at.tip) - trunk_.apply(usual.at.collar)) * (sizes_.collar() - 1);
  still_ = trunk_.usual() && sizes_.collar() == 1 && sizes_.head_usual();
  const std::array<BoneGene, 4> gene{limbs.shank, limbs.thigh, limbs.fore, limbs.upper};
  for (std::size_t i = 0; i < kPieces.size(); ++i) {
    BoneGene g = gene[i];
    if (i != 1) g.knee = 1;
    same_[i] = g == BoneGene{};
    part_.emplace_back(need_bone(usual.bones, left(kPieces[i].main)), kPieces[i].beside == Part::none ? nullptr : &need_bone(usual.bones, left(kPieces[i].beside)), g);
  }
}

Body Figure::body() const {
  Body body = *usual_;
  hold_chest(body, form_.chest);
  for (auto& s : body.soft) {                                        // the breast itself
    const auto g = form_.breast_of(s.centre.x < 0);
    if (g == MoundGene{}) continue;
    const Vec way = form_way(form_, s.centre); const float grow = std::sqrt(std::sqrt(g.size));
    s.centre = s.centre + Vec{(s.centre.x < 0 ? -g.gap : g.gap), g.lift, 0} + Vec{0, 0, .5f * way.z};
    s.radius *= grow * std::max(1.f, g.width); s.depth *= std::sqrt(g.size) * g.depth;
  }
  // A point that goes with a joint, through every piece that carries it.
  const auto moved = [&](int joint, Vec p) {
    const bool right = on_right(joint);
    for (std::size_t i = 0; i < part_.size(); ++i) {
      const int how = belongs(i, joint);
      if (how == 0) continue;
      if (i == 1 && how == 1) { p = follow(part_[i], p); continue; }
      const Vec q = right ? flip(p) : p, to = how == 1 ? part_[i].apply(q) : q + part_[i].shift();
      p = right ? flip(to) : to;
    }
    return still_ ? p : carried(joint, p);
  };
  const auto flesh = [&](int joint, Vec p) { return moved(joint, sizes_.soft(joint, p)); };
  // A free place, such as a depot of fat, belongs to the piece it lies on.
  const auto place = [&](Vec p) {
    p = face_.skin(p);
    const bool right = p.x < 0;
    if (right) p = flip(p);
    const auto near = [&](std::size_t i) { const auto at = part_[i].main().place(p); return at.along > 0 && at.along < 1.8f && at.away < 110; };
    int joint = 0;
    if (p.y > 960) joint = near(2) && part_[2].main().place(p).along < 1 ? kFore : near(2) && !near(3) ? kHand : near(3) ? kUpper : 0;
    else joint = p.y < 60 ? 3 : p.y < 500 ? 2 : 1;
    p = flesh(joint, p);
    return right ? flip(p) : p;
  };
  const auto way = [](const Muscle& m) { float sum = 0; for (std::size_t i = 1; i < m.path.size(); ++i) sum += norm(m.path[i].rest - m.path[i - 1].rest); return sum; };
  // First every bone by itself, and the wall between the ribs anew.
  if (!sizes_.usual()) {
    for (std::size_t i = 0; i < body.bones.size(); ++i)
      if (sizes_.changes(i) && body.bones[i].joint != kHead) body.bones[i] = remade(body.bones[i], [&](Vec p) { return sizes_.bone(i, p); }, [&](Vec p) { return sizes_.undo(i, p); });
    if (sizes_.cage()) {
      std::vector<Bone> half;
      for (const auto& b : body.bones) if (b.role.flank != Flank::right && b.role.part != Part::chest_wall) half.push_back(b);
      auto wall = rib_cage(half);
      std::size_t next = 0;
      for (auto& b : body.bones) if (b.role.part == Part::chest_wall && next < wall.size()) { const int joint = b.joint; b = std::move(wall[next++]); b.joint = joint; }
    }
  }
  for (auto& b : body.bones) {
    if (left_of(b.joint) != b.joint) continue;                     // twins are copied below
    bool made = false;
    for (std::size_t i = 0; i < kPieces.size(); ++i)
      if (!same_[i] && (b.role.part == kPieces[i].main || b.role.part == kPieces[i].beside)) {
        b = part_[i].changed(b); made = true;
        // The piece above moves the whole bone.
        for (std::size_t k = 0; k < kPieces.size(); ++k) if (belongs(k, b.joint) == 2) b.middle = b.middle + part_[k].shift();
        if (!still_) b.middle = b.middle + (goes(b.joint) == Goes::arm ? trunk_.shift(usual_->at.shoulder) + push_ : trunk_.shift(usual_->at.hip));
      }
    if (!made && !still_ && goes(b.joint) == Goes::with) {
      if (b.joint >= kCollarLeft && sizes_.collar() != 1) {        // it grows between its two ends
        const bool right = b.joint == kCollarRight; const float more = 1 / sizes_.collar();
        const Vec from = trunk_.apply(usual_->at.collar), to = trunk_.apply(usual_->at.tip);
        b = remade(b, [&](Vec p) { return carried(b.joint, p); }, [&](Vec p) {
          if (right) p = flip(p);
          const Vec e = to - from; const float t = dot(p - from, e) / dot(e, e);
          p = trunk_.undo(p - push_ * (t < 0 ? 0.f : std::min(t * more, 1.f)));
          return right ? flip(p) : p; });
      } else {
        if (!trunk_.usual()) b = remade(b, trunk_);
        if (b.joint >= kBladeLeft) b.middle = b.middle + (b.joint == kBladeRight ? flip(push_) : push_);
      }
      made = true;
    }
    const auto at = static_cast<std::size_t>(&b - body.bones.data());
    if (!made && b.joint == kHead && (!face_.usual() || !sizes_.head_usual() || sizes_.changes(at))) {
      const Bone usual = b;
      b = remade(usual, [&](Vec p) { return sizes_.usual() ? face_.bone(p) : sizes_.head(sizes_.bone(at, face_.bone(p))); },
                 [&](Vec p) { return face_.undo(sizes_.usual() ? p : sizes_.undo(at, sizes_.head_undo(p)), false); });
      if (!trunk_.usual()) b.middle = b.middle + trunk_.shift({0, 1600, -80});
      made = true;
    }
    if (!made) b.middle = moved(b.joint, b.middle);
  }
  for (auto& b : body.bones) {
    if (left_of(b.joint) == b.joint) continue;
    const Bone* twin = find_bone(body.bones, other_side(b.role));
    if (!twin || twin == &b || goes(b.joint) == Goes::with) { b.middle = moved(b.joint, b.middle); continue; }
    const int joint = b.joint; const auto name = b.name; const Role role = b.role;
    b = *twin; b.name = name; b.role = role; b.joint = joint; b.middle = flip(b.middle);  // the mirror, number for number
    for (auto& a : b.axes) a = flip(a);
  }
  for (auto& m : body.muscles) {
    const float before = way(m);
    for (auto& p : m.path) {
      if (p.joint == 0 || (p.joint >= kSpine && p.joint < kHead)) p.rest = p.rest + bulge(p.rest);
      if (p.joint == kHead) p.rest = &p == &m.path.front() || &p == &m.path.back() ? face_.bone(p.rest) : face_.skin(p.rest);
      p.rest = flesh(p.joint, p.rest);
    }
    if (norm(m.dome) > 0) m.dome = flesh(kChest, m.dome);
    m.volume *= way(m) / std::max(before, 1.f);                    // a longer muscle is as thick as before
  }
  // A hinge stands at the end of the piece above it.
  for (auto& h : body.hinges) if (const int above = h.above; belongs(0, above) || belongs(1, above) || belongs(2, above) || belongs(3, above) || !still_) h.centre = moved(above, h.centre);
  for (auto& f : body.fine) f.centre = place(f.centre);
  for (auto& s : body.soft) s.centre = place(s.centre);
  for (auto& c : body.calm) c.centre = place(c.centre);
  for (auto& d : body.depots) d.centre = place(d.centre);
  for (auto& s : body.sheets) { s.from = place(s.from); s.to = place(s.to); }
  return body;
}

void Figure::other_face(std::vector<Packed>& packed, const Limbs& was) const {
  const Face before(was.face, usual_->at);
  const Vec up = trunk_.usual() ? Vec{} : trunk_.shift({0, 1600, -80});     // as carried() has it; not for a head with other sizes
  const auto length = [](const Packed& m) { float sum = 0; for (std::size_t i = 1; i < m.path.size(); ++i) sum += norm(m.path[i] - m.path[i - 1]); return sum; };
  for (std::size_t m = 0; m < packed.size(); ++m) {
    auto& path = packed[m].path;
    const float long_before = length(packed[m]);
    for (std::size_t k = 0; k < path.size(); ++k) if (usual_->muscles[m].path[k].joint == kHead) {
      const bool soft = k > 0 && k + 1 < path.size();
      const Vec p = before.undo(path[k] - up, soft);
      path[k] = up + (soft ? face_.skin(p) : face_.bone(p));
    }
    packed[m].length *= length(packed[m]) / std::max(long_before, 1.f);
  }
}

// Between pelvis and ribs, most in front, none where the skin or a muscle lies on bone.
Vec Figure::bulge(Vec p) const {
  if (inner_ <= 0) return {};
  constexpr float most = 85, axis = -80;
  const float low = need_bone(usual_->bones, left(Part::ilium)).middle.y - 45, top = need_bone(usual_->bones, left(Part::cartilage, kHumanPlan.cartilages - 1)).middle.y + 130;
  const float wide = std::hypot(p.x, p.z - axis), angle = std::atan2(p.x, p.z - axis), peak = low + .42f * (top - low);
  // A round belly: from all sides it rises slowly to its peak a little above the navel, and it goes forward more than aside.
  float way = inner_ * most * fade(low, peak, p.y) * (1 - fade(peak, top, p.y)) * (1 - fade(.2f, 1.9f, std::abs(angle))) * fade(20, 75, wide);
  if (way < .01f) return {};
  float bare = 40;
  for (const auto& b : usual_->bones) if (b.role.part != Part::chest_wall && std::abs(b.middle.y - p.y) < 220) bare = std::min(bare, b.distance(p));
  way *= fade(2, 40, bare);
  return Vec{.7f * p.x, 0, p.z - axis} * (way / std::max(1.f, wide));
}

std::vector<float> Figure::skin(std::span<const float> rest, std::span<const std::uint8_t> index, std::span<const float> weight) const {
  std::vector<float> out(rest.begin(), rest.end());
  for (std::size_t v = 0; 3 * v + 2 < out.size() && 4 * v + 3 < index.size(); ++v) {
    Vec p{out[3 * v], out[3 * v + 1], out[3 * v + 2]};
    if (form_ != Form{}) {
      float arm = 0;                                                 // hands and arms beside the body are not meant
      for (std::size_t k = 4 * v; k < 4 * v + 4; ++k) if (index[k] != 0 && index[k] != 1 && index[k] != 6 && !(index[k] >= kSpine && index[k] < kHead)) arm += weight[k];
      p = p + form_way(form_, p) * (1 - std::min(1.f, arm));
    }
    p = face_.skin(p);
    if (inner_ > 0) {
      float trunk = 0;
      for (std::size_t k = 4 * v; k < 4 * v + 4; ++k) if (index[k] == 0 || (index[k] >= kSpine && index[k] < kHead)) trunk += weight[k];
      if (trunk > .01f) p = p + bulge(p) * std::min(1.f, trunk);
    }
    if (!sizes_.usual()) {                                           // the joints of the trunk and the limbs share their bones
      Vec way{}, near{}; float all = 0; bool known = false;
      for (std::size_t k = 4 * v; k < 4 * v + 4; ++k) if (weight[k] > 0) {
        Vec d;
        if (sizes_.apart(index[k])) d = sizes_.soft(index[k], p) - p;
        else { if (!known) { near = sizes_.soft(index[k], p) - p; known = true; } d = near; }
        way = way + d * weight[k]; all += weight[k];
      }
      if (all > 0) p = p + way * (1 / all);
    }
    for (std::size_t i = 0; i < part_.size(); ++i) {
      // The thigh is known by its place, as buttock and groin go over into it; the others by the joints of the skin.
      float mine = 0, arm = 0, right = 0;
      for (std::size_t k = 4 * v; k < 4 * v + 4; ++k) {
        if (belongs(i, index[k])) { mine += weight[k]; if (on_right(index[k])) right += weight[k]; }
        if (belongs(3, index[k])) arm += weight[k];
      }
      if (i == 1) mine = 1 - arm;
      if (mine <= .001f) continue;
      const bool turned = i == 1 ? false : right > .5f * mine;
      const Vec q = turned ? flip(p) : p; Vec to = i == 1 ? follow(part_[i], q) : part_[i].apply(q);
      to = q + (to - q) * std::min(1.f, mine);
      p = turned ? flip(to) : to;
    }
    if (!still_) {
      Vec sum{}; float all = 0;
      const float x = std::abs(p.x);
      const Vec aside = push_ * (fade(45, 150, x) * fade(1180, 1400, p.y));   // chest and neck reach out to a shoulder that went away
      for (std::size_t k = 4 * v; k < 4 * v + 4; ++k) if (weight[k] > 0) {
        Vec q = carried(index[k], p);
        if (goes(index[k]) == Goes::with) q = q + (p.x < 0 ? flip(aside) : aside);
        sum = sum + q * weight[k]; all += weight[k];
      }
      if (all > 0) p = sum * (1 / all);
    }
    out[3 * v] = p.x; out[3 * v + 1] = p.y; out[3 * v + 2] = p.z;
  }
  return out;
}

// What hangs below a changed bone keeps its turn and starts from the new end of the bone.
void Figure::repose(std::vector<Pose>& poses) const {
  const auto turned = [](const Pose& p, Vec v) { return Vec{dot(p.row[0], v), dot(p.row[1], v), dot(p.row[2], v)}; };
  const auto place = [&](const Pose& p, Vec v) { return turned(p, v) + p.move; };
  // Fingers and toes turn about the new end of the link before them.
  if (!sizes_.knuckles().empty()) {
    const std::vector<Pose> before = poses;
    for (const auto& k : sizes_.knuckles()) for (const bool right : {false, true}) {
      const auto side = [&](int j) { return z(!right ? j : j == 3 ? 8 : j >= kToes ? j + 1 : j + 16); };
      const Vec was = right ? flip(k.was) : k.was, now = right ? flip(k.now) : k.now;
      poses[side(k.joint)].move = place(poses[side(k.above)], now) + place(before[side(k.joint)], was) - place(before[side(k.above)], was) - turned(poses[side(k.joint)], now);
    }
  }
  for (std::size_t i = 0; i < part_.size(); ++i) for (int j = 0; j < static_cast<int>(poses.size()); ++j) {
    if (belongs(i, j) != 2 && left_of(j) != (i == 1 ? kKneecapLeft : -1)) continue;
    const bool right = on_right(j);
    const Vec d = right ? flip(part_[i].shift()) : part_[i].shift();
    const Pose& above = poses[z(kPieces[i].joint + (right ? 5 : 0))];
    poses[z(j)].move = poses[z(j)].move + turned(above, d) - turned(poses[z(j)], d);
  }
  if (still_) return;
  // Every joint of the trunk keeps its turn against the one before it, and starts from where its own place is now.
  const std::vector<Pose> before = poses;
  const auto hang = [&](int joint, int on, Vec centre, Vec push = {}) {
    const Vec now = trunk_.apply(centre) + push, slip = place(before[z(joint)], centre) - place(before[z(on)], centre);
    poses[z(joint)].move = place(poses[z(on)], now) + slip - turned(poses[z(joint)], now);
  };
  int last = 0;
  for (int j = kSpine; j <= kHead; ++j) {
    hang(j, last, j == kHead ? (sizes_.head_usual() ? Vec{0, 1600, -80} : sizes_.neck()) : need_bone(usual_->bones, middle(Part::vertebra, j - kSpine)).middle); last = j;
  }
  for (const bool right : {false, true}) {
    const auto side = [&](Vec v) { return right ? flip(v) : v; };
    const int collar = kCollarLeft + right, blade = kBladeLeft + right;
    hang(collar, kChest, side(usual_->at.collar)); hang(blade, collar, side(usual_->at.tip), side(push_ + trunk_.apply(sizes_.tip()) - trunk_.apply(usual_->at.tip)));
    // Arm and leg go on as a whole from their joint.
    for (const bool leg : {false, true}) {
      const Vec joint = side(leg ? usual_->at.hip : usual_->at.shoulder), at = trunk_.apply(joint) + (leg ? Vec{} : side(push_)), more = at - joint;
      const int on = leg ? 0 : blade;
      const Vec way = place(poses[z(on)], at) - place(before[z(on)], joint);
      for (int j = 0; j < static_cast<int>(poses.size()); ++j)
        if (on_right(j) == right && goes(j) == (leg ? Goes::leg : Goes::arm)) poses[z(j)].move = before[z(j)].move + way - turned(poses[z(j)], more);
    }
  }
}

std::vector<Grip> grips(const Body& body) {
  std::vector<Grip> out;
  for (std::size_t m = 0; m < body.muscles.size(); ++m) for (const bool end : {false, true}) {
    const Point& p = end ? body.muscles[m].path.back() : body.muscles[m].path.front();
    Grip g{static_cast<int>(m), end, -1, 1e9f, p.rest};
    for (std::size_t b = 0; b < body.bones.size(); ++b) {
      if (body.bones[b].joint != p.joint || body.bones[b].role.part == Part::chest_wall) continue;
      if (const float d = std::abs(body.bones[b].distance(p.rest)); d < g.above) { g.above = d; g.bone = static_cast<int>(b); }
    }
    if (g.bone >= 0) out.push_back(g);
  }
  return out;
}
}  // namespace rengine::lsg::living
