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
  // From here on the skin around this hinge keeps clear of its bones by most of the flesh that lies between them at rest.
  void flesh(std::span<const Bone> bones, int above, int below);

private:
  struct Near { int vertex; float inside, share; };             // inside: 1 at the joint, 0 at the end of its reach
  std::vector<float> rest_, weight_;
  std::vector<std::uint8_t> index_;
  std::vector<Hinge> hinges_;
  std::vector<std::vector<Near>> near_;
  struct Kept { int vertex; float least, share; };              // mm it stays away from the bone
  struct Held { std::vector<Bone> bones; std::vector<Kept> points; };
  std::vector<Held> held_;
  std::vector<std::vector<int>> next_;                          // neighbours of every vertex
  void hold(std::span<const Pose> poses, std::span<float> skin) const;
  std::vector<std::vector<char>> below_;
};
// Hips, knees, shoulders and elbows of the joints that whole_body() uses. usual, before: the skin and the places before its bones were changed.
JointSkin whole_body_skin(std::span<const float> rest, std::span<const int> triangles, std::span<const std::uint8_t> index, std::span<const float> weight,
                          const Places& places = {}, std::span<const float> usual = {}, const Places& before = {});
void whole_body_flesh(JointSkin& skin, const Body& body);        // the shoulders, where a raised arm folds the skin over the bone
}  // namespace rengine::lsg::living
