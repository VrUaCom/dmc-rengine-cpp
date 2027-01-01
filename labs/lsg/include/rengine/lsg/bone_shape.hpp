#pragma once
#include "rengine/lsg/body_form.hpp"
#include "rengine/lsg/bone_sizes.hpp"
#include "rengine/lsg/face_form.hpp"
#include "rengine/lsg/joint_skin.hpp"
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
  bool operator==(const BoneGene&) const = default;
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

// The trunk: one smooth map of space for spine, ribs, breastbone, blades, collar bones and pelvis. The spine is where it
// was and gives the lengths, the ribs swing out around it. All are shares of the usual body, .7 to 1.4.
struct TrunkGenes {
  float loin{1}, chest{1}, neck{1};             // lengths of the three parts of the spine
  float wide{1}, deep{1};                       // of the chest; the shoulders go out with it
  float hips{1};                                // how wide the pelvis is; the legs stand as far apart
  float hip_high{1}, hip_deep{1};               // and how high and deep
  std::array<float, kHumanPlan.vertebrae()> taller{};  // each vertebra alone, from the pelvis up: 0 is the usual, .1 a tenth more
};
class Trunk {
public:
  explicit Trunk(TrunkGenes genes = {}, const Places& at = {});
  Vec apply(Vec rest) const noexcept;
  Vec undo(Vec changed) const noexcept;
  Vec leg(Vec rest) const noexcept;             // what hangs on a hip of the pelvis; at the midline it stays on its side
  Vec shift(Vec joint) const noexcept;          // of what hangs on a joint as a whole
  bool usual() const noexcept;
  const Places& at() const noexcept { return at_; }

private:
  TrunkGenes g_;
  Places at_;
  float higher(float y) const noexcept;
  float width(float y) const noexcept;
  float depth(float y) const noexcept;
  float behind(float y) const noexcept;
};

// The proportions of a body: its limbs, left and right alike. `knee` counts for the thigh only.
struct Limbs {
  BoneGene thigh, shank, upper, fore;
  TrunkGenes trunk{};
  float inner{0};                               // fat around the bowels, 0 to 1: it pushes the wall of the belly out from inside
  Form form{};                                  // breast, buttock and the hold of the chest muscle
  FaceGenes face{};
  SizeGenes sizes{};                            // each bone alone, and head, jaw, girdle, hands and feet as a whole
};
class Figure {
public:
  Figure(const Body& usual, Limbs limbs);
  Body body() const;                            // bones, muscles and places of the changed body
  // index, weight: four per vertex, as for whole_body_skin().
  std::vector<float> skin(std::span<const float> rest, std::span<const std::uint8_t> index, std::span<const float> weight) const;
  void repose(std::vector<Pose>& poses) const;  // the output of whole_body_poses()
  // The muscles of a packed body whose limbs are those of `was`, for this figure, which has another face and nothing else.
  void other_face(std::vector<Packed>& packed, const Limbs& was) const;
  Places places() const noexcept;               // for whole_body_skin(), together with the usual skin

private:
  const Body* usual_;                           // must outlive the figure
  Trunk trunk_;
  float inner_{};
  Form form_;
  Face face_;
  Sizes sizes_;
  Vec push_{};                                  // of the left shoulder, by the length of the collar bone
  bool still_{};                                // trunk, shoulders and head as usual
  Vec carried(int joint, Vec rest) const noexcept;   // with what a joint hangs on
  Vec bulge(Vec rest) const;                    // way of a point of the wall of the belly, by the fat behind it
  std::array<bool, 4> same_{};                  // pieces with their usual bones
  std::vector<Segment> part_;                   // shank, thigh, forearm, upper arm: the far one first
};

// The surface of the formula as triangles that face outward, with edges of about `edge` mm.
struct Surface { std::vector<float> points; std::vector<int> triangles; };
Surface bone_surface(const Bone& bone, float edge);

// The two ends of every muscle on the bones they hold on to.
struct Grip { int muscle; bool end; int bone; float above; Vec rest; };  // above: mm from the surface
std::vector<Grip> grips(const Body& body);
}  // namespace rengine::lsg::living
