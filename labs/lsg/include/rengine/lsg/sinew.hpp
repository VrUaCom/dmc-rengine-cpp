#pragma once

#include "rengine/lsg/muscle_root.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// Muscles do not hold on to bones themselves: sinew does. This program knows every piece of it and of what kind it is, how long it is
// in a pose, and where it lies. It draws nothing; one who wants to look at a piece asks for its places.
namespace rengine::lsg::living {
enum class SinewKind : std::uint8_t {
  tendon,                                       // of one muscle, to a bone
  shared,                                       // one tendon of several muscles, as that of the heel
  sheet,                                        // a broad sinew without a bone of its own, as the white line of the belly
  ligament,                                     // from bone to bone
  ring,                                         // a band around wrist or ankle that keeps the long tendons down
  web                                           // the thin film between the bundles of one broad muscle, as over the back
};
struct Sinew {
  SinewKind kind{};
  std::vector<int> ends;                        // 2 * muscle + (1 for its far end); of a web: the two bundles; of a ligament: itself
  int bone{-1};                                 // what it holds on to; -1 for a sheet, a web and a ring
  float rest{};                                 // mm from flesh to hold in the resting pose
  int ring{-1};                                 // of a ring: which one
};
// A band around a limb. The tendons run inside it, so it is never tighter than what it holds.
struct Ring {
  std::string name;
  int joint{};                                  // the plane goes with this one
  Vec middle{}, along{}, side{}, up{};          // in the resting pose
  float wide{};                                 // mm along the limb
  struct Hold { int bone; Vec rest; };
  std::vector<Hold> bones;                      // the outermost points of the bones there
};
struct Sinews { std::vector<Sinew> list; std::vector<Ring> rings; };
Sinews sinews(const Body& body, std::span<const Shape> atrest, std::span<const Fibre> fibres, int rays);

inline constexpr int kRingTurns = 32;
// Both edges of a ring in a pose: kRingTurns points of the one, then of the other.
std::array<Vec, 2 * kRingTurns> ring_places(const Ring& ring, std::span<const Shape> muscles, std::span<const Pose> joints, std::span<const Pose> bones, int rays);
// How much longer a tendon is than at rest, as a share; ends as from fibre_ends. A real one gives about .04 before it hurts, .08 before it tears.
float strain(const Sinew& sinew, std::span<const Shape> muscles, std::span<const Vec> ends, int rays);
}  // namespace rengine::lsg::living
