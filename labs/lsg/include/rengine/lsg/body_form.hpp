#pragma once
#include "rengine/lsg/living_body.hpp"

// Forms that no single muscle or layer of fat gives: a breast, a buttock, and where the great muscle of the chest holds on.
// All in mm of the usual body, left side, y up, z to the front. The web editor has the same numbers in asg/form.js.
namespace rengine::lsg::living {
// What can be changed about a mound of soft tissue. Everything as usual is 1 or 0.
struct MoundGene {
  float size{1};                                // its volume
  float depth{1}, width{1};                     // how far it stands out, how wide its base is
  float gap{0}, lift{0};                        // mm: further from the middle of the body, higher
  float out{0}, tilt{0};                        // degrees: it looks more to the side, more up
  float top{0};                                 // -1 full below, 1 full above
  float sag{0};                                 // 0 to 1: drawn down by its weight
  float hold{0};                                // mm: its lower edge reaches further down
  bool operator==(const MoundGene&) const = default;
};
struct ChestHold {                              // mm, of the great muscle of the chest
  float gap{0}, low{0}, high{0}, arm{0};        // further from the middle of the breastbone, lower, higher on the collar bone, further down the arm
  bool operator==(const ChestHold&) const = default;
};
struct Form {
  MoundGene breast, buttock;
  ChestHold chest;
  float apart{0};                               // the right breast is this share greater than the left, half of it on either side
  MoundGene breast_of(bool right) const noexcept { auto g = breast; g.size *= 1 + (right ? .5f : -.5f) * apart; return g; }
  bool operator==(const Form&) const = default;
};

struct Mound { float x, y, wide, up, low, deep, front, out, tilt, top{0}, sag{0}; };
constexpr Mound kBreast{108, 1236, 80, 84, 76, 70, 1, 20, 0}, kButtock{97, 885, 100, 112, 106, 62, -1, 0, -6};
Mound shaped(const Mound& usual, const MoundGene& gene) noexcept;
Vec rise(const Mound&, Vec p) noexcept;         // how far the mound carries a point of the wall below it; p on the left side
Vec form_way(const Form&, Vec p) noexcept;      // way of a point of the usual skin; either side
// The ends and guides of the muscle on breastbone, ribs and arm; both sides.
void hold_chest(Body& body, const ChestHold& gene);
}  // namespace rengine::lsg::living
