#include "rengine/lsg/bone_sizes.hpp"

#include "living_places.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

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

constexpr auto kNames = std::to_array<std::string_view>({
  "sp0", "sp1", "sp2", "sp3", "sp4", "sp5", "sp6", "sp7", "sp8", "sp9", "sp10", "sp11", "sp12", "sp13", "sp14", "sp15", "sp16", "sp17", "sp18", "sp19", "sp20", "sp21", "sp22", "sp23",
  "sac", "stern", "rib0", "rib1", "rib2", "rib3", "rib4", "rib5", "rib6", "rib7", "rib8", "rib9", "rib10", "rib11", "cost0", "cost1", "cost2", "cost3", "cost4", "cost5", "cost6",
  "cl", "sc", "h", "rad", "ul", "scaph", "lunat", "triq", "pisi", "trapm", "trapd", "capit", "hamat", "mc0", "mc1", "mc2", "mc3", "mc4",
  "f01", "f02", "f11", "f12", "f13", "f21", "f22", "f23", "f31", "f32", "f33", "f41", "f42", "f43",
  "fem", "pat", "tib", "fib", "talus", "calc", "navic", "cuboi", "cune1", "cune2", "cune3", "mt1", "mt2", "mt3", "mt4", "mt5",
  "toe11", "toe12", "toe21", "toe22", "toe23", "toe31", "toe32", "toe33", "toe41", "toe42", "toe43", "toe51", "toe52", "toe53",
  "front", "occ", "sphen", "ethm", "vomer", "jaw", "par", "temp", "zyg", "max", "nas", "lac", "pal", "con",
  "tu0", "tu1", "tu2", "tu3", "tu4", "tu5", "tu6", "tu7", "tu8", "tu9", "tu10", "tu11", "tu12", "tu13", "tl0", "tl1", "tl2", "tl3", "tl4", "tl5", "tl6", "tl7", "tl8", "tl9", "tl10", "tl11", "tl12", "tl13"});
constexpr std::size_t kKinds = kNames.size();

bool of_limb(Part p) { return p == Part::femur || p == Part::tibia || p == Part::humerus || p == Part::ulna; }
bool lower_tooth(Role r) { return r.part == Part::tooth && r.number >= 50; }

Affine then(const Affine& first, const Affine& next) {
  Affine out;
  for (std::size_t i = 0; i < 3; ++i) out.row[i] = first.row[0] * next.row[i].x + first.row[1] * next.row[i].y + first.row[2] * next.row[i].z;
  out.move = next.apply(first.move);
  return out;
}
// About a place, along three ways square to each other.
Affine along(Vec at, const std::array<Vec, 3>& way, BoneSize k, Vec push = {}) {
  Affine out;
  const auto part = [&](float Vec::*axis) {
    const Vec sum = way[0] * ((k.length - 1) * (way[0].*axis)) + way[1] * ((k.width - 1) * (way[1].*axis)) + way[2] * ((k.depth - 1) * (way[2].*axis));
    return Vec{sum.x + (axis == &Vec::x), sum.y + (axis == &Vec::y), sum.z + (axis == &Vec::z)};
  };
  out.row = {part(&Vec::x), part(&Vec::y), part(&Vec::z)};
  out.move = at + push - Vec{dot(out.row[0], at), dot(out.row[1], at), dot(out.row[2], at)};
  return out;
}
Affine grown(Vec at, BoneSize k) { return along(at, {{{0, 1, 0}, {1, 0, 0}, {0, 0, 1}}}, k); }
std::array<Vec, 3> frame(Vec from, Vec to, Vec aside) {
  const Vec e = unit(to - from), s = unit(aside - e * dot(aside, e));
  return {e, s, cross(e, s)};
}
Affine mirrored(Affine a) {
  a.row[0].y *= -1; a.row[0].z *= -1; a.row[1].x *= -1; a.row[2].x *= -1; a.move.x *= -1;
  return a;
}
// The two ends along the longest side of its box, the one nearer to a place first. The box has two cells of air.
std::array<Vec, 2> ends(const Bone& b, Vec near) {
  const float half = .5f * static_cast<float>(b.size[0] - 1) * b.cell - 2 * b.cell;
  const Vec p = b.middle + b.axes[0] * half, q = b.middle - b.axes[0] * half;
  if (norm(p - near) < norm(q - near)) return {p, q};
  return {q, p};
}
BoneSize operator*(BoneSize a, BoneSize b) { return {a.length * b.length, a.width * b.width, a.depth * b.depth}; }
}  // namespace

