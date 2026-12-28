#include "living_places.hpp"

#include <cmath>

// The deep and the small muscles of the left half, in mm on the Ada carrier at rest. The large ones that shape the
// body are in living_table.cpp and living_leg.cpp. Paths follow the bones of the scan; volumes are after anatomy.
namespace rengine::lsg::living {
namespace {
constexpr float cm3 = 1000;
constexpr int c = kChest, h = kHead, b = kBladeLeft, k = kCollarLeft, s = kSpine, w = kHand;
}  // namespace

std::vector<Muscle> deep_muscles() {
  std::vector<Muscle> inner{
      {"diaphragm crus", 16 * cm3, {{s + 2, {13, 1082, -36}}, {s + 5, {14, 1168, -40}}, {c, {13, 1246, -54}}}, .10f, .06f, "breath"},
      {"transversus thoracis", 6 * cm3, {{c, {10, 1262, 4}}, {c, {38, 1296, 2}}, {c, {66, 1330, -6}}}, .06f, .06f, "breath"},
  };
  // The diaphragm: eight leaves from the lower edge of the ribs up into a vault, around the tendon in its middle.
  for (int leaf = 0; leaf < 8; ++leaf) {
    const float turn = (12 + 21.5f * static_cast<float>(leaf)) * 3.14159265f / 180, out = std::sin(turn), front = std::cos(turn);
    const float foot = front > .25f ? 1172 + 85 * (front - .25f) : 1172 - 38 * (.25f - front);
    const auto at = [&](float part, float height) { return Point{c, {106 * part * out, height, -58 + 55 * part * front}}; };
    Muscle m{"diaphragm " + std::to_string(leaf + 1), 14 * cm3, {at(.97f, foot), at(.88f, std::lerp(foot, 1264.f, .7f)), at(.55f, 1267), at(.2f, 1264)}, .03f, .22f, "breath", 11};
    m.flat = 5; m.dome = {0, 1175, -58};
    inner.push_back(std::move(m));
  }
  for (auto& m : inner) m.inner = true;
  std::vector<Muscle> out{
      // The floor of the pelvis.
      {"puborectalis", 9 * cm3, {{0, {14, 874, -54}}, {0, {22, 860, -90}}, {0, {9, 882, -126}}}, .04f, .04f, "hip", 12},
      {"iliococcygeus", 9 * cm3, {{0, {54, 902, -92}}, {0, {34, 878, -106}}, {0, {9, 888, -132}}}, .06f, .06f, "hip", 12},
      {"coccygeus", 6 * cm3, {{0, {56, 896, -110}}, {0, {34, 902, -124}}, {0, {12, 912, -140}}}, .06f, .06f, "hip"},
      // Belly and back.
      {"psoas major", 115 * cm3, {{s + 4, {34, 1112, -72}}, {s + 1, {50, 1036, -68}}, {0, {78, 948, -40}}, {1, {104, 886, -56}}, {1, {124, 836, -94}}}, .04f, .10f, "hip"},
      {"pyramidalis", 3 * cm3, {{0, {9, 902, -24}}, {0, {8, 932, -12}}, {s, {5, 968, 2}}}, .02f, .30f, "belly"},
      {"spinalis", 26 * cm3, {{s + 3, {9, 1122, -122}}, {s + 8, {10, 1236, -140}}, {s + 13, {9, 1366, -156}}}, .10f, .10f, "back"},
      {"semispinalis thoracis", 24 * cm3, {{s + 7, {22, 1202, -122}}, {s + 11, {18, 1312, -146}}, {s + 16, {9, 1440, -130}}}, .10f, .10f, "back"},
      {"serratus posterior superior", 8 * cm3, {{s + 17, {8, 1462, -130}}, {c, {42, 1418, -136}}, {c, {80, 1378, -132}}}, .14f, .06f, "back"},
      {"serratus posterior inferior", 10 * cm3, {{s + 5, {10, 1142, -124}}, {c, {52, 1166, -132}}, {c, {92, 1186, -118}}}, .20f, .06f, "back"},
      {"rhomboid minor", 8 * cm3, {{s + 17, {8, 1450, -138}}, {c, {42, 1414, -150}}, {b, {76, 1376, -150}}}, .06f, .04f, "back"},
      // Neck.
      {"splenius cervicis", 12 * cm3, {{s + 12, {8, 1352, -154}}, {s + 17, {24, 1452, -126}}, {s + 21, {30, 1536, -84}}}, .08f, .06f, "neck"},
      {"longissimus capitis", 10 * cm3, {{s + 15, {30, 1402, -132}}, {s + 19, {36, 1490, -100}}, {h, {52, 1588, -90}}}, .08f, .06f, "neck"},
      {"longus capitis", 5 * cm3, {{s + 18, {20, 1482, -68}}, {s + 20, {19, 1512, -65}}, {s + 21, {17, 1538, -64}}, {s + 23, {14, 1568, -64}}, {h, {10, 1594, -60}}}, .06f, .06f, "neck"},
      {"scalenus medius", 10 * cm3, {{c, {52, 1420, -66}}, {s + 18, {38, 1474, -80}}, {s + 21, {30, 1534, -80}}}, .06f, .06f, "neck"},
      {"scalenus posterior", 5 * cm3, {{c, {66, 1412, -80}}, {s + 18, {46, 1466, -92}}, {s + 20, {30, 1514, -88}}}, .06f, .06f, "neck"},
      {"sternothyroid", 4 * cm3, {{c, {11, 1388, -40}}, {s + 18, {15, 1444, -46}}, {s + 20, {15, 1496, -40}}}, .04f, .04f, "neck"},
      {"thyrohyoid", 2 * cm3, {{s + 20, {14, 1498, -40}}, {s + 21, {14, 1514, -40}}, {h, {13, 1530, -40}}}, .04f, .04f, "neck"},
      {"omohyoid", 5 * cm3, {{b, {104, 1430, -104}}, {s + 17, {50, 1440, -62}}, {s + 19, {22, 1490, -46}}, {h, {12, 1530, -38}}}, .04f, .04f, "neck"},
      {"mylohyoid", 7 * cm3, {{h, {38, 1562, -32}}, {h, {24, 1549, -24}}, {h, {5, 1546, -16}}}, .04f, .04f, "neck"},
      {"geniohyoid", 4 * cm3, {{h, {5, 1554, 8}}, {h, {6, 1550, -10}}, {h, {8, 1544, -28}}}, .04f, .04f, "neck"},
      {"stylohyoid", 2 * cm3, {{h, {46, 1590, -62}}, {h, {32, 1564, -50}}, {h, {16, 1542, -40}}}, .04f, .04f, "neck"},
      {"platysma", 8 * cm3, {{k, {70, 1424, -38}}, {s + 19, {46, 1488, -40}}, {h, {36, 1556, 0}}}, .04f, .04f, "neck"},
      // Head: inside the jaw, the tongue, and the rest of the face.
      {"pterygoid lateral", 5 * cm3, {{h, {15, 1608, -20}}, {h, {28, 1610, -32}}, {h, {43, 1610, -42}}}, .04f, .04f, "throat"},
      {"pterygoid medial", 7 * cm3, {{h, {20, 1602, -27}}, {h, {32, 1582, -36}}, {h, {42, 1564, -42}}}, .04f, .04f, "throat"},
      {"tongue", 30 * cm3, {{h, {8, 1558, 2}}, {h, {10, 1578, -10}}, {h, {10, 1572, -38}}}, .02f, .02f, "throat"},
      {"occipitalis", 3 * cm3, {{h, {30, 1634, -148}}, {h, {32, 1650, -153}}, {h, {32, 1668, -152}}}, .04f, .04f, "head"},
      {"corrugator", .7f * cm3, {{h, {8, 1642, 27}}, {h, {18, 1646, 27}}, {h, {29, 1649, 23}}}, .04f, .04f, "head"},
      {"procerus", .6f * cm3, {{h, {3, 1640, 34}}, {h, {4, 1648, 31}}, {h, {5, 1657, 27}}}, .04f, .04f, "head"},
      {"nasalis", .6f * cm3, {{h, {8, 1628, 36}}, {h, {13, 1620, 32}}, {h, {17, 1611, 28}}}, .04f, .04f, "head"},
      {"risorius", .7f * cm3, {{h, {45, 1578, 0}}, {h, {37, 1579, 14}}, {h, {27, 1578, 28}}}, .04f, .04f, "head"},
      {"depressor labii", .4f * cm3, {{h, {19, 1549, 28}}, {h, {16, 1556, 33}}, {h, {13, 1563, 36}}}, .04f, .04f, "head"},
      {"levator anguli oris", .7f * cm3, {{h, {27, 1604, 20}}, {h, {28, 1595, 24}}, {h, {27, 1582, 28}}}, .04f, .04f, "head"},
      {"zygomaticus minor", .5f * cm3, {{h, {40, 1611, 8}}, {h, {32, 1602, 15}}, {h, {23, 1591, 17}}}, .04f, .04f, "head"},
      // Shoulder and forearm.
      {"subclavius", 4 * cm3, {{c, {38, 1392, -26}}, {k, {70, 1396, -40}}, {k, {106, 1412, -62}}}, .10f, .04f, "shoulders"},
      {"palmaris longus", 8 * cm3, {upper(.96f, -3, -23), fore(.25f, -3, -26), fore(.55f, -4, -20), fore(1, -2, -12)}, .04f, .46f, "forearms"},
      {"extensor carpi radialis brevis", 18 * cm3, {upper(.97f, -3, 19), fore(.25f, 9, 2), fore(.55f, 10, 2), fore(1, 9, 3)}, .04f, .36f, "forearms"},
      {"extensor digiti minimi", 6 * cm3, {upper(.99f, -9, 18), fore(.3f, -8, 4), fore(.6f, -4, 8), fore(1, 2, 10)}, .04f, .36f, "forearms"},
      {"extensor pollicis longus", 7 * cm3, {fore(.40f, -6, 3), fore(.7f, 2, 5), fore(1, 10, 5)}, .02f, .30f, "forearms"},
      {"extensor pollicis brevis", 4 * cm3, {fore(.52f, 2, 3), fore(.76f, 9, 4), fore(1, 14, 2)}, .02f, .30f, "forearms"},
      {"extensor indicis", 4 * cm3, {fore(.55f, -8, 3), fore(.78f, -2, 5), fore(1, 6, 6)}, .02f, .30f, "forearms"},
      {"pronator quadratus", 6 * cm3, {fore(.82f, -9, -5), fore(.86f, 0, -8), fore(.90f, 10, -5)}, .02f, .02f, "forearms"},
      // Hand.
      {"opponens pollicis", 3 * cm3, {{w, {446, 1062, 84}}, {w + 1, {438, 1061, 100}}, {w + 1, {431, 1060, 118}}}, .02f, .04f, "hands"},
      {"flexor pollicis brevis", 3 * cm3, {{w, {450, 1057, 86}}, {w + 1, {438, 1051, 108}}, {w + 2, {430, 1049, 126}}}, .02f, .08f, "hands"},
      {"opponens digiti minimi", 3 * cm3, {{w, {463, 1052, 66}}, {w, {476, 1036, 77}}, {w, {491, 1016, 92}}}, .02f, .04f, "hands"},
      {"flexor digiti minimi", 3 * cm3, {{w, {461, 1049, 63}}, {w, {474, 1028, 81}}, {w + 13, {490, 1008, 95}}}, .02f, .08f, "hands"},
      {"lumbrical of the hand 1", cm3, {{w, {460, 1048, 100}}, {w, {466, 1034, 125}}, {w + 4, {473, 1022, 150}}}, .04f, .20f, "hands"},
      {"lumbrical of the hand 2", cm3, {{w, {464, 1044, 94}}, {w, {474, 1028, 114}}, {w + 7, {486, 1010, 134}}}, .04f, .20f, "hands"},
      {"lumbrical of the hand 3", cm3, {{w, {468, 1038, 88}}, {w, {479, 1022, 102}}, {w + 10, {492, 1004, 116}}}, .04f, .20f, "hands"},
      {"lumbrical of the hand 4", cm3, {{w, {470, 1034, 80}}, {w, {481, 1018, 92}}, {w + 13, {494, 1002, 99}}}, .04f, .20f, "hands"},
      // Hip and thigh.
      {"gemellus superior", 4 * cm3, {{0, {58, 894, -114}}, {0, {92, 898, -122}}, {1, {150, 899, -106}}}, .04f, .12f, "hip"},
      {"gemellus inferior", 4 * cm3, {{0, {58, 872, -114}}, {0, {92, 879, -126}}, {1, {150, 886, -110}}}, .04f, .12f, "hip"},
      {"adductor minimus", 22 * cm3, {{0, {42, 868, -82}}, {1, {92, 816, -98}}, {1, {146, 772, -94}}}, .04f, .04f, "inner thigh"},
      {"articularis genus", 2 * cm3, {{1, {152, 592, -30}}, {1, {154, 568, -27}}, {1, {156, 546, -28}}}, .04f, .04f, "quadriceps"},
      // Shank and foot.
      {"plantaris", 3 * cm3, {{1, {166, 546, -96}}, {2, {170, 440, -106}}, {2, {172, 260, -114}}, {3, {182, 80, -116}}}, .02f, .70f, "calf"},
      {"peroneus tertius", 7 * cm3, {{2, {194, 210, -74}}, {2, {198, 130, -68}}, {3, {212, 66, -36}}}, .02f, .34f, "shin"},
      {"quadratus plantae", 7 * cm3, {{3, {184, 56, -102}}, {3, {184, 54, -70}}, {3, {184, 52, -36}}}, .04f, .10f, "feet"},
      {"flexor hallucis brevis", 6 * cm3, {{3, {184, 60, -54}}, {3, {170, 54, -10}}, {kToes, {159, 50, 28}}}, .06f, .10f, "feet"},
      {"adductor hallucis", 7 * cm3, {{3, {195, 56, -34}}, {3, {181, 53, 4}}, {kToes, {164, 50, 28}}}, .06f, .10f, "feet"},
      {"flexor digiti minimi of the foot", 3 * cm3, {{3, {208, 54, -44}}, {3, {214, 50, -15}}, {kToes, {219, 46, 16}}}, .06f, .10f, "feet"},
      {"interosseus of the foot plantar 1", 2 * cm3, {{3, {192, 63, -26}}, {3, {191, 57, 0}}, {kToes, {190, 50, 30}}}, .04f, .16f, "feet"},
      {"interosseus of the foot plantar 2", 2 * cm3, {{3, {202, 61, -30}}, {3, {201, 55, -4}}, {kToes, {200, 48, 26}}}, .04f, .16f, "feet"},
      {"interosseus of the foot plantar 3", 2 * cm3, {{3, {211, 56, -36}}, {3, {211, 52, -10}}, {kToes, {210, 47, 16}}}, .04f, .16f, "feet"},
  };
  out.insert(out.end(), inner.begin(), inner.end());
  return out;
}

// Where the deep fascia is thick: mm, and 0 at the rim. Everywhere else it is a thin film.
std::vector<Sheet> thick_fascia() {
  std::vector<Sheet> left{
      {"thoracolumbar fascia", {18, 1000, -170}, {18, 1150, -135}, 75, 2.2f},
      {"iliotibial band", {168, 930, -60}, {190, 480, -58}, 42, 2.6f},
      {"rectus sheath", {30, 930, 0}, {38, 1200, 40}, 52, 1.6f},
      {"linea alba", {0, 910, 0}, {0, 1225, 40}, 18, 1.8f},
      {"inguinal ligament", {135, 990, -25}, {30, 905, -15}, 26, 1.4f},
      {"plantar fascia", {182, 42, -100}, {186, 40, 28}, 34, 2.4f},
      {"palmar fascia", {452, 1052, 70}, {474, 1030, 112}, 26, 1.4f},
      {"fascia of the wrist", {438, 1080, 62}, {462, 1064, 48}, 26, 1.4f},
      {"fascia of the ankle", {165, 110, -40}, {195, 110, -45}, 34, 1.4f},
      {"calcaneal tendon", {186, 90, -122}, {184, 230, -130}, 24, 1.8f},
      {"fascia of the shoulder blade", {90, 1330, -165}, {130, 1370, -160}, 42, 1.0f},
      {"galea", {0, 1735, -20}, {0, 1720, -100}, 75, 1.4f},
      {"fascia of the knee", {150, 540, -15}, {158, 470, -20}, 40, 1.4f},
  };
  const std::size_t n = left.size();
  for (std::size_t i = 0; i < n; ++i) { auto m = left[i]; m.from.x = -m.from.x; m.to.x = -m.to.x; left.push_back(m); }
  return left;
}
}  // namespace rengine::lsg::living
