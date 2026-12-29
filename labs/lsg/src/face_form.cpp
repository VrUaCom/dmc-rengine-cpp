#include "rengine/lsg/face_form.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace rengine::lsg::living {
namespace {
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float t) { return {a.x * t, a.y * t, a.z * t}; }
float fade(float from, float to, float x) { x = std::clamp((x - from) / (to - from), 0.f, 1.f); return x * x * (3 - 2 * x); }
// 1 in the middle of an ellipsoid, 0 from its surface on, with no edge at either.
float bump(Vec p, Vec middle, Vec wide) {
  const float x = (p.x - middle.x) / wide.x, y = (p.y - middle.y) / wide.y, z = (p.z - middle.z) / wide.z, r = 1 - x * x - y * y - z * z;
  return r > 0 ? r * r * (3 - 2 * r) : 0;
}
}  // namespace

Face::Face(FaceGenes genes, const Places& at) : g_{genes}, at_{at} {}

// Every gene adds its own way to the point at rest, so their order does not matter.
Vec Face::way(Vec p, bool soft) const noexcept {
  const bool right = p.x < 0;
  if (right) p.x = -p.x;
  const Vec eye = at_.eye, nose = at_.nose, mouth = at_.mouth, chin = at_.chin;
  // The head ends along the lower edge of the jaw, higher at the back.
  const float edge = chin.y + .33f * std::max(0.f, chin.z - p.z), head = fade(edge - 45, edge + 5, p.y);
  if (head <= 0) return {};
  const float front = fade(nose.z - 120, nose.z - 50, p.z);          // the face, against the back of the head
  Vec d{};
  d.x += (g_.skull_wide - 1) * p.x;
  d.y += (g_.skull_high - 1) * std::max(0.f, p.y - eye.y) * fade(eye.y, eye.y + 40, p.y);
  const float ear = nose.z - 125;                                    // z of the hole of the ear, near enough
  d.z -= (g_.skull_deep - 1) * std::max(0.f, ear - p.z) * fade(0, 40, ear - p.z);
  d.y -= g_.length * (1 - fade(chin.y, eye.y - 5, p.y)) * front;
  d.z += g_.forehead * bump(p, {0, eye.y + 55, nose.z - 25}, {75, 45, 70});
  d.z += g_.brow * bump(p, {20, eye.y + 19, eye.z}, {42, 20, 40});
  d.x += g_.eye_gap * bump(p, {eye.x, eye.y, eye.z - 12}, {eye.x, 30, 55});
  d.x += g_.cheekbone * bump(p, {60, eye.y - 24, eye.z - 38}, {42, 34, 62});
  d.x += g_.jaw * bump(p, {54, mouth.y - 8, mouth.z - 78}, {50, 48, 75});
  const float at_chin = bump(p, {0, chin.y + 4, chin.z}, {36, 34, 45});
  d.x += (g_.chin_wide - 1) * p.x * at_chin; d.z += g_.chin_deep * at_chin;
  d.z += g_.bridge * bump(p, {0, .55f * eye.y + .45f * nose.y, .6f * nose.z + .4f * eye.z}, {17, 22, 32});
  if (soft) {
    const float lid = bump(p, {eye.x, eye.y, eye.z}, {28, 24, 34});
    d.x += (g_.eye_size - 1) * (p.x - eye.x) * lid; d.y += (g_.eye_size - 1) * (p.y - eye.y) * lid;
    d.y += std::tan(g_.eye_tilt * std::numbers::pi_v<float> / 180) * (p.x - eye.x) * lid;
    const float tip = bump(p, {0, nose.y + 2, nose.z - 6}, {34, 25, 34});
    d.x += (g_.nose_wide - 1) * p.x * tip;
    d.y -= g_.nose_length * bump(p, {0, nose.y, nose.z - 4}, {32, 30, 34});
    d.z += g_.nose_deep * (p.y > nose.y ? bump(p, {0, nose.y, nose.z}, {24, eye.y - nose.y + 6, 36}) : bump(p, {0, nose.y, nose.z}, {24, 21, 36}));
    const float full = g_.cheek * bump(p, {48, mouth.y + 12, mouth.z - 40}, {38, 40, 55});
    d.x += .7f * full; d.z += .7f * full;
    d.x += (g_.mouth_wide - 1) * p.x * bump(p, {0, mouth.y, mouth.z - 5}, {48, 24, 40});
    // A lip swells away from the line where the two meet, and forward.
    const float line = p.y - mouth.y;
    const float up = g_.lip_upper * bump(p, {0, mouth.y + 5, mouth.z}, {30, 11, 22}), low = g_.lip_lower * bump(p, {0, mouth.y - 6, mouth.z}, {28, 12, 22});
    d.z += up + low; d.y += .5f * up * fade(0, 6, line) - .5f * low * fade(0, 6, -line);
    d.z += g_.lips * bump(p, {0, mouth.y, mouth.z}, {34, 25, 30});
    const Vec root{66, eye.y - 18, ear + 6};
    const float shell = bump(p, {80, root.y, root.z - 6}, {30, 48, 44}) * fade(66, 73, p.x);
    d.x += g_.ear_out * shell * fade(70, 84, p.x);
    d.y += (g_.ear_size - 1) * (p.y - root.y) * shell; d.z += (g_.ear_size - 1) * (p.z - root.z) * shell; d.x += (g_.ear_size - 1) * (p.x - root.x) * shell;
  }
  d = d * head;
  if (right) d.x = -d.x;
  return d;
}
Vec Face::bone(Vec p) const noexcept { return usual() ? p : p + way(p, false); }
Vec Face::skin(Vec p) const noexcept { return usual() ? p : p + way(p, true); }
Vec Face::undo(Vec q, bool soft) const noexcept {
  if (usual()) return q;
  Vec p = q;
  for (int i = 0; i < 24; ++i) {                                     // no gene moves a point as fast as it goes along itself
    const Vec next = q - way(p, soft), step = next - p;
    p = next;
    if (step.x * step.x + step.y * step.y + step.z * step.z < 1e-6f) break;
  }
  return p;
}
}  // namespace rengine::lsg::living
