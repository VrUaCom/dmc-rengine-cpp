#pragma once
#include "rengine/lsg/living_body.hpp"

#include <cstdint>
#include <span>
#include <vector>

// The first step of the skin: it follows the joints. Away from the joints every vertex moves with its weights,
// as usual. Around a hinge the weights are replaced by Turn, so a deep bend neither collapses nor crumples.
namespace rengine::lsg::living {
class JointSkin {
public:
  struct Limb {
    std::vector<int> joints, others;            // joints below the hinge; joints whose skin it never moves
    bool middle;                                // does it meet its twin at the midline, as the legs do
    bool rooted{false};                         // only skin that already goes with the limb turns with it, as at the shoulder
  };
  // index, weight: four per vertex. limbs: one per hinge.
  JointSkin(std::span<const float> rest, std::span<const int> triangles, std::span<const std::uint8_t> index, std::span<const float> weight,
            std::vector<Hinge> hinges, std::span<const Limb> limbs);
  // reach and depth: how far every vertex goes at rest before the joints move it, as in Breath.
  void pose(std::span<const Pose> poses, std::span<float> skin, std::span<const Vec> reach = {}, float depth = 0) const;

private:
  struct Near { int vertex; float inside, share; };             // inside: 1 at the joint, 0 at the end of its reach
  std::vector<float> rest_, weight_;
  std::vector<std::uint8_t> index_;
  std::vector<Hinge> hinges_;
  std::vector<std::vector<Near>> near_;
  std::vector<std::vector<char>> below_;
};
// Joints of the left side at rest; they move when bones change.
struct Places { Vec hip{103, 907, -92}, knee{145, 511, -59}, shoulder{164, 1390, -88}, elbow{332, 1206, -85}; };
// Hips, knees, shoulders and elbows of the joints that whole_body() uses. usual: the skin before its bones were changed.
JointSkin whole_body_skin(std::span<const float> rest, std::span<const int> triangles, std::span<const std::uint8_t> index, std::span<const float> weight,
                          const Places& places = {}, std::span<const float> usual = {});
}  // namespace rengine::lsg::living
