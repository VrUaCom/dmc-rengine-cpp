#pragma once
#include "eye_runtime.hpp"
#include "physiology.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace rengine::lsg {

struct CharacterInstanceState {
  std::uint32_t profile_index{};
  EyeRuntimeState eye{};
  PhysiologyPreset physiology{PhysiologyPreset::normal};
  std::uint32_t gpu_slot{};
  float breath_phase{};
  float last_pose_time_s{};
};

// Breathing is integrated instead of evaluated as time * rate, so changing the character or
// the physiology preset changes the tempo without a jump. A frozen pose clock holds the breath.
inline void advance_breath(CharacterInstanceState& instance, float pose_time_s,
                           float radians_per_second) noexcept {
  const float dt = std::clamp(pose_time_s - instance.last_pose_time_s, 0.0f, 0.25f);
  instance.last_pose_time_s = pose_time_s;
  instance.breath_phase =
      std::fmod(instance.breath_phase + dt * radians_per_second, 6.28318530718f);
}

inline void set_instance_profile(CharacterInstanceState& instance,
                                 std::uint32_t profile_index) noexcept {
  if (instance.profile_index == profile_index) return;
  instance.profile_index = profile_index;
  instance.eye = EyeRuntimeState{};
}

} // namespace rengine::lsg
