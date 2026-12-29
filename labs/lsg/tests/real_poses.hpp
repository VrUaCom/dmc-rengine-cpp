#pragma once
#include "rengine/lsg/living_body.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// What people really do, as angles of the joints of the Ada rig: two poses of a cat, a plank, a pull-up and a lunge.
namespace real {
using namespace rengine::lsg::living;
constexpr float kDegree = 3.14159265f / 180;
inline Vec sum(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec minus(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec scaled(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline Vec unit(Vec a) { return scaled(a, 1 / std::max(1e-6f, std::sqrt(dot(a, a)))); }
inline Vec turned(const Pose& p, Vec v) { return {dot(p.row[0], v), dot(p.row[1], v), dot(p.row[2], v)}; }
inline Pose from_columns(Vec x, Vec y, Vec z) { Pose p; p.row = {{{x.x, y.x, z.x}, {x.y, y.y, z.y}, {x.z, y.z, z.z}}}; return p; }
inline Pose join(const Pose& a, const Pose& b) {                      // first b, then a
  Pose p = from_columns(turned(a, {b.row[0].x, b.row[1].x, b.row[2].x}), turned(a, {b.row[0].y, b.row[1].y, b.row[2].y}), turned(a, {b.row[0].z, b.row[1].z, b.row[2].z}));
  p.move = sum(turned(a, b.move), a.move);
  return p;
}
inline Pose around(Vec point, Pose turn) { turn.move = minus(point, turned(turn, point)); return turn; }
inline Pose spin(Vec axis, float degrees) {
  const Vec u = unit(axis); const float c = std::cos(degrees * kDegree), s = std::sin(degrees * kDegree);
  const auto at = [&](Vec v) { return sum(sum(scaled(v, c), scaled(cross(u, v), s)), scaled(u, dot(u, v) * (1 - c))); };
  return from_columns(at({1, 0, 0}), at({0, 1, 0}), at({0, 0, 1}));
}
// Turns the pair (a, b) into the pair (c, d): a onto c, b as near to d as it goes.
inline Pose aim(Vec a, Vec b, Vec c, Vec d) {
  const Vec x = unit(a), z = unit(cross(a, b)), y = cross(z, x), u = unit(c), w = unit(cross(c, d)), v = cross(w, u);
  const auto at = [&](Vec p) { return sum(sum(scaled(u, dot(p, x)), scaled(v, dot(p, y))), scaled(w, dot(p, z))); };
  return from_columns(at({1, 0, 0}), at({0, 1, 0}), at({0, 0, 1}));
}

struct Leg { float hip{}, open{}, knee{}, ankle{}, toes{}; };           // degrees: forwards, outwards, bent, toes up, toes up
struct Arm { Vec upper, lower, wrist{}; };                              // directions seen from the chest, for the left arm
struct Act { std::string name; float pitch{}, loin{}, chest{}, neck{}; Leg left, right; Arm arms; };

inline std::vector<Pose> stand(const Act& act) {
  std::vector<Pose> p(static_cast<std::size_t>(kRigJoints));
  const auto z = [](int i) { return static_cast<std::size_t>(i); };
  p[0] = around({0, 907, -92}, spin({1, 0, 0}, act.pitch));
  // The column: five vertebrae of the loin, twelve of the chest, seven of the neck.
  constexpr float height[25] = {1000, 1036, 1063, 1084, 1108, 1135, 1160, 1183, 1208, 1236, 1263, 1295, 1328, 1362, 1390, 1418, 1443, 1466, 1486, 1504, 1521, 1537, 1556, 1580, 1600};
  constexpr float depth[25] = {-88, -78, -72, -68, -68, -72, -80, -88, -94, -100, -104, -108, -110, -110, -106, -100, -94, -88, -84, -82, -80, -80, -80, -80, -80};
  for (int i = 0; i < 25; ++i) {
    const float bend = i < 5 ? act.loin / 5 : i < 17 ? act.chest / 12 : act.neck / 8;
    p[z(11 + i)] = join(p[z(i ? 10 + i : 0)], around({0, height[i], depth[i]}, spin({1, 0, 0}, bend)));
  }
  const Pose& chest = p[23];
  for (const int side : {0, 1}) {
    const float d = side ? -1.f : 1.f;
    const Leg& leg = side ? act.right : act.left;
    const auto o = 5 * side;
    p[z(1 + o)] = join(p[0], around({103 * d, 907, -92}, join(spin({0, 0, 1}, leg.open * d), spin({1, 0, 0}, -leg.hip))));
    p[z(2 + o)] = join(p[z(1 + o)], around({145 * d, 511, -59}, spin({1, 0, 0}, leg.knee)));
    p[z(3 + o)] = join(p[z(2 + o)], around({182 * d, 97, -86}, spin({1, 0, 0}, -leg.ankle)));
    p[z(68 + side)] = join(p[z(3 + o)], around({185 * d, 50, 32}, spin({1, 0, 0}, -leg.toes)));
    const auto mirror = [&](Vec v) { return Vec{v.x * d, v.y, v.z}; };
    const Vec upper{168 * d, -184, 3}, lower{118 * d, -129, 147}, u = mirror(act.arms.upper), l = mirror(act.arms.lower);
    p[z(4 + o)] = join(chest, around({164 * d, 1390, -88}, aim(upper, lower, u, l)));
    const Vec hinge = unit(cross(upper, lower));
    const auto angle = [](Vec a, Vec b) { return std::acos(std::clamp(dot(unit(a), unit(b)), -1.f, 1.f)) / kDegree; };
    p[z(5 + o)] = join(p[z(4 + o)], around({332 * d, 1206, -85}, spin(hinge, angle(u, l) - angle(upper, lower))));
    const Pose hand = join(p[z(5 + o)], around({452 * d, 1076, 64}, spin({act.arms.wrist.x, act.arms.wrist.y * d, act.arms.wrist.z * d}, std::sqrt(dot(act.arms.wrist, act.arms.wrist)) + 1e-4f)));
    for (int k = 0; k < 16; ++k) p[z(36 + 16 * side + k)] = hand;
  }
  return p;
}

inline std::vector<Act> acts() {
  return {
      // On hands and knees, the back round and the head down.
      {"cat", 48, 42, 42, 30, {48, 4, 92, -45, 0}, {48, 4, 92, -45, 0}, {{.08f, .52f, .85f}, {.03f, .55f, .83f}}},
      // The cat that stretches: hips up, chest to the floor, arms far ahead.
      {"stretch", 118, -22, -14, -20, {112, 4, 92, -45, 0}, {112, 4, 92, -45, 0}, {{.22f, .90f, .30f}, {.10f, .97f, .30f}}},
      {"plank", 84, 3, 3, -8, {4, 2, 2, 12, 45}, {4, 2, 2, 12, 45}, {{.10f, -.02f, 1}, {.02f, .04f, 1}}},
      // The top of a pull-up: elbows down at the sides, hands at the shoulders.
      {"pull-up", -8, -6, -6, -8, {-4, 2, 35, -25, 0}, {-4, 2, 35, -25, 0}, {{.62f, -.72f, .20f}, {.10f, .97f, .22f}}},
      {"lunge", 6, 2, 0, -4, {92, 3, 96, 4, 0}, {-14, 2, 62, 12, 40}, {{.30f, -.95f, .05f}, {.22f, -.90f, .36f}}},
  };
}
}  // namespace real
