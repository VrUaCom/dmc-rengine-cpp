#pragma once
#include "rengine/lsg/bone_shape.hpp"
#include "rengine/lsg/breath.hpp"
#include "rengine/lsg/living_body.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The one place that says what can be changed in a living body. A gene has a number for ever, a species says what is normal
// for it and how far it goes, and a genome holds only what differs from the species. Everything the body needs is
// expressed from that.
namespace rengine::lsg::dna {
enum class Layer : std::uint8_t { bone, muscle, fat, breath, skin };
enum class Trait : std::uint8_t { length, width, depth, shaft, end, size, definition, motion, tension, place, aim, shape, sag, softness, firmness };
enum class Unit : std::uint8_t { ratio, share, millimetre, degree };     // of the usual size; 0 to 1; mm; degrees
enum class Cost : std::uint8_t { frame, pack };                  // seen in the next frame, or the body has to be packed again
// The numbers are part of the numbers of genes: never change one, never use one again.
enum class Region : std::uint8_t {
  whole = 0, thigh = 1, shank = 2, upper_arm = 3, forearm = 4, loin = 5, chest = 6, neck = 7, pelvis = 8, face = 9, bones = 10,
  arms = 32, back, belly, breath, calf, breast, eyes, feet, forearms, glutes, hamstrings, hands, head, hip, inner_thigh, ligaments,
  nape, pelvic_floor, quadriceps, shin, shoulders, throat       // the groups of muscles
};

enum class GeneId : std::uint16_t {
  none = 0,
  thigh_length = 1, thigh_shaft = 2, thigh_knee = 3, shank_length = 4, shank_shaft = 5, upper_arm_length = 6, upper_arm_shaft = 7,
  forearm_length = 8, forearm_shaft = 9, loin_length = 10, chest_length = 11, neck_length = 12, chest_width = 13, chest_depth = 14,
  pelvis_width = 15, bone_size = 16, muscle_size = 17, fat_size = 18, definition = 19, breath_chest = 20, breath_belly = 21, fat_inner = 22, skin_tension = 23,
  pec_gap = 24, pec_low = 25, pec_high = 26, pec_arm = 27, breast_size = 30, breast_depth = 31, breast_width = 32,
  breast_gap = 33, breast_lift = 34, breast_out = 35, breast_tilt = 36, breast_top = 37, breast_sag = 38, breast_apart = 39, buttock_depth = 41,
  buttock_width = 42, buttock_gap = 43, buttock_lift = 44, buttock_out = 45, buttock_top = 47, buttock_sag = 48, buttock_hold = 49,
  give_fat = 50, give_side = 51, give_muscle = 52, give_skin = 53, give_damping = 54, firm_breast = 55, firm_buttock = 56,
  skull_width = 60, skull_height = 61, skull_depth = 62, face_length = 63, forehead_depth = 64, brow_depth = 65, eye_gap = 66, eye_size = 67, eye_tilt = 68,
  cheekbone_width = 69, cheek_fullness = 70, jaw_width = 71, chin_width = 72, chin_depth = 73, nose_length = 74, nose_width = 75, nose_depth = 76, nose_bridge = 77,
  mouth_width = 78, lip_upper = 79, lip_lower = 80, lip_depth = 81, ear_size = 82, ear_out = 83,
  head_size = 300, jaw_size = 303, girdle_size = 306, hand_size = 309, foot_size = 312,   // three each: length, width, depth
  pelvis_length = 315, pelvis_depth = 316
  // 400 + 3 * place in living::bone_kinds(): length, width and depth of a single bone, left and right alike.
  // 100 + region: the muscles of a group. 200 + region: the fat over it. From 1000: single muscles, see src/muscle_genes.inc.
};
constexpr GeneId muscles_of(Region group) noexcept { return static_cast<GeneId>(100 + static_cast<int>(group)); }
constexpr GeneId size_of(int kind, int axis) noexcept { return static_cast<GeneId>(400 + 3 * kind + axis); }
constexpr GeneId fat_over(Region group) noexcept { return static_cast<GeneId>(200 + static_cast<int>(group)); }

struct Gene {
  GeneId id;
  std::string_view name;                        // no two are the same
  Layer layer; Region region; Trait trait; Unit unit; Cost cost;
  bool paired;                                  // left and right may differ
};
std::span<const Gene> genes() noexcept;         // in the order of their numbers
const Gene* find(GeneId) noexcept;              // nullptr when there is none
const Gene* find(std::string_view name) noexcept;
float step(Unit) noexcept;                      // the smallest change that is kept

enum class SpeciesId : std::uint16_t { human = 1 };
struct Range { float low, high, normal; };
struct Species {
  SpeciesId id;
  std::string_view name;
  living::Plan plan;                            // how many vertebrae, ribs, fingers
  std::vector<std::optional<Range>> ranges;     // one for each of genes(); nothing where the species has no such part
  const Range* range(GeneId) const noexcept;
};
const Species& human();
const Species* find(SpeciesId) noexcept;

enum class Side : std::uint8_t { both, left, right };
struct Locus { GeneId gene; Side side; std::int32_t steps; bool operator==(const Locus&) const = default; };

enum class Fault : std::uint8_t { none, letter, length, checksum, format, species, gene, side, range, form };
class Genome {
public:
  explicit Genome(const Species& species) : species_(&species) {}   // the usual body; the species must outlive it
  const Species& species() const noexcept { return *species_; }
  std::span<const Locus> loci() const noexcept { return loci_; }    // only what is not normal, one way to write each body
  // Held inside the range. False when the species has no such gene, or it has no sides.
  bool set(GeneId, float value, Side side = Side::both);
  float get(GeneId, Side side = Side::left) const;                  // both: the left one. Throws std::out_of_range without such a gene

  // As letters A, C, G and T. New genes do not change what an old strand means.
  std::string strand() const;
  struct Reading;
  static Reading read(std::string_view strand);
  bool operator==(const Genome& o) const noexcept { return species_->id == o.species_->id && loci_ == o.loci_; }

private:
  const Species* species_;
  std::vector<Locus> loci_;                     // by number of the gene, then side
  std::int32_t steps(GeneId, Side) const;
};
struct Genome::Reading { std::optional<Genome> genome; Fault fault{Fault::none}; std::uint32_t gene{}; };  // gene: the number that is at fault

// What the layers of the living body take, all from one genome.
struct Expressed {
  living::Limbs limbs;                          // for Figure
  living::BreathGenes breath;                   // for Breath
  float muscle{1}, fat{1}, definition{0}, bone{0}, tight{1};
  living::Tissue tissue;
  std::vector<float> muscles, fats;             // one for each muscle of the body
  living::Genes genes() const& noexcept { return {muscle, fat, definition, muscles, fats, bone, tight, tissue}; }   // for Solver, while this lives
  living::Genes genes() const&& = delete;
};
// Throws std::invalid_argument when the body has a muscle or a group without a gene.
Expressed express(const Genome&, const living::Body&);
}  // namespace rengine::lsg::dna
