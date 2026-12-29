#pragma once
#include "rengine/lsg/living_body.hpp"

// The face as one map of space, like that of the trunk: skull, jaw, teeth, the ends of the muscles and the skin all go
// through it, so nothing comes loose. What has no bone under it, lips, cheeks, lids, ears and the tip of the nose, moves
// muscles and skin only. Millimetres of the usual body; the landmarks are in Places.
namespace rengine::lsg::living {
struct FaceGenes {
  // With the bone.
  float skull_wide{1}, skull_high{1}, skull_deep{1};  // shares of the usual; high: above the eyes, deep: behind the ears
  float length{0};                              // from the eyes to the chin
  float forehead{0}, brow{0};                   // how far they stand out
  float eye_gap{0};                             // each eye further from the middle
  float cheekbone{0};                           // each one further out
  float jaw{0};                                 // each corner of the jaw further out
  float chin_wide{1}, chin_deep{0};
  float bridge{0};                              // of the nose: a hump, or a dip
  // Without it.
  float eye_size{1}, eye_tilt{0};               // tilt in degrees: the outer corner up
  float nose_length{0}, nose_wide{1}, nose_deep{0};
  float cheek{0};                               // fuller, or hollow
  float mouth_wide{1}, lip_upper{0}, lip_lower{0}, lips{0};  // how full each lip is; both further forward
  float ear_size{1}, ear_out{0};
  bool operator==(const FaceGenes&) const = default;
};
class Face {
public:
  explicit Face(FaceGenes genes = {}, const Places& at = {});
  bool usual() const noexcept { return g_ == FaceGenes{}; }
  Vec bone(Vec rest) const noexcept;            // where a point of the skull or the jaw goes; either side
  Vec skin(Vec rest) const noexcept;            // and one of muscle or skin
  Vec undo(Vec changed, bool soft) const noexcept;

private:
  FaceGenes g_;
  Places at_;
  Vec way(Vec p, bool soft) const noexcept;
};
}  // namespace rengine::lsg::living
