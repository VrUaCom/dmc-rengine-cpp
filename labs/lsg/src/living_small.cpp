#include "living_places.hpp"

// The smallest muscles of the left half: eyes, ears, palate, throat, voice, the muscles from one vertebra to the next,
// the floor of the pelvis, and the last ones of hand and foot. In mm on the Ada carrier at rest, as living_deep.cpp.
namespace rengine::lsg::living {
namespace {
constexpr float cm3 = 1000;
constexpr int c = kChest, h = kHead, s = kSpine, w = kHand;

// Measured on the scan: the tip of the left transverse process and of the spinous process, from the fifth lumbar
// vertebra (0) over the twelfth (5) and the first thoracic (16) up to the first of the neck (23).
struct Vertebra { Vec side, back; };
constexpr Vertebra kVertebrae[24] = {
    {{47, 1034, -93}, {2, 1015, -128}}, {{38, 1060, -84}, {0, 1038, -117}}, {{35, 1082, -78}, {0, 1063, -112}}, {{34, 1104, -81}, {0, 1082, -105}},
    {{29, 1133, -83}, {0, 1111, -108}}, {{16, 1164, -97}, {0, 1134, -110}}, {{20, 1187, -101}, {0, 1164, -118}}, {{25, 1206, -109}, {0, 1181, -122}},
    {{26, 1241, -119}, {0, 1208, -125}}, {{27, 1261, -122}, {0, 1236, -131}}, {{32, 1298, -129}, {0, 1261, -135}}, {{30, 1332, -131}, {0, 1298, -137}},
    {{31, 1354, -128}, {0, 1318, -140}}, {{31, 1382, -119}, {0, 1361, -142}}, {{28, 1415, -108}, {0, 1384, -140}}, {{31, 1440, -101}, {0, 1412, -130}},
    {{32, 1458, -88}, {0, 1437, -125}}, {{28, 1469, -76}, {0, 1462, -121}}, {{26, 1484, -70}, {0, 1482, -112}}, {{25, 1505, -69}, {0, 1494, -106}},
    {{23, 1524, -72}, {0, 1508, -102}}, {{25, 1544, -70}, {0, 1523, -103}}, {{21, 1561, -70}, {0, 1545, -103}}, {{36, 1586, -75}, {0, 1585, -97}}};
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float t) { return {a.x * t, a.y * t, a.z * t}; }
Vec mix(Vec a, Vec b, float t) { return a + (b - a) * t; }

// From one vertebra to the next.
void segments(std::vector<Muscle>& out) {
  const auto add = [&](std::string name, float volume, int a, Vec from, Vec middle, int b, Vec to) {
    out.push_back({std::move(name), volume, {{s + a, from}, {s + a, middle}, {s + b, to}}, .08f, .08f, "back"});
  };
  for (int v = 5; v < 16; ++v) {                                   // turns the vertebra above
    const Vec from = kVertebrae[v].side + Vec{-6, 1, -4}, to = mix(kVertebrae[v + 1].back, kVertebrae[v + 1].side, .22f) + Vec{0, 2, -2};
    add("rotator " + std::to_string(v - 4), .7f * cm3, v, from, mix(from, to, .5f) + Vec{0, 0, -4}, v + 1, to);
  }
  for (const int v : {0, 1, 2, 3, 4, 16, 17, 18, 19, 20, 21}) {    // between the spines: only the neck and the loin have them
    const Vec from = kVertebrae[v].back + Vec{5, 4, 7}, to = kVertebrae[v + 1].back + Vec{5, -4, 7};
    add("interspinalis " + std::to_string(v + 1), (v < 5 ? 1.2f : .4f) * cm3, v, from, mix(from, to, .5f), v + 1, to);
  }
  for (const int v : {0, 1, 2, 3, 4, 16, 17, 18, 19, 20, 21, 22}) { // between the transverse processes
    const Vec from = kVertebrae[v].side + Vec{-4, 4, 0}, to = kVertebrae[v + 1].side + Vec{-4, -4, 0};
    add("intertransversarius " + std::to_string(v + 1), (v < 5 ? 1.5f : .4f) * cm3, v, from, mix(from, to, .5f), v + 1, to);
  }
  for (int v = 6; v < 18; ++v) {                                   // lifts the rib below: from the vertebra above it
    const Vec from = kVertebrae[v].side + Vec{0, -3, -2}, below = kVertebrae[v - 1].side, to = below + Vec{20, -2, v > 15 ? 2.f : -9.f};
    out.push_back({"levator costae " + std::to_string(18 - v), (v < 10 ? 2.f : .8f) * cm3, {{s + v, from}, {s + v, mix(from, to, .5f) + Vec{0, 0, v > 15 ? -2.f : -7.f}}, {c, to}}, .08f, .08f, "back"});
  }
}
}  // namespace

