#pragma once
#include "rengine/lsg/living_body.hpp"

#include <cstdint>
#include <span>
#include <vector>

// Breathing of the living body. Every rib turns about its own neck at the spine: the upper ones lift the breastbone, the
// lower ones open to the sides. The dome of the diaphragm sinks, and the belly comes out by as much as the dome pushes
// away. Everything is a movement in the rest pose, so it adds to any pose of the joints.
namespace rengine::lsg::living {
struct BreathGenes {
  float chest{1}, belly{1};                    // which way this body breathes; 0 leaves that part still
};
class Breath {
public:
  // body: after pack(), as packing moves bones and muscles a little.
  explicit Breath(const Body& body, BreathGenes genes = {});
  // How far each vertex of the resting skin goes in a full breath. Arms do not breathe along: index and weight, four per vertex.
  std::vector<Vec> reach(std::span<const float> skin, std::span<const std::uint8_t> index, std::span<const float> weight) const;
  // depth: 0 after breathing out, about .25 at rest, 1 is a deep breath. For Solver::move.
  Give at(float depth) const;
  // Tension of every muscle, for Solver::solve. effort: 1 breathing in, 0 holding or letting the air out.
  std::vector<float> tension(float depth, float effort) const;
  // Where a point of the resting trunk goes in a full breath.
  Vec shift(Vec rest) const;
  float dome() const noexcept { return dome_; }        // mm the diaphragm sinks in a full breath

private:
  struct Mover { int bone; Vec pivot, axis, move; float angle; };   // turned about pivot, then moved
  static Pose pose(const Mover&, float depth) noexcept;
  Vec shift(Vec rest, bool dome) const;
  std::vector<Bone> bones_;                     // of the trunk
  std::vector<Mover> movers_;                   // one for each of them
  std::vector<int> moving_;                     // numbers in the body of those that move, the walls included
  std::vector<Mover> walls_;
  std::size_t bone_count_{};
  std::vector<std::vector<Vec>> points_;
  std::vector<char> pulls_;                     // 1: diaphragm and outer intercostals
  float swell(float height, float angle) const;
  float belly_{}, dome_{}, low_{940}, top_{1235}, foot_{1165}, crown_{1262};
};
// The air in the lungs over one cycle, 0..1..0: in for two fifths of the time, out for the rest. phase in radians.
float breath_curve(float phase) noexcept;
}  // namespace rengine::lsg::living
