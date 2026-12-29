#pragma once
#include "rengine/lsg/living_body.hpp"

#include <array>
#include <span>

// What each part of the body weighs and where its weight hangs, from the volumes of its own bones, muscles and all that is left under
// the skin. With this a pose knows whether the body would stand in it.
namespace rengine::lsg::living {
// kg per litre. The rest is fat, organs and the air of the lungs together.
inline constexpr float kBoneDensity = 1.35f, kMuscleDensity = 1.06f, kRestDensity = .95f;
struct Weights {
  std::array<float, kRigJoints> mass{};         // kg that moves with each joint of the rig
  std::array<Vec, kRigJoints> centre{};         // of it, in the resting pose
  float whole{};
};
// solver: after pack() or unpack(), solved in the resting pose; skin, triangles: closed, at rest. step: mm between the samples.
Weights weigh(const Solver& solver, std::span<const float> skin, std::span<const int> triangles, float step = 12);
Vec centre_of_mass(const Weights& weights, std::span<const Pose> joints);
}  // namespace rengine::lsg::living