std::span<const BoneKind> bone_kinds() {
  static const std::vector<BoneKind> all = [] {
    std::vector<BoneKind> out;
    for (std::size_t i = 0; i < kKinds; ++i) {
      const std::string name(kNames[i]);
      Role a, b;
      if (name == "par" || name == "temp" || name == "zyg" || name == "max" || name == "nas" || name == "lac" || name == "pal" || name == "con") { a = role_of(name + "A"); b = role_of(name + "B"); }
      else {
        a = role_of(name);
        const Part p = a.part;
        if (p != Part::vertebra && p != Part::sacrum && p != Part::breastbone && !of_skull(p)) a.flank = Flank::left;
        b = other_side(a);
      }
      out.push_back({kNames[i], a, b, !of_limb(a.part)});
    }
    return out;
  }();
  return all;
}
int kind_of(Role r) noexcept {
  const auto all = bone_kinds();
  const auto it = std::ranges::find_if(all, [&](const BoneKind& k) { return k.role == r || k.other == r; });
  return it == all.end() ? -1 : static_cast<int>(it - all.begin());
}
bool SizeGenes::usual() const noexcept {
  return head.usual() && jaw.usual() && girdle.usual() && hand.usual() && foot.usual() && std::ranges::all_of(bone, &BoneSize::usual);
}

Vec Affine::apply(Vec p) const noexcept { return Vec{dot(row[0], p), dot(row[1], p), dot(row[2], p)} + move; }
Affine Affine::undone() const noexcept {
  const Vec a = cross(row[1], row[2]), b = cross(row[2], row[0]), c = cross(row[0], row[1]);
  const float k = 1 / dot(row[0], a);
  Affine out;
  out.row = {{{a.x * k, b.x * k, c.x * k}, {a.y * k, b.y * k, c.y * k}, {a.z * k, b.z * k, c.z * k}}};
  out.move = Vec{dot(out.row[0], move), dot(out.row[1], move), dot(out.row[2], move)} * -1.f;
  return out;
}

// 0 pelvis, spine, ribs and limbs; 1 to 3 are free; 4 the head, 5 and 6 the feet, 7 and 8 the toes, 9 and on the joints of the hands.
int Sizes::zone(int j) const noexcept {
  if (j == kHead) return 4;
  if (j == 3 || j == 8) return j == 3 ? 5 : 6;
  if (j == kToes || j == kToes + 1) return 7 + j - kToes;
  return j >= kHand && j < kToes ? 9 + j - kHand : 0;
}

