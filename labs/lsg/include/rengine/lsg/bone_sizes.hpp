#pragma once
#include "rengine/lsg/living_body.hpp"

#include <array>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

// Every bone with a size of its own. Each has one exact map of space that can be undone: about its middle, along its axis,
// or, in a finger, from the joint, where a longer link pushes the next one out. Flesh and skin have no map of their own:
// they go as the bones next to them. Shares of the usual size, on the usual body, before limbs and trunk change.
namespace rengine::lsg::living {
struct BoneSize {
  float length{1}, width{1}, depth{1};          // along a long bone and across it; else up, aside and forward
  bool usual() const noexcept { return length == 1 && width == 1 && depth == 1; }
  bool operator==(const BoneSize&) const = default;
};
// One gene for left and right. long_too: false for the bones that a limb already makes longer.
struct BoneKind { std::string_view name; Role role, other; bool long_too; };
std::span<const BoneKind> bone_kinds();         // in an order that never changes: new ones come at the end
int kind_of(Role) noexcept;                     // -1 when there is none

struct SizeGenes {
  BoneSize head, jaw, girdle, hand, foot;       // the part as a whole: about the neck, the hinge of the jaw, the shoulder, wrist and ankle
  std::vector<BoneSize> bone;                   // one for each of bone_kinds(), or nothing
  bool usual() const noexcept;
  bool operator==(const SizeGenes&) const = default;
};

// A turn, a stretch and a shift in one.
struct Affine {
  std::array<Vec, 3> row{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}; Vec move{};
  Vec apply(Vec p) const noexcept;
  Affine undone() const noexcept;
};

class Sizes {
public:
  Sizes(const Body& usual, SizeGenes genes);
  bool usual() const noexcept { return usual_; }
  // By the number of the bone in the body.
  bool changes(std::size_t bone) const noexcept { return !usual_ && way_[bone].on; }
  Vec bone(std::size_t bone, Vec rest) const noexcept;
  Vec undo(std::size_t bone, Vec changed) const noexcept;
  bool cage() const noexcept { return cage_; }  // ribs or breastbone are changed, so the wall between them is too
  // Flesh and skin that go with a joint of the body, on either side.
  Vec soft(int joint, Vec rest) const;
  bool apart(int joint) const noexcept { return zone(joint) >= 4; }   // hands, feet and head keep to their own bones
  // The head as a whole, about the uppermost vertebra.
  bool head_usual() const noexcept { return g_.head.usual(); }
  Vec head(Vec p) const noexcept;
  Vec head_undo(Vec p) const noexcept;
  Vec neck() const noexcept { return neck_; }
  float collar() const noexcept { return collar_; }  // length of the collar bone: it carries the shoulder
  // Joints between bones that are moved: of fingers and toes. Left side.
  struct Knuckle { int joint, above; Vec was, now; };
  std::span<const Knuckle> knuckles() const noexcept { return knuckle_; }
  Vec tip() const noexcept { return tip_; }     // the outer end of the collar bone

private:
  struct Way { Affine to, back; bool jaw{false}, on{false}; };
  const Body* body_;                            // must outlive this
  SizeGenes g_;
  bool usual_{true}, cage_{false};
  float collar_{1};
  std::vector<Way> way_;
  std::vector<std::vector<int>> of_zone_;       // the bones that flesh of a zone may follow
  std::vector<bool> moves_;                     // and whether one of them is changed
  Vec neck_{0, 1590, -78}, hinge_{}, tip_{};
  float chin_{}, bite_{};
  std::vector<Knuckle> knuckle_;
  int zone(int joint) const noexcept;
  Vec bitten(Vec p) const noexcept;
  Vec unbitten(Vec p) const noexcept;
};
}  // namespace rengine::lsg::living
