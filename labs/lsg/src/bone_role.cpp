#include "rengine/lsg/living_body.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <stdexcept>

namespace rengine::lsg::living {
namespace {
struct Kind { std::string_view name; Part part; };                 // the rest of the name is a number
constexpr std::array kCounted{
  Kind{"sp", Part::vertebra}, Kind{"disc", Part::disc}, Kind{"rib", Part::rib}, Kind{"cost", Part::cartilage}, Kind{"tu", Part::tooth}, Kind{"tl", Part::tooth},
  Kind{"mc", Part::metacarpal}, Kind{"mt", Part::metatarsal}};
constexpr std::array kSingle{
  Kind{"front", Part::vault}, Kind{"occ", Part::vault}, Kind{"parA", Part::vault}, Kind{"parB", Part::vault}, Kind{"jaw", Part::jaw},
  Kind{"tempA", Part::skull}, Kind{"tempB", Part::skull}, Kind{"sphen", Part::skull}, Kind{"ethm", Part::skull}, Kind{"zygA", Part::skull}, Kind{"zygB", Part::skull},
  Kind{"maxA", Part::skull}, Kind{"maxB", Part::skull}, Kind{"nasA", Part::skull}, Kind{"nasB", Part::skull}, Kind{"lacA", Part::skull}, Kind{"lacB", Part::skull},
  Kind{"palA", Part::skull}, Kind{"palB", Part::skull}, Kind{"conA", Part::skull}, Kind{"conB", Part::skull}, Kind{"vomer", Part::skull},
  Kind{"sac", Part::sacrum}, Kind{"hyoid", Part::hyoid}, Kind{"stern", Part::breastbone},
  Kind{"cl", Part::collar}, Kind{"sc", Part::blade}, Kind{"h", Part::humerus}, Kind{"rad", Part::radius}, Kind{"ul", Part::ulna},
  Kind{"scaph", Part::carpal}, Kind{"lunat", Part::carpal}, Kind{"triq", Part::carpal}, Kind{"pisi", Part::carpal},
  Kind{"trapm", Part::carpal}, Kind{"trapd", Part::carpal}, Kind{"capit", Part::carpal}, Kind{"hamat", Part::carpal},
  Kind{"ilium", Part::ilium}, Kind{"fem", Part::femur}, Kind{"pat", Part::kneecap}, Kind{"tib", Part::tibia}, Kind{"fib", Part::fibula},
  Kind{"talus", Part::tarsal}, Kind{"calc", Part::tarsal}, Kind{"navic", Part::tarsal}, Kind{"cuboi", Part::tarsal},
  Kind{"cune1", Part::tarsal}, Kind{"cune2", Part::tarsal}, Kind{"cune3", Part::tarsal}};
constexpr std::array<std::string_view, 34> kWords{
  "none", "skull", "vault of the skull", "jaw", "tooth", "vertebra", "disc", "sacrum", "hyoid", "rib", "cartilage of rib", "breastbone", "wall of the chest", "collar bone",
  "shoulder blade", "humerus", "radius", "ulna", "wrist bone", "metacarpal", "finger", "ilium", "femur", "kneecap", "tibia", "fibula", "tarsal", "metatarsal", "toe", "sesamoid", "meniscus", "eye", "bone of the ear", "cartilage of the throat"};
}  // namespace

Role role_of(std::string_view name) {
  const auto full = name;
  Role r;
  if (name.ends_with('L') || name.ends_with('R')) { r.flank = name.back() == 'L' ? Flank::left : Flank::right; name.remove_suffix(1); }
  for (const auto& k : kSingle) if (name == k.name) {              // several of one part, as in the wrist, count in the order of the list
    r.part = k.part;
    r.number = static_cast<std::uint8_t>(std::ranges::count(kSingle.begin(), std::ranges::find(kSingle, k.name, &Kind::name), k.part, &Kind::part));
    return r;
  }
  const auto digits = [&](std::string_view text) {
    int n = -1;
    const auto end = text.data() + text.size();
    return !text.empty() && std::from_chars(text.data(), end, n).ptr == end && n >= 0 && n < 100 ? n : -1;
  };
  for (const auto& k : kCounted) if (name.starts_with(k.name)) if (const int n = digits(name.substr(k.name.size())); n >= 0) {
    r.part = k.part; r.number = static_cast<std::uint8_t>(k.part == Part::metatarsal ? n - 1 : k.name == "tl" ? n + 50 : n);
    return r;
  }
  // f23: finger 2, link 3. toe23: the second toe, link 3.
  for (const bool toe : {false, true}) if (name.starts_with(toe ? "toe" : "f")) if (const int n = digits(name.substr(toe ? 3 : 1)); n > 0 && n % 10 > 0) {
    r.part = toe ? Part::toe : Part::finger; r.number = static_cast<std::uint8_t>(n / 10 - (toe ? 1 : 0)); r.link = static_cast<std::uint8_t>(n % 10);
    return r;
  }
  throw std::invalid_argument("bones: unknown bone " + std::string(full));
}

std::string words(Role r) {
  const auto at = static_cast<std::size_t>(r.part);
  std::string out(kWords.at(at));
  out += " " + std::to_string(r.number + 1);
  if (r.link) out += " link " + std::to_string(r.link);
  return out + (r.flank == Flank::left ? ", left" : r.flank == Flank::right ? ", right" : "");
}

const Bone* find_bone(std::span<const Bone> bones, Role role) noexcept {
  const auto it = std::ranges::find(bones, role, &Bone::role);
  return it == bones.end() ? nullptr : &*it;
}
const Bone& need_bone(std::span<const Bone> bones, Role role) {
  const Bone* b = find_bone(bones, role);
  if (!b) throw std::invalid_argument("the body has no " + words(role));
  return *b;
}

void check_plan(const Plan& plan, std::span<const Bone> half) {
  const auto count = [&](Part part, Flank flank, int wanted) {
    for (int i = 0; i < wanted; ++i) (void)need_bone(half, {part, static_cast<std::uint8_t>(i), static_cast<std::uint8_t>(part == Part::finger || part == Part::toe ? 1 : 0), flank});
    for (const auto& b : half) if (b.role.part == part && b.role.number >= wanted) throw std::invalid_argument("this kind of body has no " + words(b.role));
  };
  count(Part::vertebra, Flank::middle, plan.vertebrae());
  count(Part::rib, Flank::left, plan.ribs); count(Part::cartilage, Flank::left, plan.cartilages);
  count(Part::finger, Flank::left, plan.fingers); count(Part::toe, Flank::left, plan.toes);
  for (const Part p : {Part::ilium, Part::femur, Part::tibia, Part::fibula, Part::kneecap, Part::humerus, Part::radius, Part::ulna, Part::collar, Part::blade}) (void)need_bone(half, left(p));
  for (const Part p : {Part::sacrum, Part::breastbone, Part::jaw}) (void)need_bone(half, middle(p));
}
}  // namespace rengine::lsg::living