Sizes::Sizes(const Body& usual, SizeGenes genes) : body_{&usual}, g_{std::move(genes)}, tip_{usual.at.tip} {
  g_.bone.resize(kKinds);
  usual_ = g_.usual();
  if (usual_) return;
  const auto& bones = usual.bones;
  way_.resize(bones.size());
  const auto own = [&](Role r) { const int k = kind_of(r); return k < 0 ? BoneSize{} : g_.bone[z(k)]; };
  const auto index = [&](Role r) { return static_cast<std::size_t>(&need_bone(bones, r) - bones.data()); };
  const auto set = [&](Role r, const Affine& a) { way_[index(r)].to = a; };
  // The jaw turns on its hinge: it grows forward from there, and down from the row of teeth.
  const Bone& jaw = need_bone(bones, middle(Part::jaw));
  hinge_.y = -1e9f; chin_ = -1e9f; bite_ = need_bone(bones, middle(Part::tooth, 50)).middle.y;
  for (int i = 0; i < jaw.size[0]; ++i) for (int j = 0; j < jaw.size[1]; ++j) for (int k = 0; k < jaw.size[2]; ++k) {
    const Vec v = jaw.corner + Vec{static_cast<float>(i), static_cast<float>(j), static_cast<float>(k)} * jaw.cell, p = jaw.middle + jaw.axes[0] * v.x + jaw.axes[1] * v.y + jaw.axes[2] * v.z;
    if (jaw.distance(p) > 0) continue;
    if (p.y > hinge_.y) hinge_ = p;
    chin_ = std::max(chin_, p.z);
  }
  // Bones about their middle.
  for (std::size_t i = 0; i < bones.size(); ++i) {
    const Role r = bones[i].role; BoneSize k = own(r);
    switch (r.part) {
      case Part::vertebra: k.length = 1; [[fallthrough]];          // the trunk makes it higher, with all that is above
      case Part::sacrum: case Part::breastbone: case Part::kneecap: case Part::carpal: case Part::tarsal:
      case Part::skull: case Part::vault: case Part::tooth: way_[i].to = grown(bones[i].middle, k); break;
      default: break;
    }
    way_[i].jaw = r.part == Part::jaw || lower_tooth(r);
  }
  const Places& at = usual.at;
  // A rib swings out from its joint with the spine, and its cartilage goes with it.
  for (int n = 0; n < kHumanPlan.ribs; ++n) {
    const Bone& rib = need_bone(bones, left(Part::rib, n));
    const Affine with = grown(ends(rib, need_bone(bones, middle(Part::vertebra, kHumanPlan.vertebra_of(n))).middle)[0], own(rib.role));
    set(rib.role, with);
    if (n < kHumanPlan.cartilages) { const Bone& c = need_bone(bones, left(Part::cartilage, n)); set(c.role, then(grown(c.middle, own(c.role)), with)); }
  }
  // The blade grows about the shoulder, and the outer end of the collar bone stays on it.
  const BoneSize blade = g_.girdle * own(left(Part::blade)), bar = g_.girdle * own(left(Part::collar));
  collar_ = bar.length;
  const Affine wing = grown(at.shoulder, blade);
  set(left(Part::blade), wing);
  tip_ = wing.apply(at.tip);
  {
    const auto way = frame(at.collar, at.tip, {0, 1, 0});
    const Vec slip = tip_ - at.tip; const float reach = norm(at.tip - at.collar);
    Affine a = along(at.collar, way, {1, bar.width, bar.depth});
    a.row[0] = a.row[0] + way[0] * (slip.x / reach); a.row[1] = a.row[1] + way[0] * (slip.y / reach); a.row[2] = a.row[2] + way[0] * (slip.z / reach);
    a.move = a.move - slip * (dot(way[0], at.collar) / reach);
    set(left(Part::collar), a);
  }
  // Long bones across their axis; radius and fibula have a length of their own beside the other bone.
  for (const Part p : {Part::femur, Part::tibia, Part::fibula, Part::humerus, Part::radius, Part::ulna}) {
    const Bone& b = need_bone(bones, left(p));
    const auto e = ends(b, {b.middle.x, b.middle.y + 400, b.middle.z});
    BoneSize k = own(b.role);
    if (of_limb(p)) k.length = 1;
    set(b.role, along(b.middle, frame(e[0], e[1], {1, 0, 0}), k));
  }
  // Rays of hand and foot.
  const auto rays = [&](Part root, Part link, int first, Vec from, Vec aside, const Affine& whole, const auto& joint_of) {
    for (int n = 0; n < 5; ++n) {
      std::vector<const Bone*> chain{&need_bone(bones, left(root, n + first))};
      for (int l = 1; l <= 3; ++l) if (const Bone* b = find_bone(bones, left(link, n, l))) chain.push_back(b);
      Vec push{}, start = ends(*chain[0], from)[0];
      for (std::size_t i = 0; i < chain.size(); ++i) {
        const auto e = ends(*chain[i], start);
        const Vec stop = i + 1 < chain.size() ? (e[1] + ends(*chain[i + 1], e[1])[0]) * .5f : e[1];
        const BoneSize k = own(chain[i]->role);
        const Affine a = then(along(start, frame(start, stop, aside), k, push), whole);
        way_[static_cast<std::size_t>(chain[i] - bones.data())].to = a;
        const int joint = chain[i]->joint, above = joint_of(n, static_cast<int>(i));
        if (above >= 0) knuckle_.push_back({joint, above, start, a.apply(start)});
        push = push + (stop - start) * (k.length - 1); start = stop;
      }
    }
  };
  const auto low_end = [&](Part p) { const Bone& b = need_bone(bones, left(p)); return ends(b, {b.middle.x, b.middle.y - 400, b.middle.z})[0]; };
  const Vec wrist = (low_end(Part::radius) + low_end(Part::ulna)) * .5f, ankle = low_end(Part::tibia);
  Vec knuckles{}, ball{};
  for (int n = 1; n < 5; ++n) knuckles = knuckles + ends(need_bone(bones, left(Part::finger, n, 1)), wrist)[0] * .25f;
  for (int n = 0; n < 5; ++n) ball = ball + ends(need_bone(bones, left(Part::toe, n, 1)), ankle)[0] * .2f;
  const Vec across = need_bone(bones, left(Part::finger, 1, 1)).middle - need_bone(bones, left(Part::finger, 4, 1)).middle;
  const Affine hand = along(wrist, frame(wrist, knuckles, across), g_.hand), foot = along(ankle, frame(ankle, {ball.x, ankle.y, ball.z}, {1, 0, 0}), g_.foot);
  for (std::size_t i = 0; i < bones.size(); ++i) if (bones[i].role.flank == Flank::left) {
    if (bones[i].role.part == Part::carpal) way_[i].to = then(way_[i].to, hand);
    if (bones[i].role.part == Part::tarsal) way_[i].to = then(way_[i].to, foot);
  }
  rays(Part::metacarpal, Part::finger, 0, wrist, across, hand, [](int n, int i) { return n == 0 ? (i == 0 ? kHand : kHand + i) : i == 0 ? -1 : i == 1 ? kHand : kHand + 3 * n + i - 1; });
  // The toes turn as one, about the middle of the ball of the foot.
  rays(Part::metatarsal, Part::toe, 0, ankle, {1, 0, 0}, foot, [](int, int i) { return i == 1 ? 3 : -1; });
  Knuckle toes{kToes, 3, {}, {}}; int count = 0;
  for (const auto& k : knuckle_) if (k.joint == kToes) { toes.was = toes.was + k.was; toes.now = toes.now + k.now; ++count; }
  std::erase_if(knuckle_, [](const Knuckle& k) { return k.joint == kToes; });
  toes.was = toes.was * (1.f / static_cast<float>(count)); toes.now = toes.now * (1.f / static_cast<float>(count));
  knuckle_.push_back(toes);

  // The other side is the mirror.
  for (std::size_t i = 0; i < bones.size(); ++i)
    if (bones[i].role.flank == Flank::right) if (const Bone* twin = find_bone(bones, other_side(bones[i].role))) way_[i].to = mirrored(way_[static_cast<std::size_t>(twin - bones.data())].to);
  const Affine same;
  for (auto& w : way_) {
    for (std::size_t k = 0; k < 3; ++k) w.on |= norm(w.to.row[k] - same.row[k]) > 1e-6f;
    w.on |= norm(w.to.move) > 1e-3f || (w.jaw && !(g_.jaw * own(middle(Part::jaw))).usual());
  }
  // The flesh of every zone, and the bones it may follow.
  of_zone_.resize(9 + 32); moves_.resize(of_zone_.size());
  for (std::size_t i = 0; i < bones.size(); ++i) {
    const Part p = bones[i].role.part;
    if (p == Part::chest_wall || p == Part::tooth || p == Part::sesamoid || bones[i].deep) continue;
    const auto n = z(zone(bones[i].joint));
    of_zone_[n].push_back(static_cast<int>(i));
    if (way_[i].on) moves_[n] = true;
    if (way_[i].on && (p == Part::rib || p == Part::cartilage || p == Part::breastbone)) cage_ = true;
  }
  // What is firm but has no gene goes as the flesh around it.
  for (std::size_t i = 0; i < bones.size(); ++i)
    if (kind_of(bones[i].role) < 0 && bones[i].role.part != Part::chest_wall && bones[i].role.part != Part::ilium) {
      way_[i].to.move = soft(bones[i].joint, bones[i].middle) - bones[i].middle;
      way_[i].on = norm(way_[i].to.move) > 1e-3f;
    }
  for (auto& w : way_) w.back = w.to.undone();
}

