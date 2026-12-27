#include "rengine/lsg/joint_skin.hpp"

#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <string_view>
#include <utility>

// The table of the whole body, in mm on the Ada carrier at rest. The left half is written down, the right half is
// its mirror. Paths and volumes are authored after anatomy, not measured on a person.
namespace rengine::lsg::living {
namespace {
constexpr int kSpine = 11, kChest = kSpine + 12, kHead = kSpine + 24, kUpper = 4, kFore = 5, kHand = kSpine + 25, kToes = kHand + 32;
// Places on the arm: t along the bone, then mm to the front and to the outside.
Point upper(float t, float front, float out) {
  return {kUpper, {164 + 168 * t - .01f * front + .738f * out, 1390 - 184 * t + .01f * front + .674f * out, -88 + 3 * t + front}};
}
Point fore(float t, float front, float out) {
  return {kFore, {332 + 118 * t - .43f * front + .74f * out, 1206 - 129 * t + .48f * front + .67f * out, -85 + 147 * t + .77f * front}};
}
// The joint that carries a bone of the left half; -1 for those the muscles do not need.
int carrier(const Bone& b) {
  const std::string_view name = b.name;
  const auto starts = [&](std::string_view s) { return name.starts_with(s); };
  if (starts("ilium") || starts("sac")) return 0;
  if (starts("sp") && b.segment == "trunk") return kSpine + std::atoi(b.name.c_str() + 2);
  if (starts("rib")) return kSpine + 16 - std::atoi(b.name.c_str() + 3);
  if (starts("pat")) return kKneecapLeft;
  if (b.segment == "girdle") return starts("cl") ? kCollarLeft : kBladeLeft;
  if (starts("cost") || starts("stern")) return kChest;
  if (b.segment == "thigh") return 1;
  if (b.segment == "shank") return 2;
  if (b.segment == "upper") return kUpper;
  if (b.segment == "fore") return kFore;
  if (b.segment == "skull") return kHead;
  if (starts("toe")) return kToes;
  if (b.segment == "foot") return 3;
  if (b.segment != "hand") return -1;
  if (starts("mc0")) return kHand + 1;
  if (name[0] == 'f' && name[1] >= '0' && name[1] <= '4') { const int i = name[1] - '0'; return kHand + 1 + 3 * i + (i ? name[2] - '1' : name[2] - '0'); }
  return kHand;
}
int mirrored(int joint) {
  if (joint >= 1 && joint <= 5) return joint + 5;
  if (joint >= kHand && joint < kHand + 16) return joint + 16;
  return joint == kToes || joint == kKneecapLeft || joint == kBladeLeft || joint == kCollarLeft ? joint + 1 : joint;
}
}  // namespace

Body whole_body(std::span<const Bone> skeleton) {
  Body body = left_leg(skeleton);
  body.bones.clear();
  for (const auto& b : skeleton) {
    const int joint = carrier(b);
    if (joint < 0) continue;
    body.bones.push_back(b); body.bones.back().joint = joint;
    body.bones.back().thin = b.segment == "skull" || b.segment == "hand" || b.segment == "foot";
    // Paired bones are stored once, for the left side.
    if (b.name.back() != 'L') continue;
    Bone twin = b;
    twin.name.back() = 'R'; twin.middle.x = -twin.middle.x;
    for (auto& a : twin.axes) a.x = -a.x;
    twin.joint = mirrored(joint); twin.thin = body.bones.back().thin;
    body.bones.push_back(std::move(twin));
  }
  for (auto& m : body.muscles) for (auto& p : m.path) if (p.joint == 4) p.joint = kKneecapLeft;

  constexpr float cm3 = 1000;
  constexpr int c = kChest, h = kHead, b = kBladeLeft, k = kCollarLeft;
  const std::vector<Muscle> top{
      {"rectus abdominis", 110 * cm3, {{0, {18, 900, -20}}, {kSpine, {30, 985, 10}}, {kSpine + 3, {36, 1090, 22}}, {c, {42, 1225, 26}}}, .04f, .04f, "belly"},
      {"external oblique front", 70 * cm3, {{c, {112, 1195, -6}}, {kSpine + 3, {84, 1110, -8}}, {0, {58, 985, 8}}}, .02f, .06f, "belly", 6},
      {"external oblique side", 80 * cm3, {{c, {136, 1185, -48}}, {kSpine + 3, {114, 1100, -48}}, {0, {118, 1022, -40}}}, .02f, .04f, "belly", 6},
      {"external oblique back", 50 * cm3, {{c, {124, 1140, -88}}, {kSpine + 2, {112, 1080, -84}}, {0, {124, 1028, -84}}}, .02f, .04f, "belly", 6},
      {"quadratus lumborum", 40 * cm3, {{0, {62, 1035, -108}}, {kSpine + 2, {52, 1080, -98}}, {c, {48, 1125, -92}}}, .02f, .02f, "back"},
      {"longissimus", 230 * cm3, {{0, {30, 965, -168}}, {kSpine + 2, {34, 1080, -112}}, {kSpine + 6, {34, 1200, -110}}, {kSpine + 11, {32, 1330, -146}}, {kSpine + 16, {26, 1425, -140}}}, .08f, .06f, "back"},
      {"iliocostalis", 120 * cm3, {{0, {60, 1005, -146}}, {kSpine + 3, {72, 1105, -102}}, {kSpine + 7, {80, 1220, -122}}, {kSpine + 11, {76, 1320, -150}}}, .08f, .06f, "back"},
      {"latissimus upper", 80 * cm3, {{c, {14, 1240, -148}}, {c, {90, 1250, -152}}, {c, {148, 1310, -124}}, upper(.22f, 8, -14)}, .08f, .10f, "back", 4},
      {"latissimus middle", 90 * cm3, {{kSpine + 4, {18, 1135, -124}}, {c, {92, 1175, -122}}, {c, {148, 1270, -112}}, upper(.24f, 6, -14)}, .14f, .10f, "back", 4},
      {"latissimus lower", 70 * cm3, {{kSpine + 1, {66, 1060, -130}}, {kSpine + 5, {106, 1130, -108}}, {c, {146, 1235, -96}}, upper(.26f, 5, -14)}, .16f, .10f, "back", 4},
      {"trapezius upper", 60 * cm3, {{h, {10, 1560, -114}}, {kSpine + 18, {42, 1480, -112}}, {c, {104, 1440, -112}}, {b, {158, 1440, -96}}}, .04f, .04f, "shoulders", 5},
      {"trapezius middle", 65 * cm3, {{kSpine + 16, {8, 1424, -152}}, {c, {70, 1420, -154}}, {b, {148, 1432, -122}}}, .04f, .06f, "shoulders", 5},
      {"trapezius lower", 50 * cm3, {{kSpine + 8, {8, 1250, -148}}, {c, {42, 1330, -162}}, {b, {104, 1405, -150}}}, .06f, .08f, "shoulders", 5},
      {"rhomboids", 35 * cm3, {{kSpine + 15, {10, 1400, -146}}, {c, {48, 1355, -154}}, {b, {78, 1315, -152}}}, .02f, .02f, "back"},
      {"serratus upper", 30 * cm3, {{c, {134, 1335, -30}}, {c, {146, 1345, -88}}, {b, {98, 1370, -146}}}, .02f, .02f, "chest", 3},
      {"serratus middle", 35 * cm3, {{c, {146, 1272, -30}}, {c, {152, 1290, -90}}, {b, {98, 1320, -150}}}, .02f, .02f, "chest", 3},
      {"serratus lower", 35 * cm3, {{c, {142, 1208, -36}}, {c, {146, 1240, -92}}, {b, {104, 1272, -148}}}, .02f, .02f, "chest", 3},
      {"pectoralis upper", 70 * cm3, {{c, {52, 1402, -30}}, {c, {108, 1384, -30}}, upper(.24f, 16, 8)}, .02f, .14f, "chest", 2},
      {"pectoralis middle", 120 * cm3, {{c, {20, 1330, 14}}, {c, {84, 1336, 14}}, {c, {136, 1358, -28}}, upper(.25f, 18, 6)}, .02f, .12f, "chest", 2},
      {"pectoralis lower", 70 * cm3, {{c, {32, 1258, 26}}, {c, {90, 1290, 28}}, {c, {138, 1342, -26}}, upper(.27f, 18, 3)}, .02f, .14f, "chest", 2},
      {"pectoralis minor", 25 * cm3, {{c, {88, 1290, 16}}, {c, {110, 1340, -14}}, {b, {128, 1390, -48}}}, .04f, .10f, "chest"},
      {"infraspinatus", 60 * cm3, {{b, {80, 1330, -160}}, {b, {128, 1368, -156}}, upper(.02f, -16, 22)}, .02f, .10f, "shoulders"},
      {"teres major", 40 * cm3, {{b, {112, 1268, -154}}, {b, {146, 1318, -138}}, upper(.24f, 0, -14)}, .02f, .08f, "shoulders"},
      {"supraspinatus", 25 * cm3, {{b, {78, 1408, -140}}, {b, {126, 1428, -116}}, upper(-.02f, 0, 22)}, .02f, .10f, "shoulders"},
      {"subscapularis", 55 * cm3, {{b, {88, 1325, -140}}, {b, {132, 1365, -112}}, upper(.05f, 12, -12)}, .02f, .10f, "shoulders"},
      {"deltoid front", 65 * cm3, {{k, {126, 1424, -42}}, upper(.10f, 36, 14), upper(.46f, 8, 18)}, .02f, .10f, "shoulders", 7},
      {"deltoid middle", 90 * cm3, {{b, {178, 1430, -90}}, upper(.16f, -2, 38), upper(.48f, 2, 18)}, .02f, .10f, "shoulders", 7},
      {"deltoid back", 65 * cm3, {{b, {112, 1420, -146}}, upper(.12f, -38, 14), upper(.46f, -5, 18)}, .04f, .10f, "shoulders", 7},
      {"coracobrachialis", 20 * cm3, {{b, {138, 1396, -68}}, upper(.25f, 8, -16), upper(.5f, 4, -10)}, .02f, .02f, "arms"},
      {"biceps", 115 * cm3, {{b, {146, 1402, -64}}, upper(.36f, 22, -4), upper(.66f, 24, -4), upper(.96f, 18, -5), fore(.16f, 5, -8)}, .16f, .16f, "arms"},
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
      {"pronator teres", 20 * cm3, {upper(.93f, 4, -18), fore(.2f, 12, -16), fore(.5f, 7, -10)}, .02f, .06f, "forearms"},
      {"sternocleidomastoid", 30 * cm3, {{c, {20, 1402, -26}}, {kSpine + 19, {34, 1485, -64}}, {h, {54, 1568, -88}}}, .06f, .06f, "neck"},
      {"scalenes", 22 * cm3, {{c, {40, 1405, -72}}, {kSpine + 18, {30, 1455, -78}}, {kSpine + 20, {24, 1510, -76}}}, .02f, .02f, "neck"},
      {"splenius", 40 * cm3, {{kSpine + 16, {10, 1435, -132}}, {kSpine + 19, {28, 1500, -106}}, {h, {42, 1566, -102}}}, .04f, .04f, "neck"},
      {"semispinalis", 42 * cm3, {{kSpine + 15, {14, 1405, -134}}, {kSpine + 18, {14, 1480, -112}}, {h, {14, 1564, -114}}}, .04f, .04f, "neck"},
      // Head: chewing muscles between skull and jaw, and the thin ones of the face.
      {"temporalis", 18 * cm3, {{h, {66, 1668, -45}}, {h, {65, 1640, -28}}, {h, {54, 1598, -16}}}, .02f, .16f, "head"},
      {"masseter", 18 * cm3, {{h, {55, 1612, -20}}, {h, {54, 1590, -32}}, {h, {46, 1564, -45}}}, .04f, .04f, "head"},
      {"buccinator", 3 * cm3, {{h, {40, 1590, -14}}, {h, {34, 1588, 6}}, {h, {24, 1580, 19}}}, .04f, .04f, "head"},
      {"zygomaticus", 2.5f * cm3, {{h, {48, 1612, 6}}, {h, {39, 1598, 16}}, {h, {27, 1584, 23}}}, .04f, .04f, "head"},
      {"orbicularis oculi upper", 1.5f * cm3, {{h, {15, 1629, 25}}, {h, {32, 1645, 26}}, {h, {51, 1630, 14}}}, .04f, .04f, "head"},
      {"orbicularis oculi lower", 1.5f * cm3, {{h, {15, 1627, 25}}, {h, {32, 1613, 23}}, {h, {51, 1628, 13}}}, .04f, .04f, "head"},
      {"orbicularis oris upper", 1.5f * cm3, {{h, {3, 1589, 28}}, {h, {13, 1589, 26}}, {h, {23, 1585, 19}}}, .02f, .04f, "head"},
      {"orbicularis oris lower", 1.5f * cm3, {{h, {3, 1567, 27}}, {h, {14, 1568, 24}}, {h, {25, 1576, 18}}}, .02f, .04f, "head"},
      {"frontalis", 4 * cm3, {{h, {25, 1702, 6}}, {h, {27, 1676, 18}}, {h, {27, 1652, 24}}}, .02f, .02f, "head"},
      // Hand: the balls of the thumb and of the little finger, and what fills the palm between the metacarpals.
      {"thenar", 12 * cm3, {{kHand, {440, 1067, 86}}, {kHand + 1, {429, 1057, 108}}, {kHand + 2, {427, 1053, 127}}}, .02f, .08f, "hands"},
      {"adductor pollicis", 7 * cm3, {{kHand, {472, 1040, 107}}, {kHand, {451, 1048, 121}}, {kHand + 2, {433, 1051, 130}}}, .02f, .08f, "hands"},
      {"hypothenar", 11 * cm3, {{kHand, {461, 1050, 58}}, {kHand, {477, 1027, 76}}, {kHand + 13, {491, 1010, 90}}}, .02f, .08f, "hands"},
      {"interosseus first", 4 * cm3, {{kHand + 1, {438, 1068, 105}}, {kHand, {453, 1058, 122}}, {kHand + 4, {473, 1035, 141}}}, .02f, .10f, "hands"},
      {"interosseus second", 3 * cm3, {{kHand, {465, 1062, 100}}, {kHand, {473, 1047, 115}}, {kHand + 7, {483, 1031, 130}}}, .02f, .10f, "hands"},
      {"interosseus third", 3 * cm3, {{kHand, {473, 1054, 87}}, {kHand, {482, 1040, 102}}, {kHand + 10, {492, 1024, 116}}}, .02f, .10f, "hands"},
      {"interosseus fourth", 3 * cm3, {{kHand, {476, 1047, 76}}, {kHand, {485, 1033, 89}}, {kHand + 13, {494, 1018, 102}}}, .02f, .10f, "hands"},
      // Foot: the sole between heel and toes, and the short muscle on its back.
      {"abductor hallucis", 18 * cm3, {{3, {176, 60, -104}}, {3, {163, 56, -45}}, {kToes, {154, 50, 28}}}, .02f, .20f, "feet"},
      {"flexor digitorum brevis", 20 * cm3, {{3, {188, 48, -108}}, {3, {187, 45, -45}}, {kToes, {188, 43, 28}}}, .04f, .30f, "feet"},
      {"abductor digiti minimi", 13 * cm3, {{3, {200, 50, -108}}, {3, {214, 45, -48}}, {kToes, {222, 43, 18}}}, .02f, .16f, "feet"},
      {"extensor digitorum brevis", 8 * cm3, {{3, {197, 82, -74}}, {3, {192, 88, -35}}, {kToes, {184, 68, 26}}}, .02f, .30f, "feet"},
      {"interossei of the foot", 10 * cm3, {{3, {196, 64, -42}}, {3, {196, 58, -8}}, {kToes, {198, 50, 28}}}, .04f, .16f, "feet"},
  };
  body.muscles.insert(body.muscles.end(), top.begin(), top.end());
  for (auto& m : body.muscles) { const std::string_view group = m.group; m.thin = group == "head" || group == "hands" || group == "feet"; }
  body.hinges.push_back({c, kUpper, {164, 1390, -88}, {.674f, -.738f, .012f}, 95});
  body.hinges.push_back({kUpper, kFore, {332, 1206, -85}, {.674f, -.738f, .012f}, 80});
  body.calm.push_back({{95, 895, -180}, 120, .85f});               // the buttock lies under thick fat
  body.fine.push_back({{150, 1350, -90}, 90, 12});
  body.depots = {{{55, 1010, 30}, 110, 1.45f}, {{130, 1060, -70}, 80, 1.35f}, {{150, 930, -90}, 90, 1.25f}, {{95, 895, -190}, 100, 1.2f}, {{120, 760, -60}, 130, 1.15f},
                 {{70, 1240, -130}, 110, 1}, {{85, 1300, 40}, 90, .9f}, {{230, 1310, -110}, 80, 1.1f}, {{390, 1130, -20}, 130, .5f}, {{145, 511, -59}, 80, .6f},
                 {{160, 330, -80}, 150, .55f}, {{180, 90, -60}, 110, .3f}, {{470, 1040, 90}, 90, .25f}, {{40, 1480, -80}, 80, .7f}, {{0, 1610, -40}, 130, .35f}};

  // The mirror. A bundle of a fan must not join one of the other side.
  const auto flip = [](Vec v) { return Vec{-v.x, v.y, v.z}; };
  const std::size_t half = body.muscles.size();
  for (std::size_t i = 0; i < half; ++i) {
    Muscle m = body.muscles[i];
    if (m.fan) m.fan += 16;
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

JointSkin whole_body_skin(std::span<const float> rest, std::span<const int> tri, std::span<const std::uint8_t> index, std::span<const float> weight) {
  constexpr int hand = kHand, toes = kToes;                       // sixteen joints for each hand, one for the toes of each foot
  std::vector<Hinge> hinges;
  std::vector<JointSkin::Limb> limbs;
  std::vector<int> arms{4, 5, 9, 10};
  for (int i = hand; i < toes; ++i) arms.push_back(i);
  for (const int side : {0, 1}) {
    const int o = 5 * side; const float d = side ? -1.f : 1.f;
    hinges.push_back({0, 1 + o, {103 * d, 907, -92}, {0, -1, 0}, 160});
    limbs.push_back({{1 + o, 2 + o, 3 + o, toes + side}, arms, true});
    hinges.push_back({1 + o, 2 + o, {145 * d, 511, -59}, {0, -1, 0}, 115});
    limbs.push_back({{2 + o, 3 + o, toes + side}, {}, false});
    hinges.push_back({kUpper + o, kFore + o, {332 * d, 1206, -85}, {.674f * d, -.738f, .012f}, 85});
    limbs.push_back({{kFore + o}, {}, false});
    for (int i = 0; i < 16; ++i) limbs.back().joints.push_back(hand + 16 * side + i);
  }
  // Skin over a shoulder blade goes with the blade as far as it lies on it.
  std::vector<std::uint8_t> joint(index.begin(), index.end()); std::vector<float> share(weight.begin(), weight.end());
  for (std::size_t v = 0; v + 2 < rest.size() && 4 * v / 3 + 3 < joint.size(); v += 3) {
    const float x = std::abs(rest[v]), y = rest[v + 1], q = rest[v + 2];
    if (q > -70) continue;
    const float dx = (x - 118) / 62, dy = (y - 1345) / 95, far = dx * dx + dy * dy, part = std::max(0.f, 1 - far) * std::min(1.f, (-70 - q) / 40);
    if (part <= 0) continue;
    const std::size_t first = 4 * v / 3;
    float chest = 0; std::size_t least = first;
    for (std::size_t k = first; k < first + 4; ++k) {
      if (joint[k] >= kSpine && joint[k] < kHead) { chest += share[k] * part * .8f; share[k] *= 1 - part * .8f; }
      if (share[k] < share[least]) least = k;
    }
    // Only four joints fit: the weakest one makes room.
    const float rest_sum = 1 - share[least];
    joint[least] = static_cast<std::uint8_t>(rest[v] > 0 ? kBladeLeft : kBladeRight); share[least] = chest;
    const float sum = rest_sum > 0 ? 1 / (share[first] + share[first + 1] + share[first + 2] + share[first + 3]) : 1.f;
    for (std::size_t k = first; k < first + 4; ++k) share[k] *= sum;
  }
  return JointSkin(rest, tri, joint, share, std::move(hinges), limbs);
}

namespace {
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float norm(Vec a) { return std::sqrt(dot(a, a)); }
Vec column(const Pose& p, int i) { return i == 0 ? Vec{p.row[0].x, p.row[1].x, p.row[2].x} : i == 1 ? Vec{p.row[0].y, p.row[1].y, p.row[2].y} : Vec{p.row[0].z, p.row[1].z, p.row[2].z}; }
Vec turned(const Pose& p, Vec v) { return {dot(p.row[0], v), dot(p.row[1], v), dot(p.row[2], v)}; }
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
}  // namespace

std::vector<Pose> whole_body_poses(std::span<const Pose> rig) {
  if (rig.size() < static_cast<std::size_t>(kRigJoints)) throw std::invalid_argument("whole body: the rig has too few joints");
  std::vector<Pose> out(rig.begin(), rig.begin() + kRigJoints);
  out.resize(kBodyJoints);
  const Pose& chest = rig[kChest];
  for (const int side : {0, 1}) {
    const auto z = [](int i) { return static_cast<std::size_t>(i); };
    const float d = side ? -1.f : 1.f;
    const Pose &thigh = rig[z(1 + 5 * side)], &shank = rig[z(2 + 5 * side)], &arm = rig[z(4 + 5 * side)];
    out[z(kKneecapLeft + side)] = about(thigh, {145 * d, 511, -59}, between(thigh, shank) * .7f);
    // The blade lies on the ribs: it turns in its own plane and swings around the chest, but hardly tilts off it.
    const Vec lift = between(chest, arm), plane{.4f * d, 0, -.917f}, up{0, 1, 0}, tilt = cross(up, plane);
    const Vec turn = plane * (.30f * dot(lift, plane)) + up * (.22f * dot(lift, up)) + tilt * (.08f * dot(lift, tilt));
    const Vec shoulder{164 * d, 1390, -88}, root{16 * d, 1402, -34}, tip{164 * d, 1432, -92};
    // Its lower corner stays on the oval of the ribs: what would swing out to the side goes around to the front.
    const Vec corner{112 * d, 1250, -150}, heart{0, 1250, -62};
    const auto level = [&](Vec p) { const float x = (p.x - heart.x) / 150, q = (p.z - heart.z) / 100; return std::sqrt(x * x + q * q); };
    const Pose swung = about(Pose{}, shoulder, turn);
    const Vec out_there = turned(swung, corner) + swung.move;
    const float fit = level(corner) / std::max(.2f, level(out_there));
    const Vec wanted = Vec{heart.x + (out_there.x - heart.x) * fit, out_there.y, heart.z + (out_there.z - heart.z) * fit} - shoulder, had = out_there - shoulder;
    const Vec round = cross(had, wanted); const float bent = norm(round);
    const Pose wrap = about(Pose{}, shoulder, bent > 1e-3f ? round * (std::atan2(bent, dot(had, wanted)) / bent) : Vec{});
    const auto join = [](const Pose& a, const Pose& b) {              // first b, then a
      Pose c; const Vec x = turned(a, column(b, 0)), y = turned(a, column(b, 1)), w = turned(a, column(b, 2));
      c.row = {{{x.x, y.x, w.x}, {x.y, y.y, w.y}, {x.z, y.z, w.z}}}; c.move = turned(a, b.move) + a.move;
      return c;
    };
    const Pose blade = out[z(kBladeLeft + side)] = join(chest, join(wrap, swung));
    // The collar bone reaches from the breastbone to wherever the tip of the shoulder went.
    const Vec there = turned(blade, tip) + blade.move - chest.move;
    const Vec now = Vec{dot(column(chest, 0), there), dot(column(chest, 1), there), dot(column(chest, 2), there)} - root, then = tip - root;
    const Vec axis = cross(then, now); const float s = norm(axis);
    out[z(kCollarLeft + side)] = about(chest, root, s > 1e-3f ? axis * (std::atan2(s, dot(then, now)) / s) : Vec{});
  }
  return out;
}
}  // namespace rengine::lsg::living
