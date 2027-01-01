#include "rengine/lsg/body_form.hpp"

#include "rengine/lsg/joint_skin.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string_view>

namespace rengine::lsg::living {
namespace {
float fade(float from, float to, float x) { x = std::clamp((x - from) / (to - from), 0.f, 1.f); return x * x * (3 - 2 * x); }
float height(const MoundGene& g) { return std::sqrt(std::max(0.f, g.size)) * g.depth; }
Vec changed(const Mound& usual, const MoundGene& gene, Vec p) {
  if (gene == MoundGene{}) return {};
  const Vec now = rise(shaped(usual, gene), p), was = rise(usual, p);
  const float tall = height(gene);
  return {now.x * tall - was.x, now.y * tall - was.y, now.z * tall - was.z};
}
}  // namespace

Mound shaped(const Mound& usual, const MoundGene& g) noexcept {
  const float grow = std::sqrt(std::sqrt(std::max(0.f, g.size)));     // twice as wide and twice as high makes the volume
  Mound m = usual;
  m.x += g.gap; m.y += g.lift; m.wide *= g.width * grow; m.up *= grow * (1 + .12f * g.top); m.low = m.low * grow * (1 - .12f * g.top) + g.hold;
  m.out += g.out; m.tilt += g.tilt; m.top = g.top; m.sag = g.sag;
  return m;
}
Vec rise(const Mound& m, Vec p) noexcept {
  const float u = (p.x - m.x) / m.wide, h = p.y - m.y, v = h / (h > 0 ? m.up : m.low), r = 1 - u * u - v * v;
  if (r <= 0) return {};
  const float side = m.front > 0 ? fade(-12, 22, p.z) : 1 - fade(-105, -62, p.z);
  const float d = r * std::sqrt(r) * fade(2, 24, p.x) * side * m.deep * (1 + .35f * m.top * std::clamp(v, -1.f, 1.f));
  constexpr float rad = std::numbers::pi_v<float> / 180;
  return {d * std::sin(m.out * rad) * std::cos(m.tilt * rad), d * (std::sin(m.tilt * rad) - .45f * m.sag), m.front * d * std::cos(m.out * rad) * std::cos(m.tilt * rad)};
}
Vec form_way(const Form& form, Vec p) noexcept {
  const bool right = p.x < 0;
  if (right) p.x = -p.x;
  Vec way{};
  if (p.x < 230 && p.y > 1080 && p.y < 1440) way = changed(kBreast, form.breast_of(right), p);
  else if (p.x < 240 && p.y > 690 && p.y <= 1080) way = changed(kButtock, form.buttock, p);
  if (right) way.x = -way.x;
  return way;
}

void hold_chest(Body& body, const ChestHold& gene) {
  if (gene == ChestHold{}) return;
  const Places& usual = body.at;
  const float dx = usual.elbow.x - usual.shoulder.x, dy = usual.elbow.y - usual.shoulder.y, dz = usual.elbow.z - usual.shoulder.z, arm = gene.arm / std::sqrt(dx * dx + dy * dy + dz * dz);
  const auto cover = [&](Vec p) {                                   // mm to the nearest bone of the chest
    float d = 1e9f;
    for (const auto& b : body.bones)
      if (b.role.part == Part::breastbone || b.role.part == Part::cartilage || b.role.part == Part::rib || b.role.part == Part::collar) d = std::min(d, b.distance(p));
    return d;
  };
  for (auto& m : body.muscles) {
    const std::string_view name = m.name;
    const bool upper = name.starts_with("pectoralis upper"), middle = name.starts_with("pectoralis middle"), lower = name.starts_with("pectoralis lower");
    if (!upper && !middle && !lower) continue;
    const float side = name.ends_with(" R") ? -1.f : 1.f, last = static_cast<float>(m.path.size() - 1);
    for (std::size_t i = 0; i < m.path.size(); ++i) {
      Vec& p = m.path[i].rest;
      const float inner = 1 - static_cast<float>(i) / last;          // 1 where it begins, 0 at the arm
      if (i + 1 == m.path.size()) { p.x += side * arm * dx; p.y += arm * dy; p.z += arm * dz; continue; }
      const float was = cover(p);
      p.x += side * gene.gap * inner;
      p.y += inner * (upper ? .5f * gene.high : lower ? -gene.low * (name.contains("lower 3") ? 1.f : name.contains("lower 2") ? .8f : .5f) : name.contains("middle 3") ? -.25f * gene.low : 0.f);
      // As high over the bones as before.
      for (int k = 0; k < 12; ++k) { const float off = was - cover(p); if (std::abs(off) < .05f) break; p.z += std::clamp(off, -4.f, 4.f); }
    }
  }
}
}  // namespace rengine::lsg::living
