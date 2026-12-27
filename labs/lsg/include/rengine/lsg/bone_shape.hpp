#pragma once
#include "rengine/lsg/living_body.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// A long bone as a shape that genes can change. Its axis, and how thick it is along it, are read from the formula of the
// bone. Making it longer or thicker is one map of space: the bone, the places where muscles hold on to it, the joint
// below, the fat and the skin all go through the same map, so nothing comes loose. Millimetres, rest pose, left side.
namespace rengine::lsg::living {
struct BoneGene {
  float length{1};                              // of the whole bone; the ends keep their shape, the shaft gives the length
  float shaft{1};                               // how thick the shaft is
  float knee{1};                                // how wide the lower end is, on the thigh bone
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

  // The thigh bone in short: rings around the axis, a ball for the head and a cone for the neck.
  static constexpr int kRings = 28, kWaves = 5;
  static constexpr int kNumbers = kRings * (2 + 1 + 2 * kWaves) + 10;
  float brief(Vec rest) const noexcept;         // signed distance, near enough
  struct Ring { float x, y; std::array<float, 1 + 2 * kWaves> wave; };  // the middle, and how the radius goes around it
  const std::array<Ring, kRings>& rings() const noexcept { return ring_; }
  // The straight axis: where it begins, along the bone, and the two ways across.
  std::array<Vec, 4> axis() const noexcept { return {top_, down_, side_, front_}; }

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

// One piece of a limb: a long bone and the one beside it, as on the shank and the forearm. Each swells around its own
// axis, and both grow longer along the first.
class Segment {
public:
  Segment(const Bone& bone, const Bone* beside, BoneGene gene);
  Vec apply(Vec rest) const noexcept { return main_.apply(beside_ ? beside_->apply(rest) : rest); }
  Vec undo(Vec changed) const noexcept { const Vec p = main_.undo(changed); return beside_ ? beside_->undo(p) : p; }
  Vec shift() const noexcept { return main_.shift(); }
  Bone changed(const Bone&) const;
  const LongBone& main() const noexcept { return main_; }

private:
  LongBone main_;
  std::optional<LongBone> beside_;
};

// The proportions of a body: its limbs, left and right alike. `knee` counts for the thigh only.
struct Limbs { BoneGene thigh, shank, upper, fore; };
class Figure {
public:
  Figure(const Body& usual, Limbs limbs);
  Body body() const;                            // bones, muscles and places of the changed body
  // index, weight: four per vertex, as for whole_body_skin().
  std::vector<float> skin(std::span<const float> rest, std::span<const std::uint8_t> index, std::span<const float> weight) const;
  void repose(std::vector<Pose>& poses) const;  // the output of whole_body_poses()
  Vec knee() const noexcept { return part_[1].apply({145, 511, -59}); }      // for whole_body_skin()
  Vec elbow() const noexcept { return part_[3].apply({332, 1206, -85}); }

private:
  const Body* usual_;                           // must outlive the figure
  std::vector<Segment> part_;                   // shank, thigh, forearm, upper arm: the far one first
};

// The two ends of every muscle on the bones they hold on to.
struct Grip { int muscle; bool end; int bone; float above; Vec rest; };  // above: mm from the surface
std::vector<Grip> grips(const Body& body);
}  // namespace rengine::lsg::living
