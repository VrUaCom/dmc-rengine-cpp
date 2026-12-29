#include "living_places.hpp"
#include "rengine/lsg/joint_skin.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <string_view>
#include <utility>

// The table of the whole body, in mm on the Ada carrier at rest. The left half is written down, the right half is
// its mirror. Paths and volumes are authored after anatomy, not measured on a person.
namespace rengine::lsg::living {
namespace {
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float norm(Vec a) { return std::sqrt(dot(a, a)); }
Vec unit(Vec a) { return a * (1 / std::max(1e-6f, norm(a))); }
Vec column(const Pose& p, int i) { return i == 0 ? Vec{p.row[0].x, p.row[1].x, p.row[2].x} : i == 1 ? Vec{p.row[0].y, p.row[1].y, p.row[2].y} : Vec{p.row[0].z, p.row[1].z, p.row[2].z}; }
Vec turned(const Pose& p, Vec v) { return {dot(p.row[0], v), dot(p.row[1], v), dot(p.row[2], v)}; }
// The joint that carries a bone of the left half; -1 for those the muscles do not need.
int carrier(const Role r) {
  switch (r.part) {
    case Part::ilium: case Part::sacrum: return 0;
    case Part::vertebra: return kSpine + r.number;
    case Part::rib: return kSpine + kHumanPlan.vertebra_of(r.number);
    case Part::cartilage: case Part::breastbone: return kChest;
    case Part::kneecap: return kKneecapLeft;
    case Part::collar: return kCollarLeft;
    case Part::blade: return kBladeLeft;
    case Part::femur: return 1;
    case Part::tibia: case Part::fibula: return 2;
    case Part::tarsal: case Part::metatarsal: return 3;
    case Part::toe: return kToes;
    case Part::humerus: return kUpper;
    case Part::radius: case Part::ulna: return kFore;
    case Part::carpal: return kHand;
    case Part::metacarpal: return r.number ? kHand : kHand + 1;      // that of the thumb moves on its own
    case Part::finger: return kHand + 1 + 3 * r.number + r.link - (r.number ? 1 : 0);
    default: return of_skull(r.part) ? kHead : -1;
  }
}
int mirrored(int joint) {
  if (joint >= 1 && joint <= 5) return joint + 5;
  if (joint >= kHand && joint < kHand + 16) return joint + 16;
  return joint == kToes || joint == kKneecapLeft || joint == kBladeLeft || joint == kCollarLeft ? joint + 1 : joint;
}
// Draws a sheet with more and narrower bundles: the paths between the written ones follow from them.
void spread(std::vector<Muscle>& all, std::string_view name, int count) {
  const auto mine = [&](const Muscle& m) { return m.name.starts_with(name); };
  const auto first = std::ranges::find_if(all, mine);
  const auto last = std::find_if_not(first, all.end(), mine);
  const std::vector<Muscle> old(first, last);
  if (old.size() < 2) return;
  std::vector<Muscle> now;
  for (int i = 0; i < count; ++i) {
    const float at = static_cast<float>(i) * static_cast<float>(old.size() - 1) / static_cast<float>(count - 1);
    const auto k = std::min(static_cast<std::size_t>(at), old.size() - 2);
    const float t = at - static_cast<float>(k);
    const Muscle &a = old[k], &e = old[k + 1];
    Muscle m = t < .5f ? a : e;
    for (std::size_t p = 0; p < m.path.size(); ++p) m.path[p].rest = a.path[p].rest * (1 - t) + e.path[p].rest * t;
    m.volume = std::lerp(a.volume, e.volume, t) * static_cast<float>(old.size()) / static_cast<float>(count);
    m.tendon_start = std::lerp(a.tendon_start, e.tendon_start, t); m.tendon_end = std::lerp(a.tendon_end, e.tendon_end, t);
    m.name = std::string(name) + std::to_string(i + 1);
    now.push_back(std::move(m));
  }
  all.insert(all.erase(first, last), now.begin(), now.end());
}
}  // namespace

Body whole_body(std::span<const Bone> skeleton) {
  constexpr float kFlesh = -.10f;                                    // no tendon: the end is broad, as on the breastbone and at the bands of the belly
  check_plan(kHumanPlan, skeleton);
  Body body = left_leg(skeleton);
  body.bones.clear();
  const auto add = [&](const Bone& b, int joint, bool thin) {
    body.bones.push_back(b); body.bones.back().joint = joint;
    body.bones.back().thin = thin;
    // Paired bones are stored once, for the left side.
    if (b.role.flank != Flank::left) return;
    Bone twin = b;
    twin.name.back() = 'R'; twin.role = other_side(b.role); twin.middle.x = -twin.middle.x;
    for (auto& a : twin.axes) a.x = -a.x;
    twin.joint = mirrored(joint); twin.thin = thin;
    body.bones.push_back(std::move(twin));
  };
  for (const auto& b : skeleton) if (const int joint = carrier(b.role); joint >= 0) add(b, joint, of_skull(b.role.part) || of_hand(b.role.part) || of_foot(b.role.part));
  for (const auto& b : soft_skeleton()) add(b, b.joint, true);
  for (auto& m : body.muscles) for (auto& p : m.path) if (p.joint == 4) p.joint = kKneecapLeft;

  constexpr float cm3 = 1000;
  constexpr int c = kChest, h = kHead, b = kBladeLeft, k = kCollarLeft;
  const std::vector<Muscle> top{
      // The straight muscle is four bellies in a row: three bands of tendon cross it, and between them it swells.
      {"rectus abdominis 1a", 25 * cm3, {{0, {12, 902, -17}}, {kSpine, {14, 968, 11}}, {kSpine + 1, {15, 1046, 26}}}, .05f, kFlesh, "belly", 40},
      {"rectus abdominis 1b", 26 * cm3, {{0, {26, 902, -20}}, {kSpine, {38, 968, 9}}, {kSpine + 1, {44, 1046, 24}}}, .05f, kFlesh, "belly", 40},
      {"rectus abdominis 2a", 13 * cm3, {{kSpine + 1, {15, 1050, 26}}, {kSpine + 3, {15, 1078, 20}}, {kSpine + 4, {15, 1106, 23}}}, kFlesh, kFlesh, "belly", 41},
      {"rectus abdominis 2b", 13 * cm3, {{kSpine + 1, {44, 1050, 23}}, {kSpine + 3, {44, 1078, 17}}, {kSpine + 4, {45, 1106, 19}}}, kFlesh, kFlesh, "belly", 41},
      {"rectus abdominis 3a", 13 * cm3, {{kSpine + 4, {15, 1110, 23}}, {kSpine + 5, {15, 1136, 26}}, {kSpine + 6, {16, 1162, 27}}}, kFlesh, kFlesh, "belly", 42},
      {"rectus abdominis 3b", 13 * cm3, {{kSpine + 4, {45, 1110, 19}}, {kSpine + 5, {46, 1136, 22}}, {kSpine + 6, {46, 1162, 26}}}, kFlesh, kFlesh, "belly", 42},
      {"rectus abdominis 4a", 14 * cm3, {{kSpine + 6, {16, 1166, 28}}, {kSpine + 7, {15, 1196, 29}}, {c, {15, 1228, 32}}}, kFlesh, .05f, "belly", 43},
      {"rectus abdominis 4b", 14 * cm3, {{kSpine + 6, {46, 1166, 30}}, {kSpine + 7, {46, 1183, 38}}, {kSpine + 8, {46, 1206, 47}}, {c, {46, 1236, 49}}}, kFlesh, .05f, "belly", 43},
      // The flank is one sheet: from the lower ribs slantwise down and forward, to the sheath of the belly and the crest.
      {"external oblique 1", 26 * cm3, {{kSpine + 11, {110, 1234, -4}}, {kSpine + 6, {80, 1150, 10}}, {kSpine + 2, {55, 1066, 20}}}, .03f, .10f, "belly", 6},
      {"external oblique 2", 32 * cm3, {{kSpine + 10, {120, 1212, -23}}, {kSpine + 4, {84, 1112, 1}}, {kSpine, {56, 1012, 21}}}, .03f, .10f, "belly", 6},
      {"external oblique 3", 34 * cm3, {{kSpine + 9, {119, 1186, -41}}, {kSpine + 3, {96, 1082, -9}}, {kSpine, {67, 978, 12}}}, .03f, .10f, "belly", 6},
      {"external oblique 4", 34 * cm3, {{kSpine + 8, {116, 1158, -54}}, {kSpine + 2, {107, 1066, -19}}, {kSpine, {82, 974, 6}}}, .03f, .10f, "belly", 6},
      {"external oblique 5", 32 * cm3, {{kSpine + 7, {114, 1132, -68}}, {kSpine + 2, {118, 1059, -34}}, {0, {105, 986, -2}}}, .03f, .04f, "belly", 6},
      {"external oblique 6", 28 * cm3, {{kSpine + 6, {107, 1110, -81}}, {kSpine + 2, {126, 1056, -52}}, {kSpine, {121, 1003, -20}}}, .03f, .04f, "belly", 6},
      {"external oblique 7", 26 * cm3, {{kSpine + 5, {96, 1097, -93}}, {kSpine + 2, {130, 1058, -74}}, {kSpine + 1, {135, 1020, -45}}}, .03f, .04f, "belly", 6},
      // Under it the inner sheet runs the other way, and the deepest one around the belly like a belt.
      {"internal oblique 1", 20 * cm3, {{kSpine + 1, {127, 1022, -94}}, {kSpine + 2, {117, 1070, -76}}, {kSpine + 4, {104, 1112, -62}}}, .02f, .08f, "belly", 9},
      {"internal oblique 2", 22 * cm3, {{kSpine, {132, 1018, -62}}, {kSpine + 2, {107, 1068, -35}}, {kSpine + 4, {87, 1118, -16}}}, .02f, .08f, "belly", 9},
      {"internal oblique 3", 20 * cm3, {{kSpine, {120, 1006, -32}}, {kSpine + 2, {91, 1050, -9}}, {kSpine + 3, {65, 1094, 3}}}, .02f, .08f, "belly", 9},
      {"internal oblique 4", 14 * cm3, {{0, {100, 986, -9}}, {kSpine, {76, 1006, 4}}, {kSpine + 1, {56, 1030, 13}}}, .02f, .08f, "belly", 9},
      {"transversus abdominis 1", 12 * cm3, {{kSpine + 4, {84, 1112, -96}}, {kSpine + 4, {93, 1112, -49}}, {kSpine + 4, {69, 1112, -8}}}, .06f, .10f, "belly", 44},
      {"transversus abdominis 2", 16 * cm3, {{kSpine + 2, {74, 1068, -112}}, {kSpine + 2, {108, 1068, -71}}, {kSpine + 2, {88, 1068, -23}}, {kSpine + 2, {53, 1068, 2}}}, .06f, .10f, "belly", 44},
      {"transversus abdominis 3", 12 * cm3, {{kSpine, {124, 1014, -71}}, {kSpine, {98, 1014, -22}}, {kSpine, {58, 1014, 2}}}, .06f, .10f, "belly", 44},
      {"multifidus", 60 * cm3, {{0, {14, 985, -156}}, {kSpine + 2, {14, 1080, -122}}, {kSpine + 6, {12, 1185, -124}}}, .04f, .06f, "back"},
      {"quadratus lumborum", 40 * cm3, {{0, {62, 1035, -108}}, {kSpine + 2, {52, 1080, -98}}, {c, {48, 1125, -92}}}, .02f, .02f, "back"},
      {"longissimus", 230 * cm3, {{0, {30, 965, -168}}, {kSpine + 2, {34, 1080, -112}}, {kSpine + 6, {34, 1200, -110}}, {kSpine + 11, {32, 1330, -146}}, {kSpine + 16, {26, 1425, -140}}}, .08f, .06f, "back"},
      {"iliocostalis", 85 * cm3, {{0, {58, 1005, -146}}, {kSpine + 3, {62, 1105, -112}}, {kSpine + 7, {62, 1220, -138}}, {kSpine + 11, {60, 1320, -154}}}, .08f, .06f, "back"},
      // The wing of the back: one fan from the middle of the spine down to the crest of the pelvis. It winds around the
      // ribs, closes the armpit from behind and holds on to the front of the arm bone, so it rises with a raised arm.
      {"latissimus 1", 58 * cm3, {{c, {14, 1258, -150}}, {c, {82, 1276, -156}}, {c, {140, 1326, -132}}, upper(.20f, 9, -14)}, .06f, .10f, "back", 4},
      {"latissimus 2", 66 * cm3, {{kSpine + 6, {14, 1196, -138}}, {c, {88, 1226, -144}}, {c, {146, 1302, -124}}, upper(.22f, 8, -14)}, .05f, .10f, "back", 4},
      {"latissimus 3", 66 * cm3, {{kSpine + 4, {20, 1138, -126}}, {c, {92, 1178, -128}}, {c, {149, 1280, -114}}, upper(.24f, 7, -14)}, .05f, .10f, "back", 4},
      {"latissimus 4", 60 * cm3, {{kSpine + 1, {48, 1078, -134}}, {kSpine + 5, {102, 1142, -114}}, {c, {150, 1258, -104}}, upper(.26f, 6, -14)}, .05f, .10f, "back", 4},
      {"latissimus 5", 50 * cm3, {{0, {84, 1036, -126}}, {kSpine + 4, {120, 1118, -94}}, {c, {150, 1236, -92}}, upper(.28f, 5, -14)}, .05f, .10f, "back", 4},
      {"trapezius upper", 60 * cm3, {{h, {10, 1560, -114}}, {kSpine + 18, {42, 1480, -112}}, {b, {108, 1442, -110}}, {b, {158, 1440, -96}}}, .04f, .04f, "shoulders", 5},
      {"trapezius middle", 65 * cm3, {{kSpine + 16, {8, 1424, -152}}, {b, {76, 1424, -150}}, {b, {148, 1432, -122}}}, .04f, .06f, "shoulders", 5},
      {"trapezius inner", 45 * cm3, {{kSpine + 12, {8, 1345, -162}}, {b, {60, 1384, -162}}, {b, {126, 1418, -144}}}, .04f, .06f, "shoulders", 5},
      {"trapezius lower", 50 * cm3, {{kSpine + 8, {8, 1250, -148}}, {c, {42, 1330, -162}}, {b, {104, 1405, -150}}}, .06f, .08f, "shoulders", 5},
      {"rhomboids", 35 * cm3, {{kSpine + 15, {10, 1400, -146}}, {c, {48, 1355, -154}}, {b, {78, 1315, -152}}}, .02f, .02f, "back"},
      {"levator scapulae", 18 * cm3, {{kSpine + 20, {26, 1515, -82}}, {kSpine + 18, {48, 1462, -102}}, {b, {80, 1404, -138}}}, .04f, .04f, "neck"},
      {"serratus upper", 30 * cm3, {{c, {134, 1335, -30}}, {c, {146, 1345, -88}}, {b, {98, 1370, -146}}}, .02f, .02f, "chest", 3},
      {"serratus middle", 35 * cm3, {{c, {146, 1272, -30}}, {c, {152, 1290, -90}}, {b, {98, 1320, -150}}}, .02f, .02f, "chest", 3},
      {"serratus lower", 35 * cm3, {{c, {142, 1208, -36}}, {c, {146, 1240, -92}}, {b, {104, 1272, -148}}}, .02f, .02f, "chest", 3},
      // The great muscle of the chest: a head from the collar bone and a fan of segments from the breastbone, the cartilages and
      // the sheath of the belly. It folds over on its way: what begins lowest holds highest on the arm, and deepest.
      {"pectoralis upper outer", 22 * cm3, {{c, {76, 1406, -38}}, {c, {118, 1391, -33}}, upper(.38f, 15, 9)}, kFlesh, .14f, "chest", 2},
      {"pectoralis upper", 40 * cm3, {{c, {36, 1400, -28}}, {c, {96, 1382, -25}}, {c, {138, 1370, -30}}, upper(.34f, 16, 8)}, kFlesh, .14f, "chest", 2},
      {"pectoralis middle", 40 * cm3, {{c, {13, 1368, -6}}, {c, {82, 1362, -5}}, {c, {137, 1364, -28}}, upper(.30f, 17, 7)}, kFlesh, .12f, "chest", 2},
      {"pectoralis middle 2", 42 * cm3, {{c, {13, 1343, 6}}, {c, {84, 1343, 9}}, {c, {137, 1357, -27}}, upper(.27f, 17, 6)}, kFlesh, .12f, "chest", 2},
      {"pectoralis middle 3", 40 * cm3, {{c, {14, 1317, 16}}, {c, {86, 1323, 18}}, {c, {138, 1350, -26}}, upper(.24f, 17, 4)}, kFlesh, .12f, "chest", 2},
      {"pectoralis lower", 34 * cm3, {{c, {18, 1290, 22}}, {c, {88, 1303, 24}}, {c, {139, 1343, -26}}, upper(.21f, 16, 3)}, kFlesh, .13f, "chest", 2},
      {"pectoralis lower 2", 26 * cm3, {{c, {28, 1264, 26}}, {c, {90, 1284, 27}}, {c, {140, 1335, -27}}, upper(.19f, 15, 1)}, kFlesh, .14f, "chest", 2},
      {"pectoralis lower 3", 16 * cm3, {{c, {46, 1242, 28}}, {c, {96, 1268, 20}}, {c, {141, 1327, -29}}, upper(.17f, 14, 0)}, kFlesh, .16f, "chest", 2},
      {"pectoralis minor", 25 * cm3, {{c, {88, 1290, 16}}, {c, {110, 1340, -14}}, {b, {128, 1390, -48}}}, .04f, .10f, "chest"},
      {"infraspinatus", 60 * cm3, {{b, {80, 1330, -160}}, {b, {128, 1368, -156}}, upper(.02f, -16, 22)}, .02f, .10f, "shoulders"},
      {"teres major", 40 * cm3, {{b, {112, 1268, -154}}, {b, {146, 1318, -138}}, upper(.24f, 0, -14)}, .02f, .08f, "shoulders"},
      {"teres minor", 16 * cm3, {{b, {112, 1312, -158}}, {b, {142, 1348, -146}}, upper(.05f, -18, 14)}, .02f, .10f, "shoulders"},
      {"supraspinatus", 25 * cm3, {{b, {78, 1408, -140}}, {b, {126, 1428, -116}}, upper(-.02f, 0, 22)}, .02f, .10f, "shoulders"},
      {"subscapularis", 55 * cm3, {{b, {88, 1325, -140}}, {b, {132, 1365, -112}}, upper(.05f, 12, -12)}, .02f, .10f, "shoulders"},
      {"deltoid front", 65 * cm3, {{k, {126, 1424, -42}}, upper(.10f, 36, 14), upper(.46f, 8, 18)}, .02f, .10f, "shoulders", 7},
      {"deltoid middle", 90 * cm3, {{b, {178, 1430, -90}}, upper(.16f, -2, 38), upper(.48f, 2, 18)}, .02f, .10f, "shoulders", 7},
      {"deltoid back", 65 * cm3, {{b, {112, 1420, -146}}, upper(.12f, -38, 14), upper(.46f, -5, 18)}, .04f, .10f, "shoulders", 7},
      {"coracobrachialis", 20 * cm3, {{b, {138, 1396, -68}}, upper(.25f, 8, -16), upper(.5f, 4, -10)}, .02f, .02f, "arms"},
      {"biceps short", 57 * cm3, {{b, {146, 1402, -64}}, upper(.36f, 21, -13), upper(.66f, 23, -13), upper(.96f, 18, -9), fore(.16f, 5, -9)}, .16f, .16f, "arms"},
      {"biceps long", 58 * cm3, {{b, {152, 1412, -78}}, upper(.12f, 24, 6), upper(.36f, 22, 6), upper(.66f, 24, 6), upper(.96f, 18, 0), fore(.16f, 5, -6)}, .30f, .16f, "arms"},
      {"brachialis", 85 * cm3, {upper(.44f, 11, 6), upper(.76f, 13, 3), fore(.10f, 3, -4)}, .02f, .10f, "arms"},
      {"triceps long", 105 * cm3, {{b, {158, 1362, -112}}, upper(.35f, -20, -14), upper(.65f, -23, -8), upper(.96f, -24, -2), fore(-.02f, -18, -2)}, .04f, .22f, "arms"},
      {"triceps lateral", 80 * cm3, {upper(.18f, -12, 16), upper(.5f, -19, 16), upper(.88f, -22, 6), fore(-.02f, -18, 2)}, .02f, .24f, "arms"},
      {"triceps medial", 45 * cm3, {upper(.44f, -12, -3), upper(.75f, -14, -4), fore(-.01f, -16, 0)}, .02f, .10f, "arms"},
      {"brachioradialis", 45 * cm3, {upper(.78f, 8, 18), fore(.10f, 20, -4), fore(.45f, 13, -14), fore(.95f, 8, -12)}, .02f, .36f, "forearms"},
      {"extensor carpi radialis", 45 * cm3, {upper(.92f, 0, 20), fore(.20f, 15, 0), fore(.5f, 14, -4), fore(1, 12, -2)}, .02f, .36f, "forearms"},
      {"extensor digitorum", 42 * cm3, {upper(.97f, -6, 20), fore(.25f, 2, -2), fore(.5f, 6, 2), fore(1, 12, 6)}, .02f, .34f, "forearms"},
      {"extensor carpi ulnaris", 32 * cm3, {upper(.98f, -12, 16), fore(.25f, -14, -4), fore(.55f, -10, 2), fore(1, -6, 10)}, .02f, .30f, "forearms"},
      {"flexor digitorum", 95 * cm3, {upper(.96f, -6, -22), fore(.25f, -12, -22), fore(.55f, -12, -16), fore(1, -10, -4)}, .02f, .30f, "forearms"},
      {"flexor carpi radialis", 32 * cm3, {upper(.95f, 0, -22), fore(.25f, 6, -26), fore(.55f, 2, -20), fore(1, 2, -11)}, .02f, .40f, "forearms"},
      {"flexor carpi ulnaris", 38 * cm3, {upper(.97f, -12, -20), fore(.25f, -23, -16), fore(.55f, -21, -10), fore(1, -15, 2)}, .02f, .26f, "forearms"},
      // The deep layer of the forearm.
      {"flexor digitorum profundus", 70 * cm3, {fore(.08f, -10, -8), fore(.4f, -6, -13), fore(1, -3, -5)}, .02f, .28f, "forearms"},
      {"flexor pollicis longus", 18 * cm3, {fore(.3f, 7, -9), fore(.62f, 5, -12), fore(1, 5, -7)}, .02f, .24f, "forearms"},
      {"supinator", 16 * cm3, {fore(.03f, -8, 10), fore(.16f, 2, 9), fore(.3f, 9, 0)}, .02f, .04f, "forearms"},
      {"abductor pollicis longus", 20 * cm3, {fore(.35f, -2, 5), fore(.65f, 8, 5), fore(1, 14, 0)}, .02f, .26f, "forearms"},
      {"anconeus", 8 * cm3, {upper(.98f, -12, 14), fore(.06f, -16, 5), fore(.18f, -16, 0)}, .04f, .04f, "forearms"},
      {"pronator teres", 20 * cm3, {upper(.93f, 4, -18), fore(.2f, 12, -16), fore(.5f, 7, -10)}, .02f, .06f, "forearms"},
      // Deep in the hip, from the pelvis to the tip of the thigh bone.
      {"gluteus minimus", 65 * cm3, {{0, {116, 985, -80}}, {0, {140, 940, -80}}, {1, {166, 902, -74}}}, .02f, .12f, "hip"},
      {"piriformis", 25 * cm3, {{0, {36, 955, -130}}, {0, {90, 926, -134}}, {1, {158, 906, -106}}}, .04f, .16f, "hip"},
      {"obturator internus", 32 * cm3, {{0, {54, 880, -112}}, {0, {88, 888, -130}}, {1, {152, 892, -110}}}, .06f, .14f, "hip"},
      {"quadratus femoris", 28 * cm3, {{0, {68, 858, -116}}, {1, {112, 858, -122}}, {1, {144, 860, -112}}}, .04f, .04f, "hip"},
      {"obturator externus", 28 * cm3, {{0, {40, 876, -68}}, {0, {82, 866, -90}}, {1, {138, 884, -106}}}, .02f, .16f, "hip"},
      {"adductor brevis", 60 * cm3, {{0, {28, 888, -58}}, {1, {80, 812, -70}}, {1, {136, 748, -88}}}, .04f, .04f, "inner thigh"},
      // The shank: the outer side, the front, and what lies under the calf.
      {"peroneus longus", 55 * cm3, {{2, {196, 446, -74}}, {2, {204, 320, -88}}, {2, {202, 130, -106}}, {3, {204, 64, -92}}}, .02f, .44f, "shin"},
      {"peroneus brevis", 25 * cm3, {{2, {198, 300, -84}}, {2, {202, 180, -96}}, {3, {212, 60, -72}}}, .02f, .30f, "shin"},
      {"extensor digitorum longus", 45 * cm3, {{2, {190, 436, -58}}, {2, {196, 300, -64}}, {2, {184, 130, -60}}, {3, {188, 84, -32}}}, .02f, .36f, "shin"},
      {"extensor hallucis longus", 18 * cm3, {{2, {186, 300, -70}}, {2, {180, 170, -64}}, {3, {168, 84, -28}}}, .02f, .30f, "shin"},
      {"tibialis posterior", 60 * cm3, {{2, {178, 425, -84}}, {2, {174, 280, -92}}, {2, {166, 110, -98}}, {3, {162, 74, -72}}}, .02f, .32f, "calf"},
      {"flexor digitorum longus", 25 * cm3, {{2, {162, 370, -88}}, {2, {158, 230, -96}}, {2, {162, 100, -102}}, {3, {168, 66, -80}}}, .02f, .30f, "calf"},
      {"flexor hallucis longus", 40 * cm3, {{2, {192, 310, -96}}, {2, {184, 190, -104}}, {2, {176, 95, -110}}, {3, {172, 62, -86}}}, .02f, .24f, "calf"},
      {"popliteus", 18 * cm3, {{1, {176, 520, -78}}, {2, {160, 470, -94}}, {2, {154, 410, -84}}}, .04f, .04f, "calf"},
      {"sternohyoid", 8 * cm3, {{c, {12, 1392, -34}}, {kSpine + 19, {10, 1455, -44}}, {h, {8, 1512, -36}}}, .04f, .04f, "neck"},
      {"digastric", 9 * cm3, {{h, {42, 1562, -66}}, {h, {22, 1536, -40}}, {h, {8, 1545, -4}}}, .06f, .06f, "neck"},
      {"longus colli", 12 * cm3, {{kSpine + 15, {10, 1390, -92}}, {kSpine + 19, {9, 1480, -72}}, {h, {8, 1556, -74}}}, .04f, .04f, "neck"},
      {"sternocleidomastoid clavicle", 11 * cm3, {{k, {52, 1406, -34}}, {kSpine + 19, {44, 1482, -73}}, {h, {58, 1574, -92}}}, .06f, .06f, "neck"},
      {"sternocleidomastoid", 20 * cm3, {{c, {20, 1402, -26}}, {kSpine + 19, {34, 1485, -64}}, {h, {54, 1568, -88}}}, .06f, .06f, "neck"},
      {"scalenes", 22 * cm3, {{c, {40, 1405, -72}}, {kSpine + 18, {30, 1455, -78}}, {kSpine + 20, {24, 1510, -76}}}, .02f, .02f, "neck"},
      {"splenius", 40 * cm3, {{kSpine + 16, {10, 1435, -132}}, {kSpine + 19, {28, 1500, -106}}, {h, {42, 1566, -102}}}, .04f, .04f, "neck"},
      {"semispinalis", 42 * cm3, {{kSpine + 15, {14, 1405, -134}}, {kSpine + 18, {14, 1480, -112}}, {h, {14, 1564, -114}}}, .04f, .04f, "neck"},
      // Head: chewing muscles between skull and jaw, and the thin ones of the face.
      {"temporalis front", 6 * cm3, {{h, {52, 1682, -12}}, {h, {58, 1664, -10}}, {h, {60, 1644, -16}}, {h, {56, 1622, -20}}, {h, {51, 1600, -18}}}, .02f, .16f, "head", 13},
      {"temporalis middle", 7 * cm3, {{h, {64, 1688, -40}}, {h, {68, 1666, -36}}, {h, {66, 1644, -30}}, {h, {58, 1622, -24}}, {h, {52, 1600, -20}}}, .02f, .16f, "head", 13},
      {"temporalis back", 5 * cm3, {{h, {70, 1676, -76}}, {h, {71, 1662, -62}}, {h, {68, 1645, -46}}, {h, {60, 1624, -30}}, {h, {52, 1601, -22}}}, .02f, .16f, "head", 13},
      {"masseter", 18 * cm3, {{h, {56, 1611, -20}}, {h, {58, 1590, -32}}, {h, {50, 1566, -45}}}, .04f, .04f, "head"},
      {"buccinator", 3 * cm3, {{h, {40, 1590, -14}}, {h, {34, 1588, 6}}, {h, {24, 1580, 19}}}, .04f, .04f, "head"},
      {"zygomaticus", 2.5f * cm3, {{h, {48, 1612, 6}}, {h, {39, 1598, 16}}, {h, {27, 1584, 23}}}, .04f, .04f, "head"},
      {"orbicularis oculi upper", 1.5f * cm3, {{h, {15, 1629, 25}}, {h, {32, 1645, 26}}, {h, {51, 1630, 14}}}, .04f, .04f, "head"},
      {"orbicularis oculi lower", 1.5f * cm3, {{h, {17, 1625, 21}}, {h, {32, 1615, 19}}, {h, {48, 1625, 9}}}, .04f, .04f, "head"},
      {"orbicularis oris upper", 1.5f * cm3, {{h, {2, 1588, 38}}, {h, {13, 1589, 34}}, {h, {25, 1583, 29}}}, .02f, .04f, "head"},
      {"orbicularis oris lower", 1.5f * cm3, {{h, {2, 1567, 39}}, {h, {13, 1567, 36}}, {h, {25, 1575, 28}}}, .02f, .04f, "head"},
      {"levator labii", 1.5f * cm3, {{h, {27, 1611, 17}}, {h, {23, 1602, 20}}, {h, {19, 1593, 22}}}, .04f, .04f, "head"},
      {"depressor anguli oris", 1.5f * cm3, {{h, {28, 1551, 10}}, {h, {27, 1562, 14}}, {h, {25, 1575, 18}}}, .04f, .04f, "head"},
      {"mentalis", 1.5f * cm3, {{h, {8, 1546, 28}}, {h, {8, 1551, 32}}, {h, {8, 1559, 37}}}, .04f, .04f, "head"},
      {"frontalis inner", 1.6f * cm3, {{h, {14, 1702, 10}}, {h, {14, 1688, 18}}, {h, {13, 1674, 24}}, {h, {12, 1658, 27}}}, .02f, .02f, "head", 14},
      {"frontalis outer", 2.4f * cm3, {{h, {34, 1704, 2}}, {h, {35, 1690, 11}}, {h, {34, 1676, 18}}, {h, {33, 1660, 23}}}, .02f, .02f, "head", 14},
      // Hand: the balls of the thumb and of the little finger, and what fills the palm between the metacarpals.
      {"abductor pollicis brevis", 12 * cm3, {{kHand, {440, 1067, 86}}, {kHand + 1, {429, 1057, 108}}, {kHand + 2, {427, 1053, 127}}}, .02f, .08f, "hands"},
      {"adductor pollicis", 7 * cm3, {{kHand, {472, 1040, 107}}, {kHand, {451, 1048, 121}}, {kHand + 2, {433, 1051, 130}}}, .02f, .08f, "hands"},
      {"abductor digiti minimi of the hand", 11 * cm3, {{kHand, {461, 1050, 58}}, {kHand, {477, 1027, 76}}, {kHand + 13, {491, 1010, 90}}}, .02f, .08f, "hands"},
      {"interosseus first", 4 * cm3, {{kHand + 1, {438, 1068, 105}}, {kHand, {453, 1058, 122}}, {kHand + 4, {473, 1035, 141}}}, .02f, .10f, "hands"},
      {"interosseus second", 3 * cm3, {{kHand, {465, 1062, 100}}, {kHand, {473, 1047, 115}}, {kHand + 7, {483, 1031, 130}}}, .02f, .10f, "hands"},
      {"interosseus third", 3 * cm3, {{kHand, {473, 1054, 87}}, {kHand, {482, 1040, 102}}, {kHand + 10, {492, 1024, 116}}}, .02f, .10f, "hands"},
      {"interosseus fourth", 3 * cm3, {{kHand, {476, 1047, 76}}, {kHand, {485, 1033, 89}}, {kHand + 13, {494, 1018, 102}}}, .02f, .10f, "hands"},
      // Foot: the sole between heel and toes, and the short muscle on its back.
      {"abductor hallucis", 18 * cm3, {{3, {176, 60, -104}}, {3, {163, 56, -45}}, {kToes, {154, 50, 28}}}, .02f, .20f, "feet"},
      {"flexor digitorum brevis", 20 * cm3, {{3, {188, 48, -108}}, {3, {187, 45, -45}}, {kToes, {188, 43, 28}}}, .04f, .30f, "feet"},
      {"abductor digiti minimi", 13 * cm3, {{3, {200, 50, -108}}, {3, {214, 45, -48}}, {kToes, {222, 43, 18}}}, .02f, .16f, "feet"},
      {"extensor digitorum brevis", 8 * cm3, {{3, {197, 82, -74}}, {3, {192, 88, -35}}, {kToes, {184, 68, 26}}}, .02f, .30f, "feet"},
  };
  body.muscles.insert(body.muscles.end(), top.begin(), top.end());
  auto deep = deep_muscles();
  { const auto small = small_muscles(); deep.insert(deep.end(), small.begin(), small.end()); }
  body.muscles.insert(body.muscles.end(), deep.begin(), deep.end());
  body.sheets = thick_fascia();
  spread(body.muscles, "latissimus ", 8);
  // The outermost sheets of the back. They need more guides to go around the body and not through it.
  for (auto& m : body.muscles) {
    m.outer = m.name.starts_with("latissimus") || m.name.starts_with("trapezius");
    if (!m.outer) continue;
    std::vector<Point> finer;
    for (std::size_t i = 0; i < m.path.size(); ++i) {
      finer.push_back(m.path[i]);
      if (i + 1 == m.path.size() || m.path[i + 1].joint == kUpper) continue;
      const Vec a = m.path[i].rest, e = m.path[i + 1].rest;
      finer.push_back({m.path[i + 1].joint == b ? b : m.path[i].joint, {.5f * (a.x + e.x), .5f * (a.y + e.y), .5f * (a.z + e.z)}});
    }
    m.path = std::move(finer);
  }
  // The top of the straight muscle of the belly lies on the cartilage of the ribs, not in it.
  for (auto& m : body.muscles) if (m.name.starts_with("rectus abdominis 4"))
    for (auto& p : m.path) for (int step = 0; step < 30; ++step) {
      float d = 1e9f;
      for (const auto& bone : skeleton) if (bone.role.part == Part::cartilage || bone.role.part == Part::breastbone) d = std::min(d, bone.distance(p.rest));
      if (d >= 4) break;
      p.rest.z += 1;
    }
  // The wall of the chest. No path on the trunk runs behind it.
  auto wall = rib_cage(skeleton);
  for (auto& m : body.muscles)
    for (auto& p : m.path) {
      if (m.inner || m.name.starts_with("rectus abdominis") || (p.joint != 0 && p.joint < kSpine)) continue;
      if (p.joint >= kHead && p.joint != b) continue;
      for (int turn = 0; turn < 8; ++turn) {
        float deepest = 5; Vec out{}, away{};
        for (const auto& w : wall) if (const float d = w.distance(p.rest, &away); d < deepest) { deepest = d; out = away; }
        if (deepest >= 5) break;
        p.rest = p.rest + out * std::min(5 - deepest, 12.f);
      }
    }
  for (auto& m : between_ribs(skeleton)) body.muscles.push_back(std::move(m));
  for (auto& w : wall) { w.joint = kSpine + kHumanPlan.vertebra_of(w.joint); body.bones.push_back(std::move(w)); }
  for (auto& m : body.muscles) { const std::string_view group = m.group; m.thin = group == "head" || group == "eyes" || group == "throat" || group == "hands" || group == "feet" || m.name.starts_with("intercostal"); }
  for (auto& m : body.muscles) {
    const std::string_view group = m.group;
    if (group == "eyes" || m.name.starts_with("intercostal")) m.slack = -1; else if (group == "throat") m.slack = 0; else if (group == "head") m.slack = 4;
    if (m.name.starts_with("longus c")) m.slack = 4;             // right on the front of the neck bones
    m.cord = group == "ligaments";
    m.heads = m.name.starts_with("deltoid") || m.name.starts_with("serratus") || m.name.starts_with("external oblique") || m.name.starts_with("rectus abdominis");
    for (const auto& [name, thick] : {std::pair{"rectus abdominis", 11.f}, {"external oblique", 7.f}, {"internal oblique", 8.f}, {"transversus abdominis", 5.f}}) if (m.name.starts_with(name)) m.flat = thick;
    if (m.name.starts_with("rectus abdominis")) {
      m.inner = true;                                              // it lies in front of the arch of the ribs
      m.row = m.name.back() == 'a' ? 1 : 2;
    }
    // Fat is not one even coat: a slim body carries about 12 mm on hip and belly and 3 to 5 mm on forearm, shin and hand.
    struct Coat { std::string_view group; float share; };
    static constexpr Coat coats[]{{"head", .4f}, {"neck", .5f}, {"forearms", .35f}, {"hands", .25f}, {"feet", .3f}, {"shin", .4f}, {"calf", .55f},
                                  {"arms", .6f}, {"shoulders", .65f}, {"back", .75f}, {"quadriceps", .85f}};
    for (const auto& coat : coats) if (group == coat.group) m.cover = coat.share;
    // Over the cartilage of the ribs there is little room under the skin: here the belly is thin and so is the fat.
    if (m.name.starts_with("rectus abdominis 4")) { m.flat = 6; m.cover = .4f; m.slack = 6; }
  }
  // The layers of scalp and face: how far up between the bone, or the mouth, and the skin.
  constexpr std::pair<std::string_view, float> layers[] = {
      {"temporalis", .4f}, {"auricularis", .7f}, {"temporoparietalis", .7f}, {"frontalis", .4f}, {"occipitalis", .5f}, {"buccinator", .25f},
      {"levator anguli oris", .3f}, {"levator labii", .5f}, {"zygomaticus", .55f}, {"risorius", .65f}, {"orbicularis oculi", .35f}, {"orbicularis oris", .5f}, {"mentalis", .4f},
      {"depressor anguli oris", .45f}, {"depressor labii", .4f}, {"depressor septi", .4f}, {"dilator naris", .5f}, {"nasalis", .5f},
      {"procerus", .5f}, {"corrugator", .3f}, {"depressor supercilii", .5f}};
  for (auto& m : body.muscles) for (const auto& [name, depth] : layers) if (m.name.starts_with(name)) m.scalp = depth;
  for (auto& m : body.muscles) {
    const int from = m.path.front().joint, to = m.path.back().joint;
    m.rides = m.volume <= 3000 && std::ranges::all_of(m.path, [&](const Point& p) { return p.joint == from || p.joint == to; }) &&
              (from == to || (from >= kSpine && from <= kHead && to >= kSpine && to <= kHead));
  }
  body.hinges.push_back({b, kUpper, body.at.shoulder, {.674f, -.738f, .012f}, 95});
  body.hinges.push_back({kUpper, kFore, body.at.elbow, {.674f, -.738f, .012f}, 80});
  body.calm.push_back({{95, 895, -180}, 120, .85f});               // the buttock lies under thick fat
  body.fine.push_back({{150, 1350, -90}, 90, 12});
  // The hollows between the bellies of the straight muscle, and the edge of the chest, are narrower than a triangle of the scan.
  for (const Fine& f : {Fine{{35, 1000, 20}, 85, 8}, {{40, 1100, 22}, 90, 8}, {{45, 1195, 30}, 85, 8}, {{75, 1300, 20}, 100, 9}, {{110, 1130, -20}, 90, 11}}) body.fine.push_back(f);
  body.depots = {{{55, 1010, 30}, 110, 1.45f}, {{130, 1060, -70}, 80, 1.35f}, {{150, 930, -90}, 90, 1.25f}, {{95, 895, -190}, 100, 1.2f}, {{120, 760, -60}, 130, 1.15f},
                 {{70, 1240, -130}, 110, 1}, {{85, 1300, 40}, 90, .9f}, {{230, 1310, -110}, 80, 1.1f}, {{390, 1130, -20}, 130, .5f}, {{145, 511, -59}, 80, .6f},
                 {{160, 330, -80}, 150, .55f}, {{180, 90, -60}, 110, .3f}, {{470, 1040, 90}, 90, .25f}, {{40, 1480, -80}, 80, .7f}, {{0, 1610, -40}, 130, .35f}};

  // Muscles hold on to the bone itself, not to a place near it: the end goes to the nearest point of its surface.
  const auto settle = [&](Point& end, Part part) {
    if (part == Part::none) return;
    const Bone* bone = &need_bone(body.bones, left(part));
    if (bone->joint != end.joint) return;
    for (int step = 0; step < 40; ++step) {
      Vec out{}; const float off = bone->distance(end.rest, &out) - 1;
      end.rest = end.rest - out * off;
      if (std::abs(off) < .05f) break;
    }
  };
  // Two do not reach the thigh bone; they pull on the band of fascia along the outside of the thigh.
  for (auto& m : body.muscles) if (m.name != "tensor fasciae latae" && m.name != "gluteus maximus upper") { settle(m.path.front(), Part::femur); settle(m.path.back(), Part::femur); }
  // On shank and arm two bones lie side by side, and tendons to hand and foot pass over them: here each end is named.
  struct Hold { std::string_view muscle; Part start, end; };
  using enum Part;
  static constexpr Hold holds[]{
      {"rectus femoris", none, tibia}, {"sartorius", none, tibia}, {"gracilis", none, tibia}, {"semimembranosus", none, tibia}, {"semitendinosus", none, tibia}, {"popliteus", none, tibia},
      {"biceps femoris", none, fibula}, {"soleus", fibula, none}, {"tibialis anterior", tibia, none}, {"tibialis posterior", fibula, none}, {"peroneus", fibula, none}, {"extensor digitorum longus", fibula, none},
      {"extensor hallucis longus", fibula, none}, {"flexor hallucis longus", fibula, none}, {"flexor digitorum longus", tibia, none},
      {"collateral ligament inside", none, tibia}, {"collateral ligament outside", none, fibula}, {"cruciate ligament", none, tibia},
      {"latissimus", none, humerus}, {"pectoralis upper", none, humerus}, {"pectoralis middle", none, humerus}, {"pectoralis lower", none, humerus}, {"infraspinatus", none, humerus}, {"supraspinatus", none, humerus},
      {"subscapularis", none, humerus}, {"teres", none, humerus}, {"deltoid", none, humerus}, {"coracobrachialis", none, humerus}, {"brachialis", humerus, ulna}, {"triceps long", none, ulna}, {"triceps", humerus, ulna},
      {"biceps short", none, radius}, {"biceps long", none, radius}, {"brachioradialis", humerus, radius}, {"extensor carpi", humerus, none}, {"extensor digitorum", humerus, none}, {"extensor digiti minimi", humerus, none},
      {"flexor carpi", humerus, none}, {"flexor digitorum profundus", ulna, none}, {"flexor digitorum", humerus, none}, {"palmaris longus", humerus, none}, {"anconeus", humerus, ulna}, {"supinator", ulna, radius},
      {"pronator teres", humerus, radius}, {"pronator quadratus", ulna, radius}, {"abductor pollicis longus", ulna, none}, {"extensor pollicis longus", ulna, none}, {"extensor pollicis brevis", radius, none},
      {"extensor indicis", ulna, none}, {"flexor pollicis longus", radius, none}, {"articularis cubiti", humerus, humerus}};
  for (auto& m : body.muscles) for (const auto& hold : holds) if (m.name.starts_with(hold.muscle)) { settle(m.path.front(), hold.start); settle(m.path.back(), hold.end); break; }

  // Everywhere else the bone at hand is the right one: first that of the same joint; on the trunk, where many joints lie close, the nearest.
  // These end in a sheet or on another muscle, or slide over the bone near their end.
  static constexpr struct { std::string_view name; bool start, end; } soft[]{
      {"deltoid front", true, false}, {"deltoid back", true, false},  // a short tendon: when the arm goes up the flesh needs the room
      {"external oblique", false, true}, {"internal oblique", false, true}, {"transversus abdominis", false, true}, {"diaphragm", false, true}, {"rectus abdominis", true, true},
      {"tensor fasciae latae", false, true}, {"gluteus maximus upper", false, true}, {"lumbrical", true, false}, {"quadratus plantae", false, true},
      {"flexor hallucis longus", false, true}, {"flexor digitorum longus", false, true}, {"puborectalis", true, true}, {"sphincter", true, true}, {"bulbospongiosus", true, true}};
  // How far, in mm, the end may lie from its bone; what is written further off belongs to something else.
  static constexpr struct { std::string_view name; float far; } reach[]{
      {"sternocleidomastoid", 45}, {"splenius cervicis", 28}, {"splenius", 45}, {"semispinalis", 45}, {"trapezius upper", 48}, {"serratus", 38}, {"deltoid", 38}, {"latissimus", 34}, {"psoas minor", 45}};
  for (auto& m : body.muscles) {
    const std::string_view group = m.group, name = m.name;
    if (m.cord || group == "eyes" || group == "throat" || (group == "head" && !name.starts_with("masseter") && !name.starts_with("temporalis") && !name.starts_with("pterygoid"))) continue;
    for (const bool last : {false, true}) {
      if (last && group == "forearms") continue;                    // tendons that go on to the fingers
      if (std::ranges::any_of(soft, [&](const auto& s) { return name.starts_with(s.name) && (last ? s.end : s.start); })) continue;
      const auto wide = std::ranges::find_if(reach, [&](const auto& r) { return name.starts_with(r.name); });
      const float far = wide == std::end(reach) ? 28 : wide->far;
      Point& end = last ? m.path.back() : m.path.front();
      const auto trunk = [](int joint) { return joint == 0 || (joint >= kSpine && joint < kHead); };
      const Bone* hold = nullptr; float least = far;
      for (const auto& bone : body.bones) {
        const Part part = bone.role.part;
        if (part == Part::chest_wall || part == Part::disc || part == Part::eye || part == Part::throat || part == Part::sesamoid || bone.role.flank == Flank::right) continue;
        const bool own = bone.joint == end.joint, near = trunk(end.joint) && trunk(bone.joint), collar = part == Part::collar && trunk(end.joint);
        if (!own && !near && !collar) continue;
        const float d = std::abs(bone.distance(end.rest)) + (collar ? 20 : 0);
        if (d < least) { least = d; hold = &bone; }
      }
      const float high = name.starts_with("deltoid") ? 6.f : 1.f;  // a fleshy head lies as high over the bone as it is thick
      if (!hold || least < high + .5f) continue;
      float share = 1;
      for (int step = 0; step < 40; ++step) {
        Vec out{}; const float off = hold->distance(end.rest, &out) - high;
        if (std::abs(off) < .05f) break;
        end.rest = end.rest - out * (off * share); share = std::max(.2f, share * .9f);
      }
      end.joint = hold->joint;
    }
  }

  // The mirror. A bundle of a fan must not join one of the other side.
  const auto flip = [](Vec v) { return Vec{-v.x, v.y, v.z}; };
  const std::size_t half = body.muscles.size();
  for (std::size_t i = 0; i < half; ++i) {
    Muscle m = body.muscles[i];
    if (m.fan) m.fan += 16;
    if (m.row) m.row += 16;
    for (auto& p : m.path) p = {mirrored(p.joint), flip(p.rest)};
    m.name += " R";
    body.muscles.push_back(std::move(m));
  }
  const auto hinges = body.hinges;
  for (const auto& k : hinges) body.hinges.push_back({mirrored(k.above), mirrored(k.below), flip(k.centre), flip(k.along), k.reach});
  const auto fine = body.fine;
  for (const auto& k : fine) body.fine.push_back({flip(k.centre), k.radius, k.edge});
  const auto depots = body.depots;
  for (const auto& k : depots) if (k.centre.x > 0) body.depots.push_back({flip(k.centre), k.radius, k.share});
  const auto calm = body.calm;
  for (const auto& k : calm) if (k.centre.x > 0) body.calm.push_back({flip(k.centre), k.radius, k.amount});
  return body;
}

JointSkin whole_body_skin(std::span<const float> rest, std::span<const int> tri, std::span<const std::uint8_t> index, std::span<const float> weight, const Places& at, std::span<const float> usual, const Places& before) {
  if (usual.empty()) usual = rest;
  if (usual.size() != rest.size()) throw std::invalid_argument("whole body: the usual skin has another size");
  constexpr int hand = kHand, toes = kToes;                       // sixteen joints for each hand, one for the toes of each foot
  std::vector<Hinge> hinges;
  std::vector<JointSkin::Limb> limbs;
  std::vector<int> arms{4, 5, 9, 10};
  for (int i = hand; i < toes; ++i) arms.push_back(i);
  for (const int side : {0, 1}) {
    const int o = 5 * side; const float d = side ? -1.f : 1.f;
    hinges.push_back({0, 1 + o, {at.hip.x * d, at.hip.y, at.hip.z}, {0, -1, 0}, 160});
    limbs.push_back({{1 + o, 2 + o, 3 + o, toes + side}, arms, true});
    hinges.push_back({1 + o, 2 + o, {at.knee.x * d, at.knee.y, at.knee.z}, {0, -1, 0}, 115});
    limbs.push_back({{2 + o, 3 + o, toes + side}, {}, false});
    hinges.push_back({kUpper + o, kFore + o, {at.elbow.x * d, at.elbow.y, at.elbow.z}, {.674f * d, -.738f, .012f}, 85});
    limbs.push_back({{kFore + o}, {}, false});
    for (int i = 0; i < 16; ++i) limbs.back().joints.push_back(hand + 16 * side + i);
    hinges.push_back({kBladeLeft + side, kUpper + o, {at.shoulder.x * d, at.shoulder.y, at.shoulder.z}, {.674f * d, -.738f, .012f}, 75});
    limbs.push_back(limbs.back()); limbs.back().joints.push_back(kUpper + o); limbs.back().rooted = true;
  }
  // Skin over the shoulder blade and the collar bone goes with them as far as it lies on them.
  std::vector<std::uint8_t> joint(index.begin(), index.end()); std::vector<float> share(weight.begin(), weight.end());
  const auto fade = [](float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); };
  const Vec flat = (before.corner + before.tip) * .5f + Vec{-12, 4, 0};
  for (std::size_t v = 0; v + 2 < rest.size() && 4 * v / 3 + 3 < joint.size(); v += 3) {
    const Vec p{std::abs(usual[v]), usual[v + 1], usual[v + 2]};
    const float dx = (p.x - flat.x) / 90, dy = (p.y - flat.y) / 115;
    const float back = .9f * fade(1.25f * (1 - std::sqrt(dx * dx + dy * dy)) + .1f) * fade((before.tip.z + 57 - p.z) / 55);
    const Vec root = before.collar, bone = before.tip - root;
    const float t = std::clamp(dot(p - root, bone) / dot(bone, bone), 0.f, 1.f);
    const float front = .9f * fade(1.3f * (1 - norm(p - root - bone * t) / 80)) * (1 - back);
    if (back + front <= .01f) continue;
    const std::size_t first = 4 * v / 3; const bool left = rest[v] > 0;
    std::array<std::pair<float, int>, 6> all{}; float body = 0;
    for (std::size_t k = 0; k < 4; ++k) {
      all[k] = {share[first + k], joint[first + k]};
      if (all[k].second >= kSpine && all[k].second < kHead) { body += all[k].first; all[k].first *= 1 - back - front; }
    }
    all[4] = {body * back, left ? kBladeLeft : kBladeRight}; all[5] = {body * front, left ? kCollarLeft : kCollarRight};
    std::ranges::sort(all, [](const auto& a, const auto& b) { return a.first > b.first; });     // only four fit
    const float sum = all[0].first + all[1].first + all[2].first + all[3].first;
    for (std::size_t k = 0; k < 4; ++k) { share[first + k] = all[k].first / sum; joint[first + k] = static_cast<std::uint8_t>(all[k].second); }
  }
  return JointSkin(rest, tri, joint, share, std::move(hinges), limbs);
}

