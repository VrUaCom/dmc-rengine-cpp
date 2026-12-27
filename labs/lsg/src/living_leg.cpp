#include "rengine/lsg/living_body.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

// First table of the living body: the left thigh, knee and calf of the Ada carrier (mm, rest pose).
// Joints: 0 pelvis, 1 thigh, 2 shank, 3 foot, 4 kneecap. Bones are formulas fitted to a scan (body/ada.bones).
// Muscle paths and volumes are authored after anatomy, not measured on a person.
namespace rengine::lsg::living {
Body left_leg(std::span<const Bone> skeleton) {
  Body body;
  constexpr std::pair<const char*, int> wanted[]{{"iliumL", 0}, {"sac", 0}, {"femL", 1}, {"tibL", 2}, {"fibL", 2}, {"patL", 4}};
  for (const auto& [name, joint] : wanted) {
    const auto found = std::ranges::find(skeleton, name, &Bone::name);
    if (found == skeleton.end()) throw std::invalid_argument(std::string("no bone ") + name);
    body.bones.push_back(*found);
    body.bones.back().joint = joint;
  }
  // The buttock, the crease under it, the groin and the back of the knee bend the most.
  body.fine = {{{105, 900, -120}, 175, 11}, {{90, 890, 0}, 110, 12}, {{145, 515, -80}, 95, 11}};
  body.hinges = {{0, 1, {103, 907, -92}, {0, -1, 0}, 160}, {1, 2, {145, 511, -59}, {0, -1, 0}, 125}};
  // The groin, the crease between the buttocks and the front of the hip stay smooth.
  body.calm = {{{0, 870, -20}, 90, 1}, {{0, 850, -90}, 100, 1}, {{0, 905, -175}, 70, 1}, {{62, 905, -5}, 75, .8f}, {{122, 965, -30}, 95, .65f}};
  // Breasts have no muscle of their own; they hang on the chest and lag behind it.
  body.soft = {{{85, 1230, 72}, 88, 55, .75f}, {{-85, 1230, 72}, 88, 55, .75f}};
  constexpr float cm3 = 1000;
  body.muscles = {
      {"rectus femoris", 170 * cm3, {{0, {98, 948, -45}}, {1, {126, 740, -8}}, {1, {152, 600, -14}}, {4, {158, 536, -20}}, {2, {164, 446, -28}}}, .06f, .30f, "quadriceps"},
      {"vastus intermedius", 170 * cm3, {{1, {152, 840, -42}}, {1, {152, 690, -28}}, {4, {158, 535, -24}}}, .02f, .12f, "quadriceps"},
      {"vastus lateralis", 430 * cm3, {{1, {182, 875, -88}}, {1, {196, 720, -52}}, {1, {186, 590, -36}}, {4, {168, 528, -26}}}, .02f, .10f, "quadriceps"},
      {"vastus medialis", 260 * cm3, {{1, {132, 790, -58}}, {1, {108, 650, -36}}, {1, {114, 565, -34}}, {4, {147, 520, -27}}}, .04f, .04f, "quadriceps"},
      {"sartorius", 95 * cm3, {{0, {136, 1000, -34}}, {1, {100, 810, 0}}, {1, {74, 650, -44}}, {1, {96, 520, -80}}, {2, {130, 445, -40}}}, .02f, .10f, "inner thigh"},
      {"gracilis", 70 * cm3, {{0, {24, 888, -56}}, {1, {54, 700, -76}}, {1, {92, 520, -88}}, {2, {128, 440, -46}}}, .04f, .25f, "inner thigh"},
      {"adductor longus", 120 * cm3, {{0, {24, 902, -42}}, {1, {70, 800, -40}}, {1, {142, 690, -74}}}, .08f, .02f, "inner thigh"},
      {"adductor magnus", 380 * cm3, {{0, {50, 864, -100}}, {1, {80, 750, -88}}, {1, {122, 590, -84}}}, .02f, .12f, "inner thigh"},
      {"semimembranosus", 170 * cm3, {{0, {58, 860, -128}}, {1, {92, 690, -118}}, {1, {106, 550, -104}}, {2, {122, 478, -80}}}, .22f, .08f, "hamstrings"},
      {"semitendinosus", 130 * cm3, {{0, {56, 858, -136}}, {1, {100, 700, -148}}, {1, {104, 540, -122}}, {2, {130, 436, -52}}}, .04f, .32f, "hamstrings"},
      {"biceps femoris long", 150 * cm3, {{0, {62, 858, -138}}, {1, {140, 690, -146}}, {1, {180, 550, -112}}, {2, {188, 476, -78}}}, .06f, .16f, "hamstrings"},
      {"biceps femoris short", 65 * cm3, {{1, {158, 700, -84}}, {1, {174, 600, -100}}, {2, {187, 478, -80}}}, .02f, .14f, "hamstrings"},
      // The buttock is a fan: three bundles of the large muscle over the middle one.
      {"gluteus maximus upper", 230 * cm3, {{0, {52, 1006, -150}}, {0, {112, 960, -158}}, {1, {172, 868, -112}}, {1, {186, 800, -92}}}, .02f, .16f, "glutes", 1},
      {"gluteus maximus middle", 260 * cm3, {{0, {36, 968, -160}}, {0, {100, 914, -168}}, {1, {164, 830, -118}}, {1, {174, 770, -90}}}, .02f, .12f, "glutes", 1},
      {"gluteus maximus lower", 210 * cm3, {{0, {24, 918, -156}}, {0, {78, 872, -164}}, {1, {144, 800, -128}}, {1, {164, 738, -88}}}, .02f, .10f, "glutes", 1},
      // A fan from the whole outer side of the ilium to the tip of the thigh bone; it turns with the thigh as one sheet.
      {"gluteus medius front", 80 * cm3, {{0, {130, 1024, -64}}, {0, {154, 968, -74}}, {1, {174, 898, -84}}}, .02f, .12f, "hip", 8},
      {"gluteus medius middle", 100 * cm3, {{0, {120, 1036, -90}}, {0, {150, 972, -96}}, {1, {172, 898, -96}}}, .02f, .12f, "hip", 8},
      {"gluteus medius back", 80 * cm3, {{0, {88, 1028, -132}}, {0, {134, 968, -130}}, {1, {166, 900, -108}}}, .02f, .14f, "hip", 8},
      {"tensor fasciae latae", 62 * cm3, {{0, {138, 1000, -34}}, {1, {168, 880, -20}}, {1, {190, 775, -12}}}, .02f, .14f, "hip"},
      {"iliopsoas", 200 * cm3, {{0, {88, 1020, -72}}, {0, {90, 940, -44}}, {1, {106, 890, -54}}, {1, {122, 842, -92}}}, .02f, .06f, "hip"},
      {"pectineus", 50 * cm3, {{0, {40, 912, -44}}, {1, {78, 862, -62}}, {1, {118, 806, -92}}}, .02f, .02f, "inner thigh"},
      {"gastrocnemius medial", 170 * cm3, {{1, {120, 536, -98}}, {2, {136, 410, -138}}, {2, {168, 270, -128}}, {3, {187, 74, -116}}}, .02f, .42f, "calf"},
      {"gastrocnemius lateral", 100 * cm3, {{1, {168, 536, -100}}, {2, {186, 410, -134}}, {2, {182, 280, -128}}, {3, {188, 74, -116}}}, .02f, .44f, "calf"},
      {"soleus", 280 * cm3, {{2, {176, 452, -90}}, {2, {172, 320, -112}}, {3, {187, 76, -112}}}, .02f, .28f, "calf"},
      {"tibialis anterior", 95 * cm3, {{2, {172, 440, -50}}, {2, {186, 330, -56}}, {2, {172, 140, -58}}, {3, {158, 78, -30}}}, .02f, .40f, "shin"},
  };
  return body;
}
}  // namespace rengine::lsg::living
