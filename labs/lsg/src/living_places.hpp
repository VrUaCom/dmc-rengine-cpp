#pragma once
#include "rengine/lsg/living_body.hpp"

#include <functional>

// Joints of the rig and places on the arm, shared by the tables of muscles.
namespace rengine::lsg::living {
constexpr int kSpine = 11, kChest = kSpine + 12, kHead = kSpine + 24, kUpper = 4, kFore = 5, kHand = kSpine + 25, kToes = kHand + 32;
// Places on the arm: t along the bone, then mm to the front and to the outside.
inline Point upper(float t, float front, float out) {
  return {kUpper, {164 + 168 * t - .01f * front + .738f * out, 1390 - 184 * t + .01f * front + .674f * out, -88 + 3 * t + front}};
}
inline Point fore(float t, float front, float out) {
  return {kFore, {332 + 118 * t - .43f * front + .74f * out, 1206 - 129 * t + .48f * front + .67f * out, -85 + 147 * t + .77f * front}};
}
std::vector<Muscle> deep_muscles();                                // living_deep.cpp
std::vector<Muscle> small_muscles();                               // living_small.cpp
std::vector<Muscle> between_ribs(std::span<const Bone> skeleton);  // rib_cage.cpp
std::vector<Bone> soft_skeleton();                                 // soft_skeleton.cpp; left of a pair ends with L
void write_numbers(Bone& box, const std::function<float(Vec)>& distance);  // soft_skeleton.cpp
// The same bone after a map of space, laid out again in its own box.
Bone remade(const Bone& bone, const std::function<Vec(Vec)>& apply, const std::function<Vec(Vec)>& undo);
std::vector<Sheet> thick_fascia();
}  // namespace rengine::lsg::living