namespace {
// Turn of b seen from a, as axis times angle.
Vec between(const Pose& a, const Pose& b) {
  std::array<Vec, 3> m;                                           // columns of a^-1 b
  for (int i = 0; i < 3; ++i) { const Vec q = column(b, i); m[static_cast<std::size_t>(i)] = {dot(column(a, 0), q), dot(column(a, 1), q), dot(column(a, 2), q)}; }
  const Vec raw{m[1].z - m[2].y, m[2].x - m[0].z, m[0].y - m[1].x};
  const float s = .5f * norm(raw), c = .5f * (m[0].x + m[1].y + m[2].z - 1);
  return s > 1e-5f ? raw * (std::atan2(s, c) / (2 * s)) : Vec{};
}
// A pose that goes with `with` and turns about a point of its rest shape.
Pose about(const Pose& with, Vec point, Vec turn) {
  const float a = norm(turn), c = std::cos(a), s = std::sin(a);
  const Vec u = a > 1e-6f ? turn * (1 / a) : Vec{0, 1, 0};
  const auto spin = [&](Vec v) { return v * c + cross(u, v) * s + u * (dot(u, v) * (1 - c)); };
  const Vec x = turned(with, spin({1, 0, 0})), y = turned(with, spin({0, 1, 0})), w = turned(with, spin({0, 0, 1}));
  Pose out;
  out.row = {{{x.x, y.x, w.x}, {x.y, y.y, w.y}, {x.z, y.z, w.z}}};
  out.move = turned(with, point) + with.move - turned(out, point);
  return out;
}
Pose join(const Pose& a, const Pose& b) {                         // first b, then a
  Pose c; const Vec x = turned(a, column(b, 0)), y = turned(a, column(b, 1)), w = turned(a, column(b, 2));
  c.row = {{{x.x, y.x, w.x}, {x.y, y.y, w.y}, {x.z, y.z, w.z}}}; c.move = turned(a, b.move) + a.move;
  return c;
}
constexpr float kOutwardTurn = 75;                               // degrees, for an arm raised sideways to the top
constexpr float kSocketLimit = 115;                              // degrees between the hanging arm and the blade
}  // namespace

