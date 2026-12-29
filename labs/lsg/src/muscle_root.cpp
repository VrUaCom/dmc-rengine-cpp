#include "rengine/lsg/muscle_root.hpp"

#include "rengine/lsg/bone_shape.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string_view>

namespace rengine::lsg::living {
namespace {
std::size_t z(int i) noexcept { return static_cast<std::size_t>(i); }
float dot(Vec a, Vec b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
float norm(Vec v) noexcept { return std::sqrt(dot(v, v)); }
Vec sum(Vec a, Vec b, float k = 1) noexcept { return {a.x + b.x * k, a.y + b.y * k, a.z + b.z * k}; }

// The formula tells the way to the surface nearly, so a few steps go there.
Vec onto(const Bone& bone, Vec p) noexcept {
  float share = 1;
  for (int i = 0; i < 40; ++i) {
    Vec out;
    const float d = bone.distance(p, &out);
    if (std::abs(d) < .05f) break;
    p = sum(p, out, -d * share);
    share = std::max(.2f, share * .9f);          // in a thin bone the whole step can jump from one side to the other
  }
  return p;
}

// Broad sinews that end in a sheet no bone carries, and the muscles that share it: the white line and the sheath of the belly, the
// middle of the diaphragm, the band down the outside of the thigh. A name stands for all that begin with it.
struct Spread { std::string_view muscle; bool end; std::string_view other; };
constexpr std::array sheets{
  Spread{"external oblique", true, "rectus abdominis"}, Spread{"internal oblique", true, "rectus abdominis"}, Spread{"transversus abdominis", true, "rectus abdominis"},
  Spread{"rectus abdominis", false, "rectus abdominis"}, Spread{"rectus abdominis", true, "rectus abdominis"}, Spread{"pyramidalis", true, "rectus abdominis"},
  Spread{"diaphragm", true, "diaphragm"}, Spread{"tensor fasciae latae", true, "vastus lateralis"}, Spread{"gluteus maximus upper", true, "vastus lateralis"}};
}  // namespace

Vec surface_point(const Shape& muscle, int section, int ray, int rays) noexcept {
  const Section& s = muscle.sections[z(section)];
  const float a = 2 * std::numbers::pi_v<float> * static_cast<float>(ray) / static_cast<float>(rays), r = muscle.radius[z(section * rays + ray)];
  return sum(sum(s.centre, s.side, r * std::cos(a)), s.up, r * std::sin(a));
}

std::vector<Fibre> fibres(const Body& body, std::span<const Shape> atrest, int rays) {
  constexpr float near = 36, far = 95, broad = 80;                    // mm: a bone this close is what the muscle holds; no bone and no muscle is reached for further away
  constexpr float aside = 35;                   // how much longer a way to the bone may be than one to another muscle
  std::vector<Fibre> out(atrest.size() * 2 * z(rays));
  for (const Grip& grip : grips(body)) {
    const Shape& shape = atrest[z(grip.muscle)];
    const int last = static_cast<int>(shape.sections.size()) - 1, from = grip.end ? last : 0;
    if (last < 1) continue;
    const Vec middle = shape.sections[z(from)].centre, before = shape.sections[z(grip.end ? last - 1 : 1)].centre;
    const Vec along = sum(middle, before, -1);
    const float step = std::max(norm(along), 1e-3f);
    // A way straight on counts as shorter than one to the side.
    const auto cost = [&](Vec way) { const float n = norm(way); return n < 1e-3f ? 0 : n * (1.8f - dot(way, along) / (n * step)); };
    int bone = grip.bone, other = -1;
    Vec way = sum(onto(body.bones[z(bone)], middle), middle, -1);
    if (norm(way) > near) {
      const std::string_view name = body.muscles[z(grip.muscle)].name;
      const auto sheet = std::find_if(sheets.begin(), sheets.end(), [&](const Spread& s) { return s.end == grip.end && name.starts_with(s.muscle); });
      const bool right = name.ends_with(" R"), reaches = norm(way) < far;
      float least = 1e9f;
      const auto among = [&](std::string_view with, bool ahead) {     // the best place on another muscle
        for (int m = 0; m < static_cast<int>(atrest.size()); ++m) {
          if (m == grip.muscle) continue;
          const std::string_view its = body.muscles[z(m)].name;
          if (!with.empty() && (!its.starts_with(with) || its.ends_with(" R") != right)) continue;
          const Shape& o = atrest[z(m)];
          const Vec beyond{std::max({o.low.x - middle.x, middle.x - o.high.x, 0.f}), std::max({o.low.y - middle.y, middle.y - o.high.y, 0.f}), std::max({o.low.z - middle.z, middle.z - o.high.z, 0.f})};
          if (norm(beyond) > broad) continue;
          for (int s = 0; s < static_cast<int>(o.sections.size()); ++s) for (int r = 0; r < rays; ++r) {
            const Vec w = sum(surface_point(o, s, r, rays), middle, -1);
            const float n = norm(w);
            if (n > broad || dot(w, along) < (ahead ? .5f * n * step : 0)) continue;
            if (const float c = cost(w) + aside; c < least) { least = c; way = w; other = m; }
          }
        }
      };
      if (sheet != sheets.end()) among(sheet->other, false);
      if (other < 0) {
        if (reaches) least = cost(way);
        for (int b = 0; b < static_cast<int>(body.bones.size()); ++b) {        // a bone that moves with another joint, when it is right here
          if (body.bones[z(b)].role.part == Part::chest_wall || std::abs(body.bones[z(b)].distance(middle)) > near) continue;
          const Vec w = sum(onto(body.bones[z(b)], middle), middle, -1);
          if (const float c = cost(w); norm(w) < near && c < least) { least = c; way = w; bone = b; }
        }
        among({}, true);
      }
      if (least > 1e8f) continue;
    }
    for (int r = 0; r < rays; ++r) {
      Fibre& f = out[(z(grip.muscle) * 2 + (grip.end ? 1 : 0)) * z(rays) + z(r)];
      const Vec p = surface_point(shape, from, r, rays), spread = sum(p, sum(p, middle, -1), .25f), aim = sum(spread, way);
      if (other < 0) { f.bone = bone; f.rest = onto(body.bones[z(bone)], aim); continue; }
      float least = 1e9f;
      const Shape& o = atrest[z(other)];
      for (int s = 0; s < static_cast<int>(o.sections.size()); ++s) for (int k = 0; k < rays; ++k)
        if (const float d = norm(sum(surface_point(o, s, k, rays), aim, -1)); d < least) { least = d; f.muscle = other; f.section = s; f.ray = k; }
    }
  }
  return out;
}

std::vector<Vec> fibre_ends(std::span<const Fibre> fibres, std::span<const Shape> muscles, std::span<const Pose> bones, int rays) {
  std::vector<Vec> out(fibres.size());
  for (std::size_t i = 0; i < fibres.size(); ++i) {
    const Fibre& f = fibres[i];
    if (f.bone >= 0) {
      const Pose& p = bones[z(f.bone)];
      out[i] = {dot(p.row[0], f.rest) + p.move.x, dot(p.row[1], f.rest) + p.move.y, dot(p.row[2], f.rest) + p.move.z};
    } else if (f.muscle >= 0) {
      out[i] = surface_point(muscles[z(f.muscle)], f.section, f.ray, rays);
    } else {
      const int ray = static_cast<int>(i % z(rays));
      const std::size_t end = i / z(rays);
      const Shape& m = muscles[end / 2];
      out[i] = surface_point(m, end % 2 ? static_cast<int>(m.sections.size()) - 1 : 0, ray, rays);
    }
  }
  return out;
}
}  // namespace rengine::lsg::living
