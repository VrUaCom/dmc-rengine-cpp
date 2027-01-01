#include "rengine/lsg/living_genome.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <unordered_map>

namespace rengine::lsg::dna {
namespace {
struct Row { Gene gene; Range human; };
struct Group { Region region; std::string_view name, muscles, fat; };    // name: as the tables of the body write it
constexpr std::array kGroups{
  Group{Region::arms, "arms", "arms.muscle", "arms.fat"}, Group{Region::back, "back", "back.muscle", "back.fat"},
  Group{Region::belly, "belly", "belly.muscle", "belly.fat"}, Group{Region::breath, "breath", "breath.muscle", "breath.fat"},
  Group{Region::calf, "calf", "calf.muscle", "calf.fat"}, Group{Region::breast, "chest", "chest.muscle", "chest.fat"},
  Group{Region::eyes, "eyes", "eyes.muscle", "eyes.fat"}, Group{Region::feet, "feet", "feet.muscle", "feet.fat"},
  Group{Region::forearms, "forearms", "forearms.muscle", "forearms.fat"}, Group{Region::glutes, "glutes", "glutes.muscle", "glutes.fat"},
  Group{Region::hamstrings, "hamstrings", "hamstrings.muscle", "hamstrings.fat"}, Group{Region::hands, "hands", "hands.muscle", "hands.fat"},
  Group{Region::head, "head", "head.muscle", "head.fat"}, Group{Region::hip, "hip", "hip.muscle", "hip.fat"},
  Group{Region::inner_thigh, "inner thigh", "inner thigh.muscle", "inner thigh.fat"}, Group{Region::ligaments, "ligaments", "ligaments.muscle", "ligaments.fat"},
  Group{Region::nape, "neck", "neck.muscle", "neck.fat"}, Group{Region::pelvic_floor, "pelvic floor", "pelvic floor.muscle", "pelvic floor.fat"},
  Group{Region::quadriceps, "quadriceps", "quadriceps.muscle", "quadriceps.fat"}, Group{Region::shin, "shin", "shin.muscle", "shin.fat"},
  Group{Region::shoulders, "shoulders", "shoulders.muscle", "shoulders.fat"}, Group{Region::throat, "throat", "throat.muscle", "throat.fat"}};

constexpr Range kLength{.7f, 1.4f, 1}, kShaft{.6f, 1.6f, 1}, kMuscle{.5f, 1.8f, 1}, kFat{.3f, 3, 1}, kBreath{0, 1.5f, 1};
std::vector<Row> make_rows() {
  using enum Layer; using enum Trait; using enum Unit; using enum Cost;
  std::vector<Row> rows{
    {{GeneId::thigh_length, "thigh.length", bone, Region::thigh, length, ratio, pack, false}, kLength},
    {{GeneId::thigh_shaft, "thigh.shaft", bone, Region::thigh, shaft, ratio, pack, false}, kShaft},
    {{GeneId::thigh_knee, "thigh.knee", bone, Region::thigh, end, ratio, pack, false}, {.8f, 1.3f, 1}},
    {{GeneId::shank_length, "shank.length", bone, Region::shank, length, ratio, pack, false}, kLength},
    {{GeneId::shank_shaft, "shank.shaft", bone, Region::shank, shaft, ratio, pack, false}, kShaft},
    {{GeneId::upper_arm_length, "upper arm.length", bone, Region::upper_arm, length, ratio, pack, false}, kLength},
    {{GeneId::upper_arm_shaft, "upper arm.shaft", bone, Region::upper_arm, shaft, ratio, pack, false}, kShaft},
    {{GeneId::forearm_length, "forearm.length", bone, Region::forearm, length, ratio, pack, false}, kLength},
    {{GeneId::forearm_shaft, "forearm.shaft", bone, Region::forearm, shaft, ratio, pack, false}, kShaft},
    {{GeneId::loin_length, "loin.length", bone, Region::loin, length, ratio, pack, false}, kLength},
    {{GeneId::chest_length, "chest.length", bone, Region::chest, length, ratio, pack, false}, kLength},
    {{GeneId::neck_length, "neck.length", bone, Region::neck, length, ratio, pack, false}, kLength},
    {{GeneId::chest_width, "chest.width", bone, Region::chest, width, ratio, pack, false}, kLength},
    {{GeneId::chest_depth, "chest.depth", bone, Region::chest, depth, ratio, pack, false}, kLength},
    {{GeneId::pelvis_width, "pelvis.width", bone, Region::pelvis, width, ratio, pack, false}, kLength},
    {{GeneId::bone_size, "bones", bone, Region::whole, size, millimetre, frame, false}, {-2, 4, 0}},
    {{GeneId::muscle_size, "muscles", muscle, Region::whole, size, ratio, frame, false}, kMuscle},
    {{GeneId::fat_size, "fat", fat, Region::whole, size, ratio, frame, false}, {.2f, 3, 1}},
    {{GeneId::definition, "definition", fat, Region::whole, Trait::definition, share, frame, false}, {0, 1, 0}},
    {{GeneId::breath_chest, "breath.chest", breath, Region::chest, motion, ratio, frame, false}, kBreath},
    {{GeneId::breath_belly, "breath.belly", breath, Region::loin, motion, ratio, frame, false}, kBreath},
    {{GeneId::fat_inner, "inner fat", fat, Region::belly, size, share, pack, false}, {0, 1, 0}},
    {{GeneId::skin_tension, "skin.tension", skin, Region::whole, tension, ratio, frame, false}, {0, 2, 1}},
    {{GeneId::pec_gap, "chest hold.gap", muscle, Region::breast, Trait::place, millimetre, pack, false}, {-8, 32, 0}},
    {{GeneId::pec_low, "chest hold.low", muscle, Region::breast, Trait::end, millimetre, pack, false}, {-30, 30, 0}},
    {{GeneId::pec_high, "chest hold.high", muscle, Region::breast, Trait::end, millimetre, pack, false}, {-30, 25, 0}},
    {{GeneId::pec_arm, "chest hold.arm", muscle, Region::breast, Trait::length, millimetre, pack, false}, {-25, 25, 0}},
    {{GeneId::breast_size, "breast.size", fat, Region::chest, Trait::size, ratio, pack, false}, {.1f, 2.2f, 1}},
    {{GeneId::breast_depth, "breast.depth", fat, Region::chest, Trait::depth, ratio, pack, false}, {.6f, 1.4f, 1}},
    {{GeneId::breast_width, "breast.width", fat, Region::chest, Trait::width, ratio, pack, false}, {.8f, 1.3f, 1}},
    {{GeneId::breast_gap, "breast.gap", fat, Region::chest, Trait::place, millimetre, pack, false}, {-15, 30, 0}},
    {{GeneId::breast_lift, "breast.lift", fat, Region::chest, Trait::place, millimetre, pack, false}, {-35, 35, 0}},
    {{GeneId::breast_out, "breast.out", fat, Region::chest, Trait::aim, degree, pack, false}, {-20, 25, 0}},
    {{GeneId::breast_tilt, "breast.tilt", fat, Region::chest, Trait::aim, degree, pack, false}, {-30, 30, 0}},
    {{GeneId::breast_top, "breast.top", fat, Region::chest, Trait::shape, share, pack, false}, {-1, 1, 0}},
    {{GeneId::breast_sag, "breast.sag", fat, Region::chest, Trait::sag, share, pack, false}, {0, 1, 0}},
    {{GeneId::breast_apart, "breast.difference", fat, Region::chest, Trait::size, share, pack, false}, {-.6f, .6f, 0}},   // the right one so much greater than the left
    {{GeneId::buttock_depth, "buttock.depth", fat, Region::pelvis, Trait::depth, ratio, pack, false}, {.7f, 1.6f, 1}},
    {{GeneId::buttock_width, "buttock.width", fat, Region::pelvis, Trait::width, ratio, pack, false}, {.8f, 1.25f, 1}},
    {{GeneId::buttock_gap, "buttock.gap", fat, Region::pelvis, Trait::place, millimetre, pack, false}, {-15, 25, 0}},
    {{GeneId::buttock_lift, "buttock.lift", fat, Region::pelvis, Trait::place, millimetre, pack, false}, {-35, 35, 0}},
    {{GeneId::buttock_out, "buttock.out", fat, Region::pelvis, Trait::aim, degree, pack, false}, {-20, 35, 0}},
    {{GeneId::buttock_top, "buttock.top", fat, Region::pelvis, Trait::shape, share, pack, false}, {-1, 1, 0}},
    {{GeneId::buttock_sag, "buttock.sag", fat, Region::pelvis, Trait::sag, share, pack, false}, {0, 1, 0}},
    {{GeneId::buttock_hold, "buttock.hold", fat, Region::pelvis, Trait::end, millimetre, pack, false}, {-30, 30, 0}},
    {{GeneId::give_fat, "fat.softness", fat, Region::whole, Trait::softness, ratio, frame, false}, {.3f, 2.5f, 1}},
    {{GeneId::give_side, "fat.sideways", fat, Region::whole, Trait::softness, ratio, frame, false}, {.3f, 2.5f, 1}},
    {{GeneId::give_muscle, "muscle.stiffness", muscle, Region::whole, Trait::firmness, ratio, frame, false}, {.4f, 2.5f, 1}},
    {{GeneId::give_skin, "skin.stiffness", skin, Region::whole, Trait::firmness, ratio, frame, false}, {.3f, 2.5f, 1}},
    {{GeneId::give_damping, "damping", fat, Region::whole, Trait::firmness, ratio, frame, false}, {.4f, 2.5f, 1}},
    {{GeneId::firm_breast, "breast.firmness", fat, Region::chest, Trait::firmness, ratio, frame, false}, {.4f, 2.5f, 1}},
    {{GeneId::firm_buttock, "buttock.firmness", fat, Region::pelvis, Trait::firmness, ratio, frame, false}, {.4f, 2.5f, 1}},
    {{GeneId::skull_width, "skull.width", bone, Region::face, Trait::width, ratio, pack, false}, {.88f, 1.12f, 1}},
    {{GeneId::skull_height, "skull.height", bone, Region::face, Trait::length, ratio, pack, false}, {.85f, 1.15f, 1}},
    {{GeneId::skull_depth, "skull.depth", bone, Region::face, Trait::depth, ratio, pack, false}, {.85f, 1.15f, 1}},
    {{GeneId::face_length, "face.length", bone, Region::face, Trait::length, millimetre, pack, false}, {-10, 12, 0}},
    {{GeneId::forehead_depth, "forehead.depth", bone, Region::face, Trait::depth, millimetre, pack, false}, {-6, 6, 0}},
    {{GeneId::brow_depth, "brow.depth", bone, Region::face, Trait::depth, millimetre, pack, false}, {-4, 6, 0}},
    {{GeneId::eye_gap, "eye.gap", bone, Region::face, Trait::place, millimetre, pack, false}, {-4, 5, 0}},
    {{GeneId::eye_size, "eye.size", skin, Region::face, Trait::size, ratio, pack, false}, {.85f, 1.2f, 1}},
    {{GeneId::eye_tilt, "eye.tilt", skin, Region::face, Trait::aim, degree, pack, false}, {-8, 10, 0}},
    {{GeneId::cheekbone_width, "cheekbone.width", bone, Region::face, Trait::width, millimetre, pack, false}, {-6, 8, 0}},
    {{GeneId::cheek_fullness, "cheek.fullness", fat, Region::face, Trait::size, millimetre, pack, false}, {-6, 9, 0}},
    {{GeneId::jaw_width, "jaw.width", bone, Region::face, Trait::width, millimetre, pack, false}, {-9, 11, 0}},
    {{GeneId::chin_width, "chin.width", bone, Region::face, Trait::width, ratio, pack, false}, {.75f, 1.35f, 1}},
    {{GeneId::chin_depth, "chin.depth", bone, Region::face, Trait::depth, millimetre, pack, false}, {-7, 9, 0}},
    {{GeneId::nose_length, "nose.length", skin, Region::face, Trait::length, millimetre, pack, false}, {-5, 7, 0}},
    {{GeneId::nose_width, "nose.width", skin, Region::face, Trait::width, ratio, pack, false}, {.75f, 1.4f, 1}},
    {{GeneId::nose_depth, "nose.depth", skin, Region::face, Trait::depth, millimetre, pack, false}, {-6, 8, 0}},
    {{GeneId::nose_bridge, "nose.bridge", bone, Region::face, Trait::shape, millimetre, pack, false}, {-3, 4, 0}},
    {{GeneId::mouth_width, "mouth.width", skin, Region::face, Trait::width, ratio, pack, false}, {.8f, 1.25f, 1}},
    {{GeneId::lip_upper, "lip.upper", skin, Region::face, Trait::size, millimetre, pack, false}, {-2, 4, 0}},
    {{GeneId::lip_lower, "lip.lower", skin, Region::face, Trait::size, millimetre, pack, false}, {-2, 4, 0}},
    {{GeneId::lip_depth, "lip.depth", skin, Region::face, Trait::depth, millimetre, pack, false}, {-3, 5, 0}},
    {{GeneId::ear_size, "ear.size", skin, Region::face, Trait::size, ratio, pack, false}, {.8f, 1.25f, 1}},
    {{GeneId::ear_out, "ear.out", skin, Region::face, Trait::place, millimetre, pack, false}, {-4, 9, 0}}};
  for (const auto& g : kGroups) rows.push_back({{muscles_of(g.region), g.muscles, muscle, g.region, size, ratio, frame, true}, kMuscle});
  for (const auto& g : kGroups) rows.push_back({{fat_over(g.region), g.fat, fat, g.region, size, ratio, frame, true}, kFat});
#define MUSCLE(id, group, name) rows.push_back({{static_cast<GeneId>(id), name, muscle, Region::group, size, ratio, frame, true}, kMuscle});
#include "muscle_genes.inc"
#undef MUSCLE
  constexpr Range kSize{.5f, 2, 1};
  constexpr std::array traits{length, width, depth};
  constexpr std::array<std::array<std::string_view, 3>, 5> parts{{{"head.length", "head.width", "head.depth"}, {"lower jaw.length", "lower jaw.width", "lower jaw.depth"},
    {"girdle.length", "girdle.width", "girdle.depth"}, {"hand.length", "hand.width", "hand.depth"}, {"foot.length", "foot.width", "foot.depth"}}};
  for (int i = 0; i < 15; ++i)
    rows.push_back({{static_cast<GeneId>(300 + i), parts[static_cast<std::size_t>(i / 3)][static_cast<std::size_t>(i % 3)], bone, Region::bones, traits[static_cast<std::size_t>(i % 3)], ratio, pack, false}, kSize});
  rows.push_back({{GeneId::pelvis_length, "pelvis.length", bone, Region::pelvis, length, ratio, pack, false}, kLength});
  rows.push_back({{GeneId::pelvis_depth, "pelvis.depth", bone, Region::pelvis, depth, ratio, pack, false}, kLength});
  static const std::vector<std::string> bones = [] {
    std::vector<std::string> out;
    for (const auto& k : living::bone_kinds()) for (const char* axis : {".length", ".width", ".depth"}) out.push_back("bone " + std::string(k.name) + axis);
    return out;
  }();
  for (int i = 0; i < static_cast<int>(bones.size()); ++i)
    if (i % 3 || living::bone_kinds()[static_cast<std::size_t>(i / 3)].long_too)
      rows.push_back({{size_of(i / 3, i % 3), bones[static_cast<std::size_t>(i)], bone, Region::bones, traits[static_cast<std::size_t>(i % 3)], ratio, pack, false},
                      living::bone_kinds()[static_cast<std::size_t>(i / 3)].role.part == living::Part::vertebra && i % 3 == 0 ? Range{.7f, 1.4f, 1} : kSize});
  std::ranges::sort(rows, {}, [](const Row& r) { return r.gene.id; });
  return rows;
}
const std::vector<Gene>& table() {
  static const std::vector<Gene> all = [] { std::vector<Gene> out; for (const auto& r : make_rows()) out.push_back(r.gene); return out; }();
  return all;
}

std::int32_t in_steps(const Gene& gene, float value) noexcept { return static_cast<std::int32_t>(std::lround(value / step(gene.unit))); }
std::uint16_t checksum(std::span<const std::uint8_t> bytes) noexcept {   // CRC-16/CCITT
  unsigned c = 0xffff;
  for (const auto b : bytes) { c ^= static_cast<unsigned>(b) << 8; for (int k = 0; k < 8; ++k) c = (c << 1 ^ (c & 0x8000 ? 0x1021u : 0u)) & 0xffff; }
  return static_cast<std::uint16_t>(c);
}
constexpr std::string_view kLetters = "ACGT";
constexpr std::uint8_t kFormat = 1;
}  // namespace

std::span<const Gene> genes() noexcept { return table(); }
const Gene* find(GeneId id) noexcept {
  const auto& all = table();
  const auto it = std::ranges::lower_bound(all, id, {}, &Gene::id);
  return it != all.end() && it->id == id ? &*it : nullptr;
}
const Gene* find(std::string_view name) noexcept {
  static const auto names = [] { std::unordered_map<std::string_view, const Gene*> out; for (const auto& g : table()) out.emplace(g.name, &g); return out; }();
  const auto it = names.find(name);
  return it == names.end() ? nullptr : it->second;
}
float step(Unit unit) noexcept { return unit == Unit::millimetre ? .05f : unit == Unit::degree ? .5f : .005f; }

const Range* Species::range(GeneId id) const noexcept {
  const Gene* gene = find(id);
  if (!gene) return nullptr;
  const auto at = static_cast<std::size_t>(gene - table().data());
  return at < ranges.size() && ranges[at] ? &*ranges[at] : nullptr;
}
const Species& human() {
  static const Species one = [] { Species s{SpeciesId::human, "human", living::kHumanPlan, {}}; for (const auto& r : make_rows()) s.ranges.emplace_back(r.human); return s; }();
  return one;
}
const Species* find(SpeciesId id) noexcept { return id == SpeciesId::human ? &human() : nullptr; }

std::int32_t Genome::steps(GeneId id, Side side) const {
  const Range* range = species_->range(id);
  if (!range) throw std::out_of_range("the species has no such gene");
  for (const auto& l : loci_) if (l.gene == id && (l.side == Side::both || l.side == (side == Side::right ? Side::right : Side::left))) return l.steps;
  return in_steps(*find(id), range->normal);
}
float Genome::get(GeneId id, Side side) const { const auto n = steps(id, side); return static_cast<float>(n) * step(find(id)->unit); }

bool Genome::set(GeneId id, float value, Side side) {
  const Gene* gene = find(id);
  const Range* range = species_->range(id);
  if (!gene || !range || (side != Side::both && !gene->paired)) return false;
  const auto normal = in_steps(*gene, range->normal), now = in_steps(*gene, std::isfinite(value) ? std::clamp(value, range->low, range->high) : range->normal);
  const auto left = side == Side::right ? steps(id, Side::left) : now, right = side == Side::left ? steps(id, Side::right) : now;
  std::erase_if(loci_, [&](const Locus& l) { return l.gene == id; });
  auto at = std::ranges::lower_bound(loci_, id, {}, &Locus::gene);
  if (left == right) { if (left != normal) loci_.insert(at, {id, Side::both, left}); return true; }
  if (right != normal) at = loci_.insert(at, {id, Side::right, right});
  if (left != normal) loci_.insert(at, {id, Side::left, left});
  return true;
}

// A format number, the species, then for each locus: how much larger the number of its gene is than the one before together
// with the side, and the value in steps. Two bytes check the whole. Values are absolute, so a species may widen its ranges.
std::string Genome::strand() const {
  std::vector<std::uint8_t> bytes{kFormat};
  const auto put = [&](std::uint32_t n) { for (; n > 127; n >>= 7) bytes.push_back(static_cast<std::uint8_t>(n | 128)); bytes.push_back(static_cast<std::uint8_t>(n)); };
  put(static_cast<std::uint32_t>(species_->id));
  std::uint32_t last = 0;
  for (const auto& l : loci_) {
    const auto id = static_cast<std::uint32_t>(l.gene);
    put((id - last) << 2 | static_cast<std::uint32_t>(l.side));
    put(static_cast<std::uint32_t>(l.steps) << 1 ^ static_cast<std::uint32_t>(l.steps >> 31));
    last = id;
  }
  const auto check = checksum(bytes);
  bytes.push_back(static_cast<std::uint8_t>(check >> 8)); bytes.push_back(static_cast<std::uint8_t>(check));
  std::string out;
  for (const auto b : bytes) for (int k = 6; k >= 0; k -= 2) out += kLetters[b >> k & 3];
  return out;
}

Genome::Reading Genome::read(std::string_view strand) {
  const auto fail = [](Fault fault, std::uint32_t gene = 0) { return Reading{std::nullopt, fault, gene}; };
  if (strand.find_first_not_of(kLetters) != std::string_view::npos) return fail(Fault::letter);
  if (strand.size() % 4 != 0 || strand.size() < 16) return fail(Fault::length);
  std::vector<std::uint8_t> bytes;
  for (std::size_t i = 0; i < strand.size(); i += 4) {
    unsigned b = 0;
    for (std::size_t k = 0; k < 4; ++k) b = b << 2 | static_cast<unsigned>(kLetters.find(strand[i + k]));
    bytes.push_back(static_cast<std::uint8_t>(b));
  }
  const std::size_t end = bytes.size() - 2;
  if (checksum({bytes.data(), end}) != (bytes[end] << 8 | bytes[end + 1])) return fail(Fault::checksum);
  if (bytes[0] != kFormat) return fail(Fault::format);
  std::size_t at = 1;
  const auto take = [&]() -> std::optional<std::uint32_t> {
    std::uint32_t n = 0;
    for (int shift = 0; shift < 28 && at < end; shift += 7) { const auto b = bytes[at++]; n |= static_cast<std::uint32_t>(b & 127) << shift; if (b < 128) return n; }
    return std::nullopt;
  };
  const auto kind = take();
  if (!kind) return fail(Fault::length);
  const Species* species = *kind > 65535 ? nullptr : dna::find(static_cast<SpeciesId>(*kind));
  if (!species) return fail(Fault::species);
  Genome out(*species);
  std::uint32_t id = 0;
  while (at < end) {
    const auto key = take(), value = take();
    if (!key || !value) return fail(Fault::length);
    id += *key >> 2;
    const Gene* gene = id > 65535 ? nullptr : dna::find(static_cast<GeneId>(id));
    const Range* range = gene ? species->range(gene->id) : nullptr;
    if (!range) return fail(Fault::gene, id);
    if ((*key & 3) > 2 || ((*key & 3) != 0 && !gene->paired)) return fail(Fault::side, id);
    const auto steps = static_cast<std::int32_t>(*value >> 1 ^ (~(*value & 1) + 1));
    if (steps < in_steps(*gene, range->low) || steps > in_steps(*gene, range->high)) return fail(Fault::range, id);
    out.set(gene->id, static_cast<float>(steps) * step(gene->unit), static_cast<Side>(*key & 3));
  }
  if (out.strand() != strand) return fail(Fault::form);           // the same body has one strand only
  return {std::move(out), Fault::none, 0};
}

Expressed express(const Genome& genome, const living::Body& body) {
  const auto get = [&](GeneId id) { return genome.get(id); };
  using enum GeneId;
  Expressed out;
  out.limbs = {{get(thigh_length), get(thigh_shaft), get(thigh_knee)}, {get(shank_length), get(shank_shaft), 1}, {get(upper_arm_length), get(upper_arm_shaft), 1},
               {get(forearm_length), get(forearm_shaft), 1}, {get(loin_length), get(chest_length), get(neck_length), get(chest_width), get(chest_depth), get(pelvis_width)}, get(fat_inner),
               {{get(breast_size), get(breast_depth), get(breast_width), get(breast_gap), get(breast_lift), get(breast_out), get(breast_tilt), get(breast_top), get(breast_sag), 0},
                {1, get(buttock_depth), get(buttock_width), get(buttock_gap), get(buttock_lift), get(buttock_out), 0, get(buttock_top), get(buttock_sag), get(buttock_hold)},
                {get(pec_gap), get(pec_low), get(pec_high), get(pec_arm)}, get(breast_apart)},
               {.skull_wide = get(skull_width), .skull_high = get(skull_height), .skull_deep = get(skull_depth), .length = get(face_length), .forehead = get(forehead_depth), .brow = get(brow_depth),
                .eye_gap = get(eye_gap), .cheekbone = get(cheekbone_width), .jaw = get(jaw_width), .chin_wide = get(chin_width), .chin_deep = get(chin_depth), .bridge = get(nose_bridge),
                .eye_size = get(eye_size), .eye_tilt = get(eye_tilt), .nose_length = get(nose_length), .nose_wide = get(nose_width), .nose_deep = get(nose_depth), .cheek = get(cheek_fullness),
                .mouth_wide = get(mouth_width), .lip_upper = get(lip_upper), .lip_lower = get(lip_lower), .lips = get(lip_depth), .ear_size = get(ear_size), .ear_out = get(ear_out)}};
  const auto three = [&](GeneId first) {
    const int id = static_cast<int>(first);
    const auto one = [&](int i) { return find(static_cast<GeneId>(id + i)) ? get(static_cast<GeneId>(id + i)) : 1.f; };
    return living::BoneSize{one(0), one(1), one(2)};
  };
  auto& trunk = out.limbs.trunk; auto& sizes = out.limbs.sizes;
  trunk.hip_high = get(pelvis_length); trunk.hip_deep = get(pelvis_depth);
  sizes.head = three(head_size); sizes.jaw = three(jaw_size); sizes.girdle = three(girdle_size); sizes.hand = three(hand_size); sizes.foot = three(foot_size);
  for (const auto& l : genome.loci()) if (find(l.gene)->region == Region::bones) {
    const auto kinds = living::bone_kinds();
    sizes.bone.resize(kinds.size());
    for (std::size_t i = 0; i < kinds.size(); ++i) {
      sizes.bone[i] = three(size_of(static_cast<int>(i), 0));
      if (kinds[i].role.part == living::Part::vertebra) trunk.taller[kinds[i].role.number] = sizes.bone[i].length - 1;
    }
    break;
  }
  out.tissue = {get(give_fat), get(give_side), get(give_muscle), get(give_skin), get(give_damping), get(firm_breast), get(firm_buttock)};
  out.breath = {get(breath_chest), get(breath_belly)};
  out.muscle = get(muscle_size); out.fat = get(fat_size); out.definition = get(definition); out.bone = get(bone_size); out.tight = get(skin_tension);
  for (const auto& m : body.muscles) {
    std::string_view name = m.name;
    const Side side = name.ends_with(" R") ? Side::right : Side::left;
    if (side == Side::right) name.remove_suffix(2);
    const Gene* gene = find(name);
    const auto group = std::ranges::find(kGroups, std::string_view(m.group), &Group::name);
    if (!gene || group == kGroups.end() || gene->region != group->region) throw std::invalid_argument("no gene for the muscle " + m.name);
    out.muscles.push_back(genome.get(gene->id, side) * genome.get(muscles_of(group->region), side));
    out.fats.push_back(genome.get(fat_over(group->region), side));
  }
  return out;
}
}  // namespace rengine::lsg::dna