std::vector<Muscle> small_muscles() {
  std::vector<Muscle> inner{
      // Inside the ribs, over two spaces at a time.
      {"subcostalis 1", 1.2f * cm3, {{c, {52, 1136, -94}}, {c, {54, 1158, -101}}, {c, {52, 1182, -107}}}, .10f, .10f, "breath"},
      {"subcostalis 2", 1.2f * cm3, {{c, {55, 1166, -100}}, {c, {58, 1188, -106}}, {c, {58, 1212, -112}}}, .10f, .10f, "breath"},
      {"subcostalis 3", 1.2f * cm3, {{c, {60, 1196, -107}}, {c, {62, 1218, -112}}, {c, {62, 1244, -117}}}, .10f, .10f, "breath"},
  };
  for (auto& m : inner) m.inner = true;
  std::vector<Muscle> out{
      // The eye: four straight, two slanting, and the one that lifts the lid.
      {"rectus superior of the eye", .22f * cm3, {{h, {21, 1634, -22}}, {h, {29, 1646, -4}}, {h, {30, 1649, 9}}}, .06f, .20f, "eyes"},
      {"rectus inferior of the eye", .22f * cm3, {{h, {21, 1628, -22}}, {h, {29, 1617, -4}}, {h, {30, 1614, 9}}}, .06f, .20f, "eyes"},
      {"rectus medialis of the eye", .22f * cm3, {{h, {18, 1631, -22}}, {h, {16, 1631, -5}}, {h, {13, 1631, 6}}}, .06f, .14f, "eyes"},
      {"rectus lateralis of the eye", .22f * cm3, {{h, {24, 1631, -22}}, {h, {44, 1631, -5}}, {h, {48, 1631, 7}}}, .06f, .24f, "eyes"},
      {"obliquus superior of the eye", .2f * cm3, {{h, {17, 1637, -21}}, {h, {16, 1643, -3}}, {h, {18, 1646, 9}}, {h, {29, 1650, 5}}}, .06f, .40f, "eyes"},
      {"obliquus inferior of the eye", .22f * cm3, {{h, {19, 1618, 17}}, {h, {31, 1614, 13}}, {h, {43, 1620, 9}}}, .04f, .06f, "eyes"},
      {"levator palpebrae", .4f * cm3, {{h, {21, 1637, -21}}, {h, {29, 1649, -4}}, {h, {31, 1652, 9}}, {h, {31, 1648, 18}}}, .06f, .24f, "eyes"},
      // The ear, outside and inside.
      {"auricularis anterior", .3f * cm3, {{h, {70, 1640, -44}}, {h, {71, 1636, -54}}, {h, {72, 1632, -64}}}, .06f, .10f, "head"},
      {"auricularis superior", .5f * cm3, {{h, {71, 1674, -68}}, {h, {73, 1660, -70}}, {h, {74, 1646, -72}}}, .06f, .10f, "head"},
      {"auricularis posterior", .3f * cm3, {{h, {63, 1624, -106}}, {h, {67, 1624, -98}}, {h, {71, 1624, -89}}}, .06f, .10f, "head"},
      {"temporoparietalis", .8f * cm3, {{h, {66, 1686, -50}}, {h, {70, 1672, -50}}, {h, {72, 1658, -52}}}, .06f, .06f, "head"},
      {"tensor tympani", .05f * cm3, {{h, {30, 1612, -52}}, {h, {36, 1616, -57}}, {h, {42, 1620, -62}}}, .06f, .20f, "head"},
      {"stapedius", .02f * cm3, {{h, {48, 1621, -71}}, {h, {47, 1621, -68}}, {h, {46, 1621, -65}}}, .06f, .20f, "head"},
      // The last ones of the face.
      {"levator labii alaeque nasi", .4f * cm3, {{h, {10, 1632, 24}}, {h, {14, 1619, 24}}, {h, {18, 1603, 21}}}, .04f, .04f, "head"},
      {"depressor septi", .2f * cm3, {{h, {5, 1590, 38}}, {h, {6, 1595, 40}}, {h, {5, 1600, 42}}}, .04f, .04f, "head"},
      {"dilator naris", .2f * cm3, {{h, {15, 1603, 21}}, {h, {15, 1607, 24}}, {h, {13, 1611, 28}}}, .04f, .04f, "head"},
      {"depressor supercilii", .3f * cm3, {{h, {8, 1634, 25}}, {h, {10, 1641, 27}}, {h, {13, 1648, 26}}}, .04f, .04f, "head"},
      // Tongue, palate and throat.
      {"genioglossus", 6 * cm3, {{h, {4, 1553, 11}}, {h, {4, 1561, -6}}, {h, {4, 1568, -24}}}, .06f, .04f, "throat"},
      {"hyoglossus", 2 * cm3, {{h, {14, 1543, -42}}, {h, {19, 1556, -34}}, {h, {17, 1572, -26}}}, .04f, .06f, "throat"},
      {"styloglossus", 1.5f * cm3, {{h, {43, 1590, -56}}, {h, {27, 1578, -38}}, {h, {18, 1574, -14}}}, .10f, .06f, "throat"},
      {"palatoglossus", .5f * cm3, {{h, {8, 1590, -38}}, {h, {17, 1582, -36}}, {h, {17, 1570, -30}}}, .04f, .06f, "throat"},
      {"palatopharyngeus", 1.5f * cm3, {{h, {7, 1589, -41}}, {h, {13, 1566, -47}}, {s + 20, {14, 1524, -47}}}, .04f, .10f, "throat"},
      {"uvula", .2f * cm3, {{h, {2, 1595, -31}}, {h, {2, 1591, -39}}, {h, {2, 1584, -43}}}, .04f, .04f, "throat"},
      {"tensor veli palatini", .8f * cm3, {{h, {26, 1611, -36}}, {h, {20, 1598, -30}}, {h, {8, 1593, -31}}}, .04f, .30f, "throat"},
      {"levator veli palatini", 1 * cm3, {{h, {30, 1610, -50}}, {h, {18, 1601, -43}}, {h, {5, 1592, -37}}}, .06f, .06f, "throat"},
      {"salpingopharyngeus", .4f * cm3, {{h, {20, 1605, -44}}, {h, {15, 1582, -49}}, {h, {13, 1556, -50}}}, .04f, .06f, "throat"},
      {"stylopharyngeus", 1.5f * cm3, {{h, {41, 1589, -58}}, {h, {22, 1568, -53}}, {s + 20, {14, 1530, -46}}}, .10f, .06f, "throat"},
      {"constrictor superior", 2.5f * cm3, {{h, {16, 1598, -26}}, {h, {19, 1590, -42}}, {h, {3, 1592, -55}}}, .06f, .06f, "throat"},
      {"constrictor middle", 2 * cm3, {{h, {16, 1547, -48}}, {h, {18, 1556, -54}}, {s + 21, {3, 1564, -57}}}, .06f, .06f, "throat"},
      {"constrictor inferior", 3 * cm3, {{s + 20, {17, 1508, -40}}, {s + 20, {18, 1518, -51}}, {s + 20, {3, 1528, -56}}}, .06f, .06f, "throat"},
      // The voice.
      {"cricothyroid", .6f * cm3, {{s + 19, {5, 1488, -40}}, {s + 19, {9, 1493, -42}}, {s + 19, {13, 1498, -46}}}, .04f, .04f, "throat"},
      {"cricoarytenoid posterior", .4f * cm3, {{s + 19, {4, 1487, -57}}, {s + 19, {6, 1493, -58}}, {s + 19, {8, 1499, -56}}}, .04f, .06f, "throat"},
      {"cricoarytenoid lateral", .2f * cm3, {{s + 19, {12, 1491, -47}}, {s + 19, {11, 1495, -51}}, {s + 19, {9, 1499, -54}}}, .04f, .06f, "throat"},
      {"thyroarytenoid", .5f * cm3, {{s + 19, {3, 1504, -40}}, {s + 19, {4, 1503, -47}}, {s + 19, {7, 1501, -53}}}, .04f, .04f, "throat"},
      {"arytenoid", .2f * cm3, {{s + 19, {2, 1503, -56}}, {s + 19, {5, 1503, -56}}, {s + 19, {8, 1504, -55}}}, .04f, .04f, "throat"},
      // Under the skull.
      {"rectus capitis posterior major", 2 * cm3, {{s + 22, {5, 1552, -103}}, {s + 23, {14, 1576, -107}}, {h, {25, 1600, -109}}}, .06f, .06f, "neck"},
      {"rectus capitis posterior minor", 1 * cm3, {{s + 23, {4, 1586, -98}}, {s + 23, {7, 1594, -104}}, {h, {10, 1602, -109}}}, .06f, .06f, "neck"},
      {"obliquus capitis inferior", 3 * cm3, {{s + 22, {6, 1550, -101}}, {s + 23, {20, 1568, -96}}, {s + 23, {34, 1583, -80}}}, .06f, .06f, "neck"},
      {"obliquus capitis superior", 1.5f * cm3, {{s + 23, {36, 1590, -79}}, {h, {34, 1597, -92}}, {h, {32, 1605, -107}}}, .06f, .06f, "neck"},
      {"rectus capitis anterior", .5f * cm3, {{s + 23, {18, 1583, -64}}, {s + 23, {14, 1591, -60}}, {h, {8, 1600, -57}}}, .06f, .06f, "neck"},
      {"rectus capitis lateralis", .5f * cm3, {{s + 23, {33, 1590, -73}}, {h, {32, 1595, -74}}, {h, {31, 1601, -75}}}, .06f, .06f, "neck"},
      // Along the spine up to the neck.
      {"semispinalis cervicis", 10 * cm3, {{s + 14, {24, 1415, -114}}, {s + 18, {16, 1476, -112}}, {s + 22, {5, 1544, -106}}}, .08f, .06f, "neck"},
      {"longissimus cervicis", 8 * cm3, {{s + 13, {28, 1384, -124}}, {s + 17, {30, 1456, -102}}, {s + 21, {27, 1540, -78}}}, .08f, .08f, "neck"},
      {"iliocostalis cervicis", 6 * cm3, {{c, {55, 1394, -130}}, {s + 17, {42, 1452, -104}}, {s + 19, {28, 1506, -76}}}, .10f, .08f, "neck"},
      {"spinalis cervicis", 2 * cm3, {{s + 17, {5, 1462, -122}}, {s + 19, {5, 1500, -110}}, {s + 22, {4, 1544, -105}}}, .08f, .08f, "neck"},
      {"multifidus cervicis", 7 * cm3, {{s + 17, {20, 1468, -90}}, {s + 19, {13, 1504, -96}}, {s + 22, {6, 1546, -100}}}, .06f, .06f, "neck"},
      {"multifidus thoracis", 12 * cm3, {{s + 7, {20, 1204, -116}}, {s + 10, {14, 1290, -132}}, {s + 13, {5, 1366, -142}}}, .08f, .08f, "back"},
      {"psoas minor", 8 * cm3, {{s + 4, {27, 1136, -58}}, {s + 1, {44, 1046, -46}}, {0, {62, 946, -28}}}, .04f, .55f, "hip"},
      // The floor of the pelvis.
      {"pubococcygeus", 5 * cm3, {{0, {10, 880, -48}}, {0, {14, 870, -92}}, {0, {5, 892, -140}}}, .04f, .10f, "pelvic floor"},
      {"sphincter ani externus", 4 * cm3, {{0, {6, 868, -118}}, {0, {13, 867, -130}}, {0, {6, 871, -142}}}, .04f, .04f, "pelvic floor"},
      {"transversus perinei superficialis", 1.5f * cm3, {{0, {48, 860, -112}}, {0, {26, 861, -110}}, {0, {4, 862, -108}}}, .06f, .06f, "pelvic floor"},
      {"transversus perinei profundus", 2 * cm3, {{0, {42, 870, -92}}, {0, {24, 869, -92}}, {0, {5, 868, -92}}}, .06f, .06f, "pelvic floor"},
      {"ischiocavernosus", 2 * cm3, {{0, {46, 862, -106}}, {0, {34, 868, -80}}, {0, {18, 878, -56}}}, .06f, .10f, "pelvic floor"},
      {"bulbospongiosus", 2 * cm3, {{0, {5, 862, -104}}, {0, {11, 862, -82}}, {0, {8, 873, -58}}}, .04f, .06f, "pelvic floor"},
      {"sphincter urethrae", .8f * cm3, {{0, {3, 878, -66}}, {0, {8, 876, -74}}, {0, {3, 874, -82}}}, .04f, .04f, "pelvic floor"},
      // Elbow and hand.
      {"articularis cubiti", 1 * cm3, {upper(.84f, -9, 0), upper(.90f, -11, 0), upper(.96f, -13, 0)}, .06f, .06f, "arms"},
      {"adductor pollicis oblique", 3 * cm3, {{w, {462, 1050, 88}}, {w, {448, 1053, 108}}, {w + 2, {433, 1052, 127}}}, .04f, .08f, "hands"},
      {"palmaris brevis", .5f * cm3, {{w, {456, 1048, 66}}, {w, {463, 1039, 68}}, {w, {470, 1030, 71}}}, .04f, .04f, "hands"},
      {"palmar interosseus 1", 1.5f * cm3, {{w, {466, 1053, 98}}, {w, {473, 1040, 114}}, {w + 4, {477, 1028, 138}}}, .04f, .14f, "hands"},
      {"palmar interosseus 2", 1.5f * cm3, {{w, {471, 1048, 86}}, {w, {480, 1034, 100}}, {w + 10, {490, 1018, 113}}}, .04f, .14f, "hands"},
      {"palmar interosseus 3", 1.5f * cm3, {{w, {473, 1042, 76}}, {w, {483, 1027, 87}}, {w + 13, {493, 1012, 98}}}, .04f, .14f, "hands"},
      // The ligaments of the knee: almost all tendon, they hold and do not pull. The one under the kneecap is the end of the rectus femoris.
      {"collateral ligament inside", .8f * cm3, {{1, {106, 527, -61}}, {1, {106, 508, -60}}, {2, {113, 474, -58}}}, .10f, .10f, "ligaments"},
      {"collateral ligament outside", .6f * cm3, {{1, {180, 528, -62}}, {1, {186, 511, -70}}, {2, {183, 494, -80}}}, .10f, .10f, "ligaments"},
      {"cruciate ligament front", .8f * cm3, {{1, {154, 516, -72}}, {1, {150, 511, -63}}, {2, {144, 505, -50}}}, .10f, .10f, "ligaments"},
      {"cruciate ligament back", .8f * cm3, {{1, {139, 514, -61}}, {1, {142, 509, -70}}, {2, {147, 501, -82}}}, .10f, .10f, "ligaments"},
      // Foot.
      {"extensor hallucis brevis", 4 * cm3, {{3, {190, 86, -70}}, {3, {180, 92, -35}}, {kToes, {164, 72, 24}}}, .04f, .30f, "feet"},
      {"adductor hallucis transverse", 2 * cm3, {{3, {208, 50, 12}}, {3, {190, 50, 18}}, {3, {169, 50, 20}}}, .04f, .06f, "feet"},
      {"interosseus of the foot dorsal 1", 3 * cm3, {{3, {173, 78, -26}}, {3, {174, 67, 0}}, {kToes, {176, 57, 29}}}, .04f, .16f, "feet"},
      {"interosseus of the foot dorsal 2", 3 * cm3, {{3, {187, 78, -27}}, {3, {187, 66, 0}}, {kToes, {186, 54, 32}}}, .04f, .16f, "feet"},
      {"interosseus of the foot dorsal 3", 3 * cm3, {{3, {198, 74, -28}}, {3, {198, 63, -2}}, {kToes, {197, 53, 29}}}, .04f, .16f, "feet"},
      {"interosseus of the foot dorsal 4", 3 * cm3, {{3, {207, 68, -34}}, {3, {208, 58, -8}}, {kToes, {208, 50, 22}}}, .04f, .16f, "feet"},
      {"lumbrical of the foot 1", .8f * cm3, {{3, {183, 51, -32}}, {3, {177, 48, 2}}, {kToes, {174, 47, 30}}}, .04f, .20f, "feet"},
      {"lumbrical of the foot 2", .8f * cm3, {{3, {187, 51, -32}}, {3, {187, 48, 4}}, {kToes, {185, 46, 33}}}, .04f, .20f, "feet"},
      {"lumbrical of the foot 3", .8f * cm3, {{3, {191, 51, -32}}, {3, {196, 47, 1}}, {kToes, {196, 45, 29}}}, .04f, .20f, "feet"},
      {"lumbrical of the foot 4", .8f * cm3, {{3, {195, 50, -34}}, {3, {205, 47, -4}}, {kToes, {207, 45, 23}}}, .04f, .20f, "feet"},
  };
  segments(out);
  out.insert(out.end(), inner.begin(), inner.end());
  return out;
}
}  // namespace rengine::lsg::living
