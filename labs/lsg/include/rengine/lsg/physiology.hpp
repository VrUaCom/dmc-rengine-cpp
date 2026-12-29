#pragma once
#include "genome.hpp"

namespace rengine::lsg {
enum class PhysiologyPreset { normal, exercise, cold, hot };
struct PhysiologyState {
  float heart_rate=62.0f;
  float temperature=36.6f;
  float perfusion=0.45f;
  float sweat=0.08f;
  float fatigue=0.0f;
};
[[nodiscard]] PhysiologyState physiology_for(PhysiologyPreset preset) noexcept;
// Breathing rate in radians per second: scales with the genome resting pulse and the
// current heart rate. A 62 bpm character at rest breathes at 1.18 rad/s.
[[nodiscard]] float respiration_rate(const PhysiologyGenome& genome,
                                     const PhysiologyState& state) noexcept;
}
