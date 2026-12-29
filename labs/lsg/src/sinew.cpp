#include "rengine/lsg/sinew.hpp"

#include "rengine/lsg/bone_shape.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <numeric>
#include <ranges>
#include <string_view>

namespace rengine::lsg::living {
namespace {
std::size_t z(int i) noexcept { return static_cast<std::size_t>(i); }
float dot(Vec a, Vec b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
float norm(Vec v) noexcept { return std::sqrt(dot(v, v)); }
Vec sum(Vec a, Vec b, float k = 1) noexcept { return {a.x + b.x * k, a.y + b.y * k, a.z + b.z * k}; }
Vec cross(Vec a, Vec b) noexcept { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Vec unit(Vec v) noexcept { const float n = std::max(norm(v), 1e-6f); return {v.x / n, v.y / n, v.z / n}; }
Vec turned(const Pose& p, Vec v) noexcept { return {dot(p.row[0], v), dot(p.row[1], v), dot(p.row[2], v)}; }
Vec placed(const Pose& p, Vec v) noexcept { return sum(turned(p, v), p.move); }

// "latissimus 3 R" and "latissimus 5" are bundles of one muscle, and so are its two sides.
std::string_view whole(std::string_view name) {
  if (name.ends_with(" R")) name.remove_suffix(2);
  const auto cut = name.find_last_not_of("0123456789ab");
  return cut != std::string_view::npos && cut + 1 < name.size() && name[cut] == ' ' ? name.substr(0, cut) : name;
}
Vec bone_middle(const Body& body, Part part, bool right, Vec* low = nullptr) {
  Vec all{}, least{0, 1e9f, 0}; float n = 0;
  for (const Bone& b : body.bones) if (b.role.part == part && (b.role.flank == Flank::right) == right) { all = sum(all, b.middle); ++n; if (b.middle.y < least.y) least = b.middle; }
  if (low) *low = least;
  return n > 0 ? Vec{all.x / n, all.y / n, all.z / n} : Vec{};
}
}  // namespace

float strain(const Sinew& sinew, std::span<const Shape> muscles, std::span<const Vec> ends, int rays) {
  if (sinew.ends.empty() || sinew.rest < 1) return 0;
  float now = 0;
  for (const int e : sinew.ends) {
    const Shape& m = muscles[z(e / 2)];
    Vec to{};
    for (int r = 0; r < rays; ++r) to = sum(to, ends[z(e * rays + r)], 1.f / static_cast<float>(rays));
    now += norm(sum(to, (e % 2 ? m.sections.back() : m.sections.front()).centre, -1)) / static_cast<float>(sinew.ends.size());
  }
  return now / sinew.rest - 1;
}

Sinews sinews(const Body& body, std::span<const Shape> atrest, std::span<const Fibre> fibres, int rays) {
  constexpr float together = 16;                // mm: ends of different muscles this close on one bone go into it as one
  Sinews out;
  const int count = static_cast<int>(atrest.size());
  struct End { int id; int bone; Vec at; float length; };
  std::vector<End> ends;
  for (int e = 0; e < 2 * count; ++e) {
    const Muscle& m = body.muscles[z(e / 2)];
    if (m.cord) continue;
    const Shape& shape = atrest[z(e / 2)];
    End end{e, fibres[z(e * rays)].bone, {}, 0};
    for (int r = 0; r < rays; ++r) {
      const Fibre& f = fibres[z(e * rays + r)];
      end.at = sum(end.at, f.bone >= 0 ? f.rest : f.muscle >= 0 ? surface_point(atrest[z(f.muscle)], f.section, f.ray, rays) : Vec{}, 1.f / static_cast<float>(rays));
    }
    end.length = norm(sum(end.at, (e % 2 ? shape.sections.back() : shape.sections.front()).centre, -1));
    ends.push_back(end);
  }
  // Ends that meet, the nearest first. A tendon stays one place on its bone: it does not grow along a ridge from neighbour to neighbour.
  std::vector<int> group(ends.size()); std::iota(group.begin(), group.end(), 0);
  struct Pair { float far; int a, b; };
  std::vector<Pair> pairs;
  const auto apart = [&](int i, int j) { return norm(sum(ends[z(i)].at, ends[z(j)].at, -1)); };
  // The kneecap gathers all four heads of the thigh.
  const auto meet = [&](int bone) { return bone >= 0 && body.bones[z(bone)].role.part == Part::kneecap ? 45.f : together; };
  for (int i = 0; i < static_cast<int>(ends.size()); ++i) for (int j = i + 1; j < static_cast<int>(ends.size()); ++j)
    if (ends[z(i)].bone >= 0 && ends[z(i)].bone == ends[z(j)].bone && apart(i, j) < meet(ends[z(i)].bone)) pairs.push_back({apart(i, j), i, j});
  std::ranges::sort(pairs, {}, &Pair::far);
  for (const Pair& p : pairs) {
    const int from = group[z(p.b)], to = group[z(p.a)];
    if (from == to) continue;
    bool fits = true;
    for (int i = 0; i < static_cast<int>(ends.size()) && fits; ++i) if (group[z(i)] == to) for (int j = 0; j < static_cast<int>(ends.size()); ++j) if (group[z(j)] == from && apart(i, j) > 1.6f * meet(ends[z(i)].bone)) { fits = false; break; }
    if (fits) for (int& g : group) if (g == from) g = to;
  }
  std::map<int, std::vector<int>> piles;
  for (std::size_t i = 0; i < ends.size(); ++i) piles[group[i]].push_back(static_cast<int>(i));
  for (const auto& pile : piles | std::views::values) {
    const bool several = std::ranges::any_of(pile, [&](int i) { return whole(body.muscles[z(ends[z(i)].id / 2)].name) != whole(body.muscles[z(ends[z(pile.front())].id / 2)].name); });
    // On ribs, skull and spine neighbours lie side by side without a common tendon.
    const Bone* bone = ends[z(pile.front())].bone < 0 ? nullptr : &body.bones[z(ends[z(pile.front())].bone)];
    const Part part = bone ? bone->role.part : Part::none;
    const bool limb = part == Part::humerus || part == Part::radius || part == Part::ulna || part == Part::femur || part == Part::tibia || part == Part::fibula || part == Part::kneecap || part == Part::tarsal || part == Part::ilium || part == Part::blade;
    if (several && limb) {
      Sinew s{.kind = SinewKind::shared, .ends = {}, .bone = ends[z(pile.front())].bone};
      for (const int i : pile) { s.ends.push_back(ends[z(i)].id); s.rest += ends[z(i)].length / static_cast<float>(pile.size()); }
      out.list.push_back(std::move(s));
    } else for (const int i : pile) out.list.push_back({ends[z(i)].bone >= 0 ? SinewKind::tendon : SinewKind::sheet, {ends[z(i)].id}, ends[z(i)].bone, ends[z(i)].length});
  }
  for (int m = 0; m < count; ++m) {
    if (body.muscles[z(m)].cord) out.list.push_back({SinewKind::ligament, {2 * m, 2 * m + 1}, -1, atrest[z(m)].length});
    if (m + 1 < count && body.muscles[z(m)].fan && body.muscles[z(m)].fan == body.muscles[z(m + 1)].fan) out.list.push_back({SinewKind::web, {2 * m, 2 * (m + 1)}});
  }
  // The bands at wrist and ankle.
  for (const bool right : {false, true}) {
    const float side = right ? -1.f : 1.f;
    const Vec elbow{body.at.elbow.x * side, body.at.elbow.y, body.at.elbow.z};
    Vec heel; const Vec wrist = bone_middle(body, Part::carpal, right), foot = bone_middle(body, Part::tarsal, right, &heel);
    if (norm(wrist) < 1 || norm(foot) < 1) continue;
    const Vec arm = unit(sum(wrist, elbow, -1)), leg{0, -1, 0};
    struct Plan { const char* name; Part bone; Vec middle, along; float wide; };
    const Vec ankle{(foot.x + heel.x) / 2, foot.y + 45, (foot.z + 2 * heel.z) / 3};
    for (const Plan& p : {Plan{"wrist", Part::radius, sum(wrist, arm, -22), arm, 20}, Plan{"palm", Part::carpal, wrist, arm, 18}, Plan{"ankle", Part::tibia, ankle, leg, 24}}) {
      Ring ring{p.name, 0, p.middle, p.along, {}, {}, p.wide, {}};
      if (right) ring.name += " R";
      const auto carrier = std::ranges::find_if(body.bones, [&](const Bone& b) { return b.role.part == p.bone && (b.role.flank == Flank::right) == right; });
      if (carrier == body.bones.end()) continue;
      ring.joint = carrier->joint;
      ring.side = unit(cross(p.along, std::abs(p.along.z) < .9f ? Vec{0, 0, 1} : Vec{1, 0, 0})); ring.up = cross(p.along, ring.side);
      std::array<float, kRingTurns> most; most.fill(-1e9f);
      ring.bones.assign(kRingTurns, {-1, {}});
      for (int b = 0; b < static_cast<int>(body.bones.size()); ++b) {
        const Part part = body.bones[z(b)].role.part;
        if ((body.bones[z(b)].role.flank == Flank::right) != right || (part != Part::radius && part != Part::ulna && part != Part::carpal && part != Part::tibia && part != Part::fibula)) continue;
        const Surface surface = bone_surface(body.bones[z(b)], 5);
        for (std::size_t i = 0; i + 2 < surface.points.size(); i += 3) {
          const Vec at{surface.points[i], surface.points[i + 1], surface.points[i + 2]}, v = sum(at, ring.middle, -1);
          if (std::abs(dot(v, ring.along)) > ring.wide * .6f || norm(v) > 70) continue;
          for (int k = 0; k < kRingTurns; ++k) {
            const float a = 2 * std::numbers::pi_v<float> * static_cast<float>(k) / kRingTurns, d = dot(v, ring.side) * std::cos(a) + dot(v, ring.up) * std::sin(a);
            if (d > most[z(k)]) { most[z(k)] = d; ring.bones[z(k)] = {b, at}; }
          }
        }
      }
      if (std::ranges::any_of(ring.bones, [](const Ring::Hold& h) { return h.bone < 0; })) continue;
      out.list.push_back({.kind = SinewKind::ring, .ends = {}, .ring = static_cast<int>(out.rings.size())});
      out.rings.push_back(std::move(ring));
    }
  }
  return out;
}

std::array<Vec, 2 * kRingTurns> ring_places(const Ring& ring, std::span<const Shape> muscles, std::span<const Pose> joints, std::span<const Pose> bones, int rays) {
  const Pose& pose = joints[z(ring.joint)];
  const Vec middle = placed(pose, ring.middle), along = turned(pose, ring.along), side = turned(pose, ring.side), up = turned(pose, ring.up);
  std::array<Vec, 2 * kRingTurns> out{};
  std::array<float, kRingTurns> cosine, sine;
  for (int k = 0; k < kRingTurns; ++k) { const float a = 2 * std::numbers::pi_v<float> * static_cast<float>(k) / kRingTurns; cosine[z(k)] = std::cos(a); sine[z(k)] = std::sin(a); }
  for (const int edge : {0, 1}) {
    const float level = (static_cast<float>(edge) - .5f) * ring.wide;
    std::array<float, kRingTurns> most; most.fill(5);
    const auto take = [&](Vec v) { const float x = dot(v, side), y = dot(v, up); for (int k = 0; k < kRingTurns; ++k) most[z(k)] = std::max(most[z(k)], x * cosine[z(k)] + y * sine[z(k)]); };
    for (const Ring::Hold& h : ring.bones) take(sum(placed(bones[z(h.bone)], h.rest), middle, -1));
    for (const Shape& m : muscles) {
      const float reach = 60;
      if (m.low.x > middle.x + reach || m.high.x < middle.x - reach || m.low.y > middle.y + reach || m.high.y < middle.y - reach || m.low.z > middle.z + reach || m.high.z < middle.z - reach) continue;
      for (std::size_t s = 0; s + 1 < m.sections.size(); ++s) {
        const float a = dot(sum(m.sections[s].centre, middle, -1), along) - level, b = dot(sum(m.sections[s + 1].centre, middle, -1), along) - level;
        if ((a < 0) == (b < 0)) continue;
        const float t = a / (a - b);
        if (norm(sum(sum(m.sections[s].centre, sum(m.sections[s + 1].centre, m.sections[s].centre, -1), t), middle, -1)) > 48) continue;
        for (int r = 0; r < rays; ++r) {
          const Vec p = surface_point(m, static_cast<int>(s), r, rays), q = surface_point(m, static_cast<int>(s) + 1, r, rays);
          take(sum(sum(p, sum(q, p, -1), t), middle, -1));
        }
      }
    }
    // The outline from how far it reaches each way: where neighbouring tangents meet.
    for (int k = 0; k < kRingTurns; ++k) {
      const int n = (k + 1) % kRingTurns;
      const float det = cosine[z(k)] * sine[z(n)] - cosine[z(n)] * sine[z(k)], a = most[z(k)] + .8f, b = most[z(n)] + .8f;
      const float x = (a * sine[z(n)] - b * sine[z(k)]) / det, y = (b * cosine[z(k)] - a * cosine[z(n)]) / det;
      out[z(edge * kRingTurns + k)] = sum(sum(sum(middle, side, x), up, y), along, level);
    }
  }
  return out;
}
}  // namespace rengine::lsg::living