Vec Sizes::bitten(Vec p) const noexcept {
  const BoneSize k = g_.jaw * g_.bone[z(kind_of(middle(Part::jaw)))];
  const float t = std::clamp((p.z - hinge_.z) / (chin_ - hinge_.z), 0.f, 1.f);
  return {p.x * std::lerp(1.f, k.width, t), p.y < bite_ ? bite_ + (p.y - bite_) * k.length : p.y, hinge_.z + (p.z - hinge_.z) * k.depth};
}
Vec Sizes::unbitten(Vec p) const noexcept {
  const BoneSize k = g_.jaw * g_.bone[z(kind_of(middle(Part::jaw)))];
  const float w = hinge_.z + (p.z - hinge_.z) / k.depth, t = std::clamp((w - hinge_.z) / (chin_ - hinge_.z), 0.f, 1.f);
  return {p.x / std::lerp(1.f, k.width, t), p.y < bite_ ? bite_ + (p.y - bite_) / k.length : p.y, w};
}
Vec Sizes::bone(std::size_t i, Vec p) const noexcept { p = way_[i].to.apply(p); return way_[i].jaw ? bitten(p) : p; }
Vec Sizes::undo(std::size_t i, Vec p) const noexcept { return way_[i].back.apply(way_[i].jaw ? unbitten(p) : p); }
Vec Sizes::head(Vec p) const noexcept { return {neck_.x + (p.x - neck_.x) * g_.head.width, neck_.y + (p.y - neck_.y) * g_.head.length, neck_.z + (p.z - neck_.z) * g_.head.depth}; }
Vec Sizes::head_undo(Vec p) const noexcept { return {neck_.x + (p.x - neck_.x) / g_.head.width, neck_.y + (p.y - neck_.y) / g_.head.length, neck_.z + (p.z - neck_.z) / g_.head.depth}; }

