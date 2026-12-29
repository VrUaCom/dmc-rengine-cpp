#include "rengine/lsg/mould.hpp"

#include "living_places.hpp"
#include "rengine/lsg/bone_shape.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <string>

namespace rengine::lsg::living {
namespace {
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float t) { return {a.x * t, a.y * t, a.z * t}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float norm(Vec a) { return std::sqrt(dot(a, a)); }
Vec flip(Vec v) { return {-v.x, v.y, v.z}; }
Vec turned(const std::array<Vec, 3>& rows, Vec v) { return {dot(rows[0], v), dot(rows[1], v), dot(rows[2], v)}; }
std::array<Vec, 3> inverse(const std::array<Vec, 3>& m) {
  const Vec a = cross(m[1], m[2]), b = cross(m[2], m[0]), c = cross(m[0], m[1]);
  const float det = dot(m[0], a);
  if (!(std::abs(det) > 1e-3f)) throw std::invalid_argument("mould: a map that lays a bone flat");
  const float k = 1 / det;
  return {{{a.x * k, b.x * k, c.x * k}, {a.y * k, b.y * k, c.y * k}, {a.z * k, b.z * k, c.z * k}}};
}
std::array<float, 20> terms(Vec q) {
  const auto [x, y, w] = q;
  return {1, x, y, w, x * x, x * y, x * w, y * y, y * w, w * w, x * x * x, x * x * y, x * x * w, x * y * y, x * y * w, x * w * w, y * y * y, y * y * w, y * w * w, w * w * w};
}
bool is_middle_or_left(const Bone& b) { return b.role.flank != Flank::right; }
}  // namespace

Vec Mould::Twin::bent(Vec p) const noexcept {
  if (!bends) return {};
  const auto inside = [](float v, float most) { return std::clamp(v, -1.05f * most, 1.05f * most) / 100; };
  const auto t = terms({inside(p.x - middle.x, half.x), inside(p.y - middle.y, half.y), inside(p.z - middle.z, half.z)});
  Vec sum{};
  for (std::size_t i = 0; i < t.size(); ++i) sum = sum + bend[i] * t[i];
  return sum;
}
Vec Mould::Twin::apply(Vec p) const noexcept { return turned(row, p) + move + bent(p); }
Vec Mould::Twin::undo(Vec q) const noexcept {
  Vec p = turned(back, q - move);
  if (bends) for (int i = 0; i < 6; ++i) p = turned(back, q - move - bent(p));
  return p;
}

Mould::Mould(std::span<const std::uint8_t> file) {
  constexpr std::size_t head = 12, each = 8 + 78 * 4;
  const auto whole = [&](std::size_t at) { std::uint32_t v = 0; for (std::size_t i = 0; i < 4; ++i) v |= static_cast<std::uint32_t>(file[at + i]) << (8 * i); return v; };
  const auto real = [&](std::size_t at) { const float v = std::bit_cast<float>(whole(at)); if (!(std::abs(v) < 1e5f)) throw std::invalid_argument("mould: not a number"); return v; };
  if (file.size() < head + 4 || std::memcmp(file.data(), "LSW1", 4) != 0) throw std::invalid_argument("mould: not a mould");
  const std::size_t count = whole(4);
  if (count > 4096 || file.size() != head + count * each + 4) throw std::invalid_argument("mould: the file is cut short");
  std::uint32_t c = ~0u;
  for (const auto b : file.first(file.size() - 4)) { c ^= b; for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (c & 1 ? 0xEDB88320u : 0u); }
  mark_ = ~c;
  if (mark_ != whole(file.size() - 4)) throw std::invalid_argument("mould: the file is damaged");
  away_ = real(8);
  for (std::size_t n = 0; n < count; ++n) {
    std::size_t at = head + n * each;
    std::string name;
    for (std::size_t i = 0; i < 8; ++i) if (file[at + i]) name += static_cast<char>(file[at + i]);
    at += 8;
    const auto vec = [&] { const Vec v{real(at), real(at + 4), real(at + 8)}; at += 12; return v; };
    Twin t;
    t.role = role_of(name);
    t.middle = vec(); t.half = vec();
    for (auto& r : t.row) r = vec();
    t.move = vec();
    for (auto& b : t.bend) { b = vec(); t.bends = t.bends || norm(b) > 0; }
    t.back = inverse(t.row);
    twin_.push_back(t);
  }
}
const Mould::Twin* Mould::find(const Role& role) const noexcept {
  const auto t = std::ranges::find_if(twin_, [&](const Twin& x) { return x.role == role; });
  return t == twin_.end() ? nullptr : &*t;
}

Body moulded(const Body& usual, const Mould& mould, std::span<const float> skin, std::span<const float> other) {
  if (skin.size() != other.size() || skin.empty() || skin.size() % 3) throw std::invalid_argument("mould: the two skins differ");
  // What is known: where every bone goes, and every point of the skin.
  struct Known { const Bone* bone; const Mould::Twin* twin; float reach; };
  std::vector<Known> known;
  std::vector<Mould::Twin> small;                                    // of the pieces without a scan
  small.reserve(usual.bones.size());
  for (const auto& b : usual.bones) if (is_middle_or_left(b)) if (const auto* t = mould.find(b.role)) known.push_back({&b, t, norm(t->half)});
  if (known.empty()) throw std::invalid_argument("mould: no bone of this body");
  // A place in the flesh goes with the bones and the skin around it, the nearest first.
  const auto left_place = [&](Vec p, bool by_skin) {
    Vec sum{}; float all = 0;
    const auto add = [&](Vec to, float gap) { const float w = 1 / std::pow(gap, 4.f); sum = sum + (to - p) * w; all += w; };
    for (const auto& k : known) {
      if (norm(p - k.twin->middle) > k.reach + 220) continue;
      add(k.twin->apply(p), std::max(0.f, k.bone->distance(p)) + 1);
    }
    Vec way{}; float part = 0, close = 1e9f;
    if (by_skin) for (std::size_t v = 0; v < skin.size(); v += 3) {
      const Vec s{skin[v], skin[v + 1], skin[v + 2]}, d = s - p;
      const float far = dot(d, d);
      if (far > 160.f * 160.f) continue;
      const float w = 1 / ((far + 60) * (far + 60));
      way = way + (Vec{other[v], other[v + 1], other[v + 2]} - s) * w; part += w; close = std::min(close, far);
    }
    if (part > 0) add(p + way * (1 / part), std::sqrt(close) + 3);
    return all > 0 ? p + sum * (1 / all) : p;
  };
  const auto place = [&](Vec p, bool by_skin = true) {
    const float x = std::abs(p.x);
    Vec q = left_place({x, p.y, p.z}, by_skin);
    q.x = x + (q.x - x) * std::min(1.f, x / 5);                      // the middle of the body stays the middle
    if (p.x < 0) q = flip(q);
    return q;
  };

  Body body = usual;
  for (std::size_t i = 0; i < body.bones.size(); ++i) {
    auto& b = body.bones[i];
    if (!is_middle_or_left(b) || b.role.part == Part::chest_wall) continue;
    if (const auto* t = mould.find(b.role)) { b = remade(b, [t](Vec p) { return t->apply(p); }, [t](Vec p) { return t->undo(p); }); continue; }
    // Gristle and small things have no scan of their own: they go with what is around them, as one piece.
    const std::array<float, 3> size{static_cast<float>(b.size[0] - 1), static_cast<float>(b.size[1] - 1), static_cast<float>(b.size[2] - 1)};
    const auto at = [&](float u, float v, float w) {
      return b.middle + b.axes[0] * (b.corner.x + u * size[0] * b.cell) + b.axes[1] * (b.corner.y + v * size[1] * b.cell) + b.axes[2] * (b.corner.z + w * size[2] * b.cell);
    };
    std::array<Vec, 3> from, to;                                      // columns: the three ways through the box, before and after
    for (std::size_t a = 0; a < 3; ++a) {
      const auto end = [&](float t) { return at(a == 0 ? t : .5f, a == 1 ? t : .5f, a == 2 ? t : .5f); };
      from[a] = end(.8f) - end(.2f); to[a] = place(end(.8f)) - place(end(.2f));
    }
    // to = rows x from
    const auto unfrom = inverse({{{from[0].x, from[1].x, from[2].x}, {from[0].y, from[1].y, from[2].y}, {from[0].z, from[1].z, from[2].z}}});
    Mould::Twin& t = small.emplace_back();
    const auto line = [&](float x, float y, float w) { return unfrom[0] * x + unfrom[1] * y + unfrom[2] * w; };
    t.row = {{line(to[0].x, to[1].x, to[2].x), line(to[0].y, to[1].y, to[2].y), line(to[0].z, to[1].z, to[2].z)}};
    t.back = inverse(t.row);
    const Vec middle = at(.5f, .5f, .5f);
    t.move = place(middle) - turned(t.row, middle);
    t.middle = middle; t.half = Vec{size[0], size[1], size[2]} * (.5f * b.cell); t.role = usual.bones[i].role;
    b = remade(b, [&](Vec p) { return t.apply(p); }, [&](Vec p) { return t.undo(p); });
  }
  // What holds on to them goes with them, from here on.
  for (const auto& t : small) for (const auto& b : usual.bones) if (is_middle_or_left(b) && b.role == t.role) { known.push_back({&b, &t, norm(t.half)}); break; }
  for (auto& b : body.bones) {
    if (is_middle_or_left(b) || b.role.part == Part::chest_wall) continue;
    const Bone* twin = find_bone(body.bones, other_side(b.role));
    if (!twin) throw std::invalid_argument("mould: " + b.name + " has no twin");
    const int joint = b.joint; const auto name = b.name; const Role role = b.role;
    b = *twin; b.name = name; b.role = role; b.joint = joint; b.middle = flip(b.middle);
    for (auto& a : b.axes) a = flip(a);
  }
  // The wall between the ribs is laid anew over the ribs of this body.
  std::vector<Bone> half;
  for (const auto& b : body.bones) if (is_middle_or_left(b) && b.role.part != Part::chest_wall) half.push_back(b);
  auto wall = rib_cage(half);
  std::size_t next = 0;
  for (auto& b : body.bones) if (b.role.part == Part::chest_wall && next < wall.size()) { const int joint = b.joint; b = std::move(wall[next++]); b.joint = joint; }

  for (auto& m : body.muscles) {
    // Muscle grows with the frame it hangs on. The skin has no say: a breast is no muscle.
    float grown = 0;
    for (const auto& p : m.path) {
      // Seen over a hand's breadth and to both sides: close by, one bone or another would decide alone.
      constexpr float step = 70;
      const auto over = [&](Vec way) { return place(p.rest + way, false) - place(p.rest - way, false); };
      const Vec x = over({.5f * step, 0, 0}), y = over({0, .5f * step, 0}), w = over({0, 0, .5f * step});
      grown += std::clamp(dot(x, cross(y, w)) / (step * step * step), .5f, 2.f);
    }
    m.volume *= std::clamp(grown / static_cast<float>(m.path.size()), .95f, 1.6f);
    for (auto& p : m.path) p.rest = place(p.rest);
    if (norm(m.dome) > 0) m.dome = place(m.dome);
  }
  // Where a muscle holds on to a bone, it goes with that bone alone.
  for (const auto& g : grips(usual)) {
    const Bone& b = usual.bones[static_cast<std::size_t>(g.bone)];
    if (g.above > 6) continue;
    const bool twin = !is_middle_or_left(b), right = twin || (b.role.flank == Flank::middle && g.rest.x < 0 && std::abs(b.distance(flip(g.rest))) < g.above + 1);  // some bones of the skull have a half each
    const Role role = twin ? other_side(b.role) : b.role;
    const auto k = std::ranges::find_if(known, [&](const Known& x) { return x.bone->role == role; });
    auto& path = body.muscles[static_cast<std::size_t>(g.muscle)].path;
    if (k != known.end()) (g.end ? path.back() : path.front()).rest = right ? flip(k->twin->apply(flip(g.rest))) : k->twin->apply(g.rest);
  }
  // Between ribs and pelvis no bone says where the wall of the belly is: it lies right under the fat, as in the scan.
  constexpr float over = 13;                                         // from the skin to the middle of the straight muscle, mm
  const auto front = [&](Vec p) {
    float sum = 0, weight = 0;
    for (std::size_t v = 0; v + 2 < other.size(); v += 3) {
      const float dx = other[v] - p.x, dy = other[v + 1] - p.y, d = dx * dx + dy * dy;
      if (d > 900 || other[v + 2] < p.z - 5) continue;
      const float w = 1 / (d + 9); sum += w * other[v + 2]; weight += w;
    }
    return weight > 0 ? sum / weight : p.z + over;
  };
  for (auto& m : body.muscles) {
    const bool straight = m.name.starts_with("rectus abdominis");
    if (straight) { m.flat = 12; m.slack = std::max(m.slack, 12.f); }   // 10.3 mm in men against 8.7, by ultrasound
    if (m.name.ends_with(" R") || !(straight || m.name.starts_with("external oblique"))) continue;
    for (auto& p : m.path) {
      if (p.joint == 0) continue;                                    // held by the pelvis
      const float share = straight ? 1.f : std::clamp((105 - p.rest.x) / 45, 0.f, 1.f);
      p.rest.z += share * std::clamp(front(p.rest) - over - p.rest.z, 0.f, 25.f);
    }
  }
  // The right half of the table is the mirror of the left, and stays so: some bones of the skull are not that even.
  for (const auto& m : body.muscles)
    if (const auto twin = std::ranges::find(body.muscles, m.name + " R", &Muscle::name); twin != body.muscles.end()) {
      twin->volume = m.volume;
      for (std::size_t i = 0; i < m.path.size(); ++i) twin->path[i].rest = flip(m.path[i].rest);
    }
  for (auto& h : body.hinges) h.centre = place(h.centre);
  for (auto& f : body.fine) f.centre = place(f.centre);
  for (auto& c : body.calm) c.centre = place(c.centre);
  for (auto& d : body.depots) d.centre = place(d.centre);
  for (auto& s : body.sheets) { s.from = place(s.from); s.to = place(s.to); }
  body.soft.clear();                                                 // the glands of the breast belong to the scan
  const auto with = [&](Part part, Vec p) { const auto* t = mould.find(left(part)); return t ? t->apply(p) : place(p); };
  const Places was = usual.at;
  body.at = {with(Part::femur, was.hip), with(Part::femur, was.knee), with(Part::humerus, was.shoulder), with(Part::humerus, was.elbow),
             with(Part::collar, was.collar), with(Part::collar, was.tip), with(Part::blade, was.corner), place(was.chest),
             with(Part::skull, was.eye), with(Part::skull, was.nose), with(Part::jaw, was.mouth), with(Part::jaw, was.chin)};
  body.at.chest.x = body.at.nose.x = body.at.mouth.x = body.at.chin.x = 0;
  return body;
}
}  // namespace rengine::lsg::living
