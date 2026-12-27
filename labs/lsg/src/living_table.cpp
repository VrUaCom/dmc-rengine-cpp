#include "rengine/lsg/joint_skin.hpp"

#include <cstdlib>
#include <string_view>
#include <utility>

// The table of the whole body, in mm on the Ada carrier at rest. The left half is written down, the right half is
// its mirror. Paths and volumes are authored after anatomy, not measured on a person.
namespace rengine::lsg::living {
namespace {
constexpr int kSpine = 11, kChest = kSpine + 12, kHead = kSpine + 24, kUpper = 4, kFore = 5;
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
  if (starts("cost") || starts("stern") || b.segment == "girdle") return kChest;
  if (b.segment == "thigh") return 1;
  if (b.segment == "shank") return 2;
  if (b.segment == "upper") return kUpper;
  if (b.segment == "fore") return kFore;
  return -1;
}
int mirrored(int joint) {
  if (joint >= 1 && joint <= 5) return joint + 5;
  return joint == kKneecapLeft ? kKneecapRight : joint;
}
}  // namespace

Body whole_body(std::span<const Bone> skeleton) {
  Body body = left_leg(skeleton);
  body.bones.clear();
  for (const auto& b : skeleton)
    if (const int joint = carrier(b); joint >= 0) { body.bones.push_back(b); body.bones.back().joint = joint;
      // Paired bones are stored once, for the left side.
      if (b.name.back() != 'L') continue;
      Bone twin = b;
      twin.name.back() = 'R'; twin.middle.x = -twin.middle.x;
      for (auto& a : twin.axes) a.x = -a.x;
      twin.joint = mirrored(joint);
      body.bones.push_back(std::move(twin));
    }
  for (auto& m : body.muscles) for (auto& p : m.path) if (p.joint == 4) p.joint = kKneecapLeft;

  constexpr float cm3 = 1000;
  constexpr int c = kChest, h = kHead;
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
      {"trapezius upper", 60 * cm3, {{h, {10, 1560, -114}}, {kSpine + 18, {42, 1480, -112}}, {c, {104, 1440, -112}}, {c, {158, 1440, -96}}}, .04f, .04f, "shoulders", 5},
      {"trapezius middle", 65 * cm3, {{kSpine + 16, {8, 1424, -152}}, {c, {70, 1420, -154}}, {c, {148, 1432, -122}}}, .04f, .06f, "shoulders", 5},
      {"trapezius lower", 50 * cm3, {{kSpine + 8, {8, 1250, -148}}, {c, {42, 1330, -162}}, {c, {104, 1405, -150}}}, .06f, .08f, "shoulders", 5},
      {"rhomboids", 35 * cm3, {{kSpine + 15, {10, 1400, -146}}, {c, {48, 1355, -154}}, {c, {78, 1315, -152}}}, .02f, .02f, "back"},
      {"serratus upper", 30 * cm3, {{c, {134, 1335, -30}}, {c, {146, 1345, -88}}, {c, {98, 1370, -146}}}, .02f, .02f, "chest", 3},
      {"serratus middle", 35 * cm3, {{c, {146, 1272, -30}}, {c, {152, 1290, -90}}, {c, {98, 1320, -150}}}, .02f, .02f, "chest", 3},
      {"serratus lower", 35 * cm3, {{c, {142, 1208, -36}}, {c, {146, 1240, -92}}, {c, {104, 1272, -148}}}, .02f, .02f, "chest", 3},
      {"pectoralis upper", 70 * cm3, {{c, {52, 1402, -30}}, {c, {108, 1384, -30}}, upper(.24f, 16, 8)}, .02f, .14f, "chest", 2},
      {"pectoralis middle", 120 * cm3, {{c, {20, 1330, 14}}, {c, {84, 1336, 14}}, {c, {136, 1358, -28}}, upper(.25f, 18, 6)}, .02f, .12f, "chest", 2},
      {"pectoralis lower", 70 * cm3, {{c, {32, 1258, 26}}, {c, {90, 1290, 28}}, {c, {138, 1342, -26}}, upper(.27f, 18, 3)}, .02f, .14f, "chest", 2},
      {"pectoralis minor", 25 * cm3, {{c, {88, 1290, 16}}, {c, {110, 1340, -14}}, {c, {128, 1390, -48}}}, .04f, .10f, "chest"},
      {"infraspinatus", 60 * cm3, {{c, {80, 1330, -160}}, {c, {128, 1368, -156}}, upper(.02f, -16, 22)}, .02f, .10f, "shoulders"},
      {"teres major", 40 * cm3, {{c, {112, 1268, -154}}, {c, {146, 1318, -138}}, upper(.24f, 0, -14)}, .02f, .08f, "shoulders"},
      {"supraspinatus", 25 * cm3, {{c, {78, 1408, -140}}, {c, {126, 1428, -116}}, upper(-.02f, 0, 22)}, .02f, .10f, "shoulders"},
      {"subscapularis", 55 * cm3, {{c, {88, 1325, -140}}, {c, {132, 1365, -112}}, upper(.05f, 12, -12)}, .02f, .10f, "shoulders"},
      {"deltoid front", 65 * cm3, {{c, {126, 1424, -42}}, upper(.10f, 36, 14), upper(.46f, 8, 18)}, .02f, .10f, "shoulders", 7},
      {"deltoid middle", 90 * cm3, {{c, {178, 1430, -90}}, upper(.16f, -2, 38), upper(.48f, 2, 18)}, .02f, .10f, "shoulders", 7},
      {"deltoid back", 65 * cm3, {{c, {112, 1420, -146}}, upper(.12f, -38, 14), upper(.46f, -5, 18)}, .04f, .10f, "shoulders", 7},
      {"coracobrachialis", 20 * cm3, {{c, {138, 1396, -68}}, upper(.25f, 8, -16), upper(.5f, 4, -10)}, .02f, .02f, "arms"},
      {"biceps", 115 * cm3, {{c, {146, 1402, -64}}, upper(.36f, 22, -4), upper(.66f, 24, -4), upper(.96f, 18, -5), fore(.16f, 5, -8)}, .16f, .16f, "arms"},
      {"brachialis", 85 * cm3, {upper(.44f, 11, 6), upper(.76f, 13, 3), fore(.10f, 3, -4)}, .02f, .10f, "arms"},
      {"triceps long", 105 * cm3, {{c, {158, 1362, -112}}, upper(.35f, -20, -14), upper(.65f, -23, -8), upper(.96f, -24, -2), fore(-.02f, -18, -2)}, .04f, .22f, "arms"},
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
  };
  body.muscles.insert(body.muscles.end(), top.begin(), top.end());
  body.hinges.push_back({kUpper, kFore, {332, 1206, -85}, {.674f, -.738f, .012f}, 80});
  body.calm.push_back({{95, 895, -180}, 120, .85f});               // the buttock lies under thick fat
  body.fine.push_back({{150, 1350, -90}, 90, 12});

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
  const auto calm = body.calm;
  for (const auto& k : calm) if (k.centre.x > 0) body.calm.push_back({flip(k.centre), k.radius, k.amount});
  return body;
}

JointSkin whole_body_skin(std::span<const float> rest, std::span<const int> tri, std::span<const std::uint8_t> index, std::span<const float> weight) {
  constexpr int hand = kSpine + 25, toes = hand + 32;             // sixteen joints for each hand, one for the toes of each foot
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
  return JointSkin(rest, tri, index, weight, std::move(hinges), limbs);
}
}  // namespace rengine::lsg::living