// The nearest bones count most. Hands, feet and head have thin skin and are stretched as a whole; elsewhere flesh is
// carried by the surface of the bone and keeps its thickness.
Vec Sizes::soft(int joint, Vec p) const {
  if (usual_) return p;
  const auto n = z(zone(joint));
  if (!moves_[n]) return p;
  Vec sum{}; float all = 0, nearest = std::numeric_limits<float>::max();
  for (const int i : of_zone_[n]) {
    const Bone& b = body_->bones[z(i)];
    const Vec half{.5f * static_cast<float>(b.size[0]) * b.cell, .5f * static_cast<float>(b.size[1]) * b.cell, .5f * static_cast<float>(b.size[2]) * b.cell};
    const float least = norm(p - b.middle) - norm(half);
    if (least > 60 && least > 4 * nearest) continue;               // it would count for less than one in fifty
    Vec out; const float d = b.distance(p, &out);
    nearest = std::min(nearest, std::max(d, 6.f));
    const float weight = 1 / std::pow(std::max(d, 0.f) * std::max(d, 0.f) + 60, 1.5f);
    all += weight;
    if (!way_[z(i)].on) continue;
    const Vec at = n == 0 ? p - out * std::max(d, 0.f) : p;
    sum = sum + (bone(z(i), at) - at) * weight;
  }
  return all > 0 ? p + sum * (1 / all) : p;
}
}  // namespace rengine::lsg::living
