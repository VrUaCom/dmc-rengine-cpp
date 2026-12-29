#pragma once
#include <cstdint>
#include <string>
#include <string_view>

// What a bone is in a body, whatever its name in a file. The code asks for the third rib on the left, never for "rib2L".
namespace rengine::lsg::living {
enum class Part : std::uint8_t {
  none,
  skull, vault, jaw, tooth,                     // vault: forehead, crown and back of the skull
  vertebra, disc, sacrum, hyoid,
  rib, cartilage, breastbone, chest_wall,       // chest_wall: the muscles between the ribs as one closed field
  collar, blade, humerus, radius, ulna, carpal, metacarpal, finger,
  ilium, femur, kneecap, tibia, fibula, tarsal, metatarsal, toe, sesamoid,
  meniscus, eye, ear_bone, throat               // soft, but as firm as a bone here
};
enum class Flank : std::uint8_t { middle, left, right };
struct Role {
  Part part{Part::none};
  std::uint8_t number{};                        // vertebrae from the pelvis up, ribs from the top down, fingers from the thumb, toes from the big one; from 0
  std::uint8_t link{};                          // of a finger or toe: 1 is the one next to the hand or foot
  Flank flank{Flank::middle};
  bool operator==(const Role&) const = default;
};
constexpr Role left(Part part, int number = 0, int link = 0) noexcept { return {part, static_cast<std::uint8_t>(number), static_cast<std::uint8_t>(link), Flank::left}; }
constexpr Role middle(Part part, int number = 0) noexcept { return {part, static_cast<std::uint8_t>(number), 0, Flank::middle}; }
constexpr Role other_side(Role r) noexcept { if (r.flank != Flank::middle) r.flank = r.flank == Flank::left ? Flank::right : Flank::left; return r; }
constexpr bool of_skull(Part p) noexcept { return p >= Part::skull && p <= Part::tooth; }
constexpr bool of_hand(Part p) noexcept { return p >= Part::carpal && p <= Part::finger; }
constexpr bool of_foot(Part p) noexcept { return p >= Part::tarsal && p <= Part::sesamoid; }

// The only place that reads names: those of the bone files. Throws std::invalid_argument for a bone it does not know.
Role role_of(std::string_view name);
std::string words(Role);                        // for messages: "rib 9, left"

// How many of everything that is counted a kind of body has.
struct Plan {
  int loin, chest, neck;                        // vertebrae
  int ribs, cartilages;                         // pairs
  int fingers, toes;
  constexpr int vertebrae() const noexcept { return loin + chest + neck; }
  // The vertebra a rib hangs on: the first rib on the uppermost of the chest.
  constexpr int vertebra_of(int rib) const noexcept { return loin + chest - 1 - rib; }
};
constexpr Plan kHumanPlan{5, 12, 7, 12, 7, 5, 5};
}  // namespace rengine::lsg::living
