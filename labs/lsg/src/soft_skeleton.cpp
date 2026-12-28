#include "living_places.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

// What the scan of the bones leaves out but the body stands on: the eyeballs, the cartilages of throat and windpipe,
// the menisci, the small bones under the big toe and the three in the ear. Each is a bone like the others: one smooth
// field of distance, here written from a formula instead of a scan. mm on the Ada carrier at rest, left side.
namespace rengine::lsg::living {
namespace {
using Field = std::function<float(Vec)>;
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float t) { return {a.x * t, a.y * t, a.z * t}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float length(Vec a) { return std::sqrt(dot(a, a)); }
std::size_t z(int i) { return static_cast<std::size_t>(i); }

float rod(Vec p, Vec a, Vec b, float from, float to) {
  const Vec e = b - a;
  const float t = std::clamp(dot(p - a, e) / dot(e, e), 0.f, 1.f);
  return length(p - a - e * t) - std::lerp(from, to, t);
}
// A pipe around the axis from a to b: outer radius, wall, and how much of the back (-z) is open, as in the windpipe.
float pipe(Vec p, Vec a, Vec b, float radius, float wall, float open) {
  const Vec e = b - a; const float long_ = length(e); const Vec way = e * (1 / long_);
  const float along = dot(p - a, way); const Vec off = p - a - way * along;
  float d = std::max(std::abs(length(off) - radius + .5f * wall) - .5f * wall, std::abs(along - .5f * long_) - .5f * long_);
  if (open > 0) d = std::max(d, -(off.z + radius * (1 - open)));
  return d;
}

Bone make(const char* name, Role role, int joint, Vec low, Vec high, float cell, const Field& field) {
  Bone b;
  b.name = name; b.role = role; b.joint = joint; b.thin = true;
  b.axes = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  b.cell = cell; b.band = 4 * cell; b.step = b.band / 126;
  b.middle = (low + high) * .5f;
  const Vec half = (high - low) * .5f;
  const auto cells = [&](float h) { return 2 * static_cast<int>(std::ceil(h / cell)) + 7; };
  b.size = {cells(half.x), cells(half.y), cells(half.z)};
  b.corner = Vec{static_cast<float>(b.size[0] - 1), static_cast<float>(b.size[1] - 1), static_cast<float>(b.size[2] - 1)} * (-.5f * cell);
  write_numbers(b, field);
  return b;
}
}  // namespace

// Fills the box of a bone with the numbers of a cubic B-spline that meets the field.
void write_numbers(Bone& b, const std::function<float(Vec)>& field) {
  const auto at = [&](int i, int j, int k) {
    const Vec v = b.corner + Vec{static_cast<float>(i), static_cast<float>(j), static_cast<float>(k)} * b.cell;
    return b.middle + b.axes[0] * v.x + b.axes[1] * v.y + b.axes[2] * v.z;
  };
  const int n = b.size[0] * b.size[1] * b.size[2];
  std::vector<float> want(z(n));
  double volume = 0;
  for (int i = 0; i < b.size[0]; ++i) for (int j = 0; j < b.size[1]; ++j) for (int k = 0; k < b.size[2]; ++k) {
    const float d = field(at(i, j, k));
    want[z((i * b.size[1] + j) * b.size[2] + k)] = d / std::sqrt(1 + (d / b.band) * (d / b.band));
    volume += std::clamp(.5 - static_cast<double>(d / b.cell), 0., 1.) * static_cast<double>(b.cell * b.cell * b.cell);
  }
  b.scanned_volume = static_cast<float>(volume);
  // A B-spline rounds off what it is given. A few steps back give coefficients whose spline meets the field.
  std::vector<float> c = want;
  const std::array<int, 3> step{b.size[1] * b.size[2], b.size[2], 1};
  for (int turn = 0; turn < 8; ++turn) {
    std::vector<float> now(c);
    for (int axis = 0; axis < 3; ++axis) {
      const auto before = now;
      for (int i = 0; i < n; ++i) {
        const int at = i / step[z(axis)] % b.size[z(axis)];
        const float left = before[z(at > 0 ? i - step[z(axis)] : i)], right = before[z(at + 1 < b.size[z(axis)] ? i + step[z(axis)] : i)];
        now[z(i)] = (left + 4 * before[z(i)] + right) / 6;
      }
    }
    for (int i = 0; i < n; ++i) c[z(i)] += want[z(i)] - now[z(i)];
  }
  float most = b.band;
  for (const float v : c) most = std::max(most, std::abs(v));
  b.step = most / 126;
  b.numbers.resize(z(n));
  for (int i = 0; i < n; ++i) b.numbers[z(i)] = static_cast<std::int8_t>(std::lround(c[z(i)] / b.step));
}

std::vector<Bone> soft_skeleton() {
  std::vector<Bone> out;
  // The socket in the skin is a sphere of 16.3 mm around this point; the ball fills it and carries the cornea in front.
  const Vec eye{30.3f, 1631.6f, 7.5f};
  out.push_back(make("eyeL", left(Part::eye), kHead, eye - Vec{16, 16, 16}, eye + Vec{16, 16, 17}, 2, [=](Vec p) {
    return std::min(length(p - eye) - 15.6f, length(p - eye - Vec{0, 0, 7.4f}) - 9.f);
  }));
  // Throat: the shield (Adam's apple), the ring under it, and the windpipe in three pieces, open to the back.
  out.push_back(make("thyroid", middle(Part::throat), kSpine + 20, {-19, 1500, -58}, {19, 1524, -33}, 1.2f, [](Vec p) {
    const float side = std::abs(p.x), t = std::clamp((side * 17 - (p.z + 35) * 19) / (17 * 17 + 19 * 19), 0.f, 1.f);   // a plate from the front edge backwards
    const float notch = 1521 - 6 * std::exp(-side * side / 18), away = std::hypot(side - 17 * t, p.z + 35 + 19 * t) - 1.3f;
    return std::max(away, std::max(p.y - notch, 1503 - p.y));
  }));
  out.push_back(make("cricoid", middle(Part::throat, 1), kSpine + 19, {-12, 1484, -61}, {12, 1500, -38}, 1.2f, [](Vec p) {
    const float back = std::clamp((-40 - p.z) / 19, 0.f, 1.f);        // a signet ring: high behind, low in front
    return std::max(std::abs(std::hypot(p.x, p.z + 50) - 9.2f) - 1.4f, std::abs(p.y - 1489 - 3 * back) - 2.5f - 3.5f * back);
  }));
  const std::array<Vec, 4> tube{{{0, 1483, -51}, {0, 1457, -54}, {0, 1427, -53}, {0, 1398, -49}}};
  const std::array<const char*, 3> pieces{"windpipe 1", "windpipe 2", "windpipe 3"};
  const std::array<int, 3> joints{kSpine + 18, kSpine + 17, kSpine + 15};
  for (int i = 0; i < 3; ++i) {
    const Vec a = tube[z(i)], b = tube[z(i + 1)];
    out.push_back(make(pieces[z(i)], middle(Part::throat, 2 + i), joints[z(i)], {-10, b.y, b.z - 10}, {10, a.y, a.z + 10}, 1.5f, [=](Vec p) {
      const float ring = .35f * std::cos((p.y - a.y) * 6.2831853f / 7);   // the rings can be felt
      return pipe(p, a, b, 7.8f + ring, 1.8f, .25f);
    }));
  }
  // Knee: two crescents that deepen the plateau of the shin.
  const auto crescent = [](Vec p, Vec c, float ring, float gap) {        // open towards the middle of the knee
    const float x = p.x - c.x, y = p.z - c.z, a = std::atan2(y, x * gap);
    const float turn = std::clamp(a, -2.45f, 2.45f);
    const Vec on{c.x + gap * ring * std::cos(turn), c.y, c.z + ring * std::sin(turn)};
    const float in = std::hypot(p.x - on.x, p.z - on.z);
    return std::hypot(.72f * in, p.y - on.y) - 2.6f;
  };
  out.push_back(make("meniscus1L", left(Part::meniscus), 2, {104, 491, -82}, {146, 506, -36}, 1.5f, [=](Vec p) { p.y -= .4f * std::max(0.f, p.x - 126); return crescent(p, {123, 494.7f, -59}, 14.5f, -1); }));
  out.push_back(make("meniscus2L", left(Part::meniscus, 1), 2, {150, 501, -84}, {190, 510, -36}, 1.5f, [=](Vec p) { return crescent(p, {167, 505.4f, -60}, 14, 1); }));
  // Under the head of the first metatarsal the tendon of the big toe runs over two small bones.
  const auto pea = [](Vec p, Vec c) { const Vec d{(p.x - c.x) / 3.4f, (p.y - c.y) / 2.6f, (p.z - c.z) / 4.8f}; return (length(d) - 1) * 3; };
  out.push_back(make("sesam1L", left(Part::sesamoid), 3, {149, 42, 13}, {157, 48, 24}, 1.2f, [=](Vec p) { return pea(p, {153, 45, 18.5f}); }));
  out.push_back(make("sesam2L", left(Part::sesamoid, 1), 3, {161, 42, 13}, {169, 48, 24}, 1.2f, [=](Vec p) { return pea(p, {165, 45, 18.5f}); }));
  // Hammer, anvil and stirrup.
  out.push_back(make("malleusL", left(Part::ear_bone), kHead, {42, 1616, -64}, {47, 1624, -58}, .5f, [](Vec p) {
    return std::min(rod(p, {44, 1622.4f, -61.6f}, {44.6f, 1621, -61.4f}, 1.2f, .7f), rod(p, {44.6f, 1621, -61.4f}, {45.6f, 1617.4f, -60.6f}, .7f, .5f));
  }));
  out.push_back(make("incusL", left(Part::ear_bone, 1), kHead, {42, 1616, -69}, {47, 1624, -61}, .5f, [](Vec p) {
    return std::min({rod(p, {44, 1622, -63.4f}, {44.2f, 1621.6f, -64.4f}, 1.1f, 1), rod(p, {44.2f, 1621.8f, -64.4f}, {44.4f, 1621.4f, -67}, .8f, .4f),
                     rod(p, {44.2f, 1621.4f, -64.4f}, {43.6f, 1617.6f, -64.2f}, .7f, .4f)});
  }));
  out.push_back(make("stapesL", left(Part::ear_bone, 2), kHead, {39, 1615, -67}, {45, 1620, -62}, .5f, [](Vec p) {
    return std::min({rod(p, {43.6f, 1617.6f, -64.2f}, {42.8f, 1617.6f, -64.2f}, .5f, .5f), rod(p, {42.8f, 1617.6f, -64.2f}, {40.6f, 1617.6f, -65.4f}, .4f, .4f),
                     rod(p, {42.8f, 1617.6f, -64.2f}, {40.6f, 1617.6f, -63}, .4f, .4f), rod(p, {40.4f, 1617.6f, -65.6f}, {40.4f, 1617.6f, -62.8f}, .5f, .5f)});
  }));
  for (auto& b : out) b.deep = !of_foot(b.role.part);
  return out;
}
}  // namespace rengine::lsg::living
