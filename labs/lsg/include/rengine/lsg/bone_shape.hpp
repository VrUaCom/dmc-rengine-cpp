#pragma once
#include "rengine/lsg/living_body.hpp"

#include <array>
#include <span>
#include <vector>

// A long bone as a shape that genes can change. Its axis, and how thick it is along it, are read from the formula of the
// bone. Making it longer or thicker is one map of space: the bone, the places where muscles hold on to it, the joint
// below, the fat and the skin all go through the same map, so nothing comes loose. Millimetres, rest pose, left side.
namespace rengine::lsg::living {
struct BoneGene {
  float length{1};                              // of the whole bone; the ends keep their shape, the shaft gives the length
  float shaft{1};                               // how thick the shaft is
  float knee{1};                                // how wide the lower end is
};

class LongBone {
public:
  LongBone(const Bone& bone, BoneGene gene = {});
  // Where a point of the usual body lies in the changed one, and back.
  Vec apply(Vec rest) const noexcept;
  Vec undo(Vec changed) const noexcept;
  Vec shift() const noexcept { return shift_; } // of the joint below and everything that hangs on it
  float length() const noexcept { return long_; }
  // Along the bone 0..1 from the hip to the knee, the angle around its axis, and mm from the axis.
  struct Place { float along, turn, away; };
  Place place(Vec rest) const noexcept;
  Bone changed(const Bone&) const;              // the same bone as a new formula

  // The bone in short: rings around the axis, a ball for the head and a cone for the neck.
  static constexpr int kRings = 28, kWaves = 5;
  static constexpr int kNumbers = kRings * (2 + 1 + 2 * kWaves) + 10;
  float brief(Vec rest) const noexcept;         // signed distance, near enough
  struct Ring { float x, y; std::array<float, 1 + 2 * kWaves> wave; };  // the middle, and how the radius goes around it
  const std::array<Ring, kRings>& rings() const noexcept { return ring_; }

private:
  Vec top_{}, down_{}, side_{}, front_{};       // the straight axis
  float long_{};
  BoneGene gene_;
  Vec shift_{};
  std::array<Ring, kRings> ring_{};
  Vec head_{}, neck_{}; float head_radius_{}, neck_from_{}, neck_to_{};
  Vec centre(float along) const noexcept;       // of the curved axis, in side_ and front_
  float thick(float along) const noexcept;
  float wider(float along) const noexcept;
};

// The body, its skin and its poses after the change of both thighs.
Body reshaped(Body body, const LongBone& thigh);
std::vector<float> reshaped(std::span<const float> skin, const LongBone& thigh);
void repose(std::vector<Pose>& poses, const LongBone& thigh);  // the output of whole_body_poses

// The two ends of every muscle on the bones they hold on to.
struct Grip { int muscle; bool end; int bone; float above; Vec rest; };  // above: mm from the surface
std::vector<Grip> grips(const Body& body);
}  // namespace rengine::lsg::living