void whole_body_flesh(JointSkin& skin, const Body& body) {
  for (const int side : {0, 1}) skin.flesh(body.bones, kBladeLeft + side, kUpper + 5 * side);
}

std::vector<Pose> whole_body_poses(std::span<const Pose> rig, const Places& at) {
  if (rig.size() < static_cast<std::size_t>(kRigJoints)) throw std::invalid_argument("whole body: the rig has too few joints");
  std::vector<Pose> out(rig.begin(), rig.begin() + kRigJoints);
  out.resize(kBodyJoints);
  const Pose& chest = rig[kChest];
  for (const int side_ : {0, 1}) {
    const auto z = [](int i) { return static_cast<std::size_t>(i); };
    const float d = side_ ? -1.f : 1.f;
    const auto here = [d](Vec v) { return Vec{v.x * d, v.y, v.z}; };
    const Pose &thigh = rig[z(1 + 5 * side_)], &shank = rig[z(2 + 5 * side_)], &arm = rig[z(4 + 5 * side_)];
    out[z(kKneecapLeft + side_)] = about(thigh, here(at.knee), between(thigh, shank) * .7f);
    // The shoulder girdle. The arm turns in its socket alone only near rest. Then the blade turns with it, about 2 degrees
    // for every 3 of the arm in the socket, and the collar bone rises from the breastbone: the trapezius pulls the whole
    // shoulder up. At the end of its range the socket stops and the girdle alone carries what is left.
    constexpr float degree = 3.14159265f / 180;
    const Vec shoulder = here(at.shoulder), root = here(at.collar), tip = here(at.tip);
    const Vec world = turned(arm, {.674f * d, -.738f, .012f});
    const Vec aim{dot(column(chest, 0), world), dot(column(chest, 1), world), dot(column(chest, 2), world)};
    const auto soft = [](float x, float width) { return width * std::log1p(std::exp(std::min(x / width, 40.f))); };
    const float raised = std::acos(std::clamp(-aim.y, -1.f, 1.f)) / degree;
    float swing = .40f * (soft(raised - 42, 12) - soft(0, 12));
    swing += soft(raised - kSocketLimit - swing, 4);
    const float lift = .5f * swing * degree, reach = (17 * aim.z - 16 * std::clamp(swing / 55, 0.f, 1.f)) * degree;
    // The thigh of the arm also turns about itself. Sideways it goes free only up to a right angle: above that the head of
    // the bone would strike the roof of the shoulder, so it turns outwards first. Forwards it goes all the way as it is.
    const Vec across = cross({0, -1, 0}, aim); const float slant = norm(across);
    const Pose plain = about(Pose{}, {}, slant > 1e-4f ? across * (std::atan2(slant, -aim.y) / slant) : Vec{});
    const Vec pit = turned(plain, {0, 0, 1}), seen = turned(arm, {0, 0, 1});
    const Vec faces{dot(column(chest, 0), seen), dot(column(chest, 1), seen), dot(column(chest, 2), seen)};
    const float outward = -d * std::atan2(dot(cross(pit, faces), aim), dot(pit, faces) - dot(pit, aim) * dot(faces, aim)) / degree;
    const float sideways = std::clamp(d * aim.x / std::max(.25f, std::hypot(aim.x, aim.z)), 0.f, 1.f);
    const float need = kOutwardTurn * sideways * std::clamp((raised - 80) / 70, 0.f, 1.f), lacking = std::clamp(need - outward, 0.f, std::min(2 * need, kOutwardTurn));
    // Further out than that the socket does not turn either: an arm raised forwards ends at the top as one raised sideways.
    const float furthest = std::lerp(kOutwardTurn, .4f * kOutwardTurn, std::clamp((raised - 110) / 50, 0.f, 1.f));
    const float over = std::max(outward - furthest, 0.f) * std::clamp((180 - outward) / 30, 0.f, 1.f) * std::clamp((raised - 90) / 40, 0.f, 1.f);
    const float missing = lacking - over;
    const Vec up{0, 1, 0}, then = tip - root, side = cross(then, up);
    const Pose raise = about(Pose{}, root, side * (lift / norm(side))), sweep = about(Pose{}, root, {0, -d * reach, 0});
    const Pose collar = join(sweep, raise);
    const Vec now = turned(collar, tip) + collar.move;
    // The blade hangs on the end of the collar bone and lies on the ribs.
    Pose swung = join(about(Pose{}, tip, {0, -d * reach, 0}), about(Pose{}, tip, Vec{-.4f, 0, .917f * d} * (swing * degree)));
    swung.move = swung.move + now - tip;
    // Its lower corner stays on the oval of the ribs: what would swing out to the side goes around to the front.
    const Vec corner = here(at.corner), heart = at.chest;
    const auto level = [&](Vec p) { const float x = (p.x - heart.x) / 150, q = (p.z - heart.z) / 100; return std::sqrt(x * x + q * q); };
    const Vec out_there = turned(swung, corner) + swung.move;
    const float aside = std::clamp((std::abs(out_there.x) - at.corner.x) / 40, 0.f, 1.f), fit = level(corner) * (1 - .1f * aside) / std::max(.2f, level(out_there));
    const Vec wanted = Vec{heart.x + (out_there.x - heart.x) * fit, out_there.y, heart.z + (out_there.z - heart.z) * fit} - now, had = out_there - now;
    const Vec round = cross(had, wanted); const float bent = norm(round);
    const Pose wrap = about(Pose{}, now, bent > 1e-3f ? round * (std::atan2(bent, dot(had, wanted)) / bent) : Vec{});
    const Pose blade = join(wrap, swung);
    out[z(kBladeLeft + side_)] = join(chest, blade);
    out[z(kCollarLeft + side_)] = join(chest, collar);
    // The socket went with the blade, and the arm hangs in it.
    const Vec moved = turned(chest, turned(blade, shoulder) + blade.move - shoulder);
    // A bent elbow shows the turn of the upper arm. A straight one hides half of it: the forearm turns back.
    const Vec elbow = here(at.elbow), lower = turned(rig[z(kFore + 5 * side_)], unit(Vec{118 * d, -129, 147}));
    const float bent_elbow = norm(cross(lower, world)), joint_turn = -d * missing * degree;
    const Vec socket = turned(arm, shoulder) + arm.move, hinge = turned(arm, elbow) + arm.move;
    const auto spin = [&](Pose& p, Vec about_it, float angle) { p = join(about(Pose{}, about_it, world * angle), p); };
    spin(out[z(kUpper + 5 * side_)], socket, joint_turn);
    spin(out[z(kFore + 5 * side_)], hinge, joint_turn * (.5f + .5f * bent_elbow));
    const int hand = kHand + 16 * side_;
    for (int k = 0; k < 16; ++k) spin(out[z(hand + k)], hinge, joint_turn * (.5f + .5f * bent_elbow));
    for (int k = 0; k < 16; ++k) out[z(hand + k)].move = out[z(hand + k)].move + moved;
    for (const int k : {kUpper + 5 * side_, kFore + 5 * side_}) out[z(k)].move = out[z(k)].move + moved;
  }
  return out;
}
}  // namespace rengine::lsg::living
