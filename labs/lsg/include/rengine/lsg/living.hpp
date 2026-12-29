#pragma once
#include "rengine/lsg/joint_skin.hpp"
#include "rengine/lsg/living_genome.hpp"
#include "rengine/lsg/mould.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

// The one way in. grow() makes a body from a genome, Living::frame() makes one picture of it from a movement. The order of
// the layers, bones, muscles, fascia, fat and skin, is written in living.cpp and nowhere else.
namespace rengine::lsg::living {
// What was measured on one real body: its bones, its skin, and how the skin hangs on the joints.
struct Scan {
  std::vector<Bone> bones;                      // read_bones()
  std::vector<float> skin;                      // x, y, z
  std::vector<int> triangles;
  std::vector<std::uint8_t> index;              // four joints of each vertex
  std::vector<float> weight;                    // and their shares
  float fat{12};                                // mm of fat under this skin
};
// body: json with "v" and "tri". weights: four bytes of a head, four joints for each vertex, then four shares of 255.
// Throws std::invalid_argument when the three do not belong together.
Scan read_scan(std::string_view body, std::span<const std::uint8_t> bones, std::span<const std::uint8_t> weights);

// The usual body of a species, made once from a scan. Everybody who grows from it shares it.
class Stock {
public:
  explicit Stock(Scan scan, const dna::Species& species = dna::human());
  // Another body of the same plan, as the usual man after the usual woman. body: json with "v", vertex for vertex as in `from`;
  // it is moved forwards by mould.away(), and so must be the joints of every pose. fat: mm under this skin.
  Stock(const Stock& from, const Mould& mould, std::string_view body, float fat);
  const Scan& scan() const noexcept { return scan_; }
  const Refined& finer() const noexcept { return finer_; }     // where the points after those of the scan come from
  std::span<const int> faces() const noexcept { return faces_; }   // of the scan alone, without those points
  const Body& usual() const noexcept { return usual_; }
  const dna::Species& species() const noexcept { return *species_; }
  std::uint32_t mark() const noexcept { return mark_; }  // 0, or that of the mould: a saved body wakes only on its own stock

private:
  Scan scan_;                                   // with more triangles where the forms are fine: the points of the scan come first
  Refined finer_;
  std::vector<int> faces_;                      // the triangles of the scan itself
  Body usual_;
  const dna::Species* species_;
  std::uint32_t mark_{};
};

struct Breathing { float depth{}, effort{}; };  // as in Breath: how full the lungs are, and whether they fill
struct Motion {
  std::span<const Pose> joints{};               // kRigJoints of the rig; empty for the resting pose
  std::optional<Breathing> breath{};
  std::span<const float> tension{};             // one for each muscle, .5 is at ease; empty for all at ease. Breathing adds its own
  std::span<const Solid> solids{};
  Level level{Level::full};
  float dt{0};                                  // s since the last frame. 0: a still picture, nothing lags behind and nothing is remembered
  bool viscous{true}, shake{true};              // with dt: folds take their time, soft tissue swings
  bool skin{true};                              // false: bones and muscles before the skin holds them in, much faster; some then lie a few mm further out
};
// Valid until the next frame() or change().
struct Frame {
  std::span<const float> skin;
  std::span<const int> triangles;
  std::span<const Shape> muscles;               // empty at Level::skinning
  std::span<const Pose> joints;                 // kBodyJoints, with kneecaps, shoulder blades and collar bones
  std::span<const Pose> bones;                  // one for each bone of body(), breath included
  int touched{};                                // vertices where skin meets skin or something hard
};

enum class Change : std::uint8_t { none, frame, pack };       // nothing; seen in the next frame; the body was packed again
class Living {
public:
  Living(Living&&) noexcept;
  Living& operator=(Living&&) noexcept;
  ~Living();

  Frame frame(const Motion& motion = {});       // throws std::invalid_argument when the motion is of another body
  // Another genome for the same body. Only genes of the cost `pack` take long. When it throws, the body is as before.
  Change change(const dna::Genome& genome);
  // Whether a change to this genome touches no bone below the head: then it is packed in a moment, the muscles going with the face.
  bool swift(const dna::Genome& genome) const;
  void rest() noexcept;                         // forgets the frames before, as after a cut or a teleport
  void run_on(Solver::Each each);               // the job system of an engine

  // The packed body as bytes, about half a megabyte. wake() goes on from them without packing.
  std::vector<std::uint8_t> save() const;

  const dna::Genome& genome() const noexcept;
  const Body& body() const noexcept;            // bones and muscles as they were packed
  const Solver& solver() const noexcept;        // to ask the last frame: fascia, slides, distances
  const Skin& link() const noexcept;
  std::span<const float> skin() const noexcept; // at rest
  Genes genes() const noexcept;                 // what the genome says to the soft layers; valid until change()
  float dome() const noexcept;                  // mm the diaphragm sinks in a full breath

private:
  struct Self;
  explicit Living(std::unique_ptr<Self>);
  std::unique_ptr<Self> self_;
  friend Living grow(std::shared_ptr<const Stock>, const dna::Genome&, Solver::Each);
  friend Living wake(std::shared_ptr<const Stock>, std::span<const std::uint8_t>, Solver::Each);
};
// Throws std::invalid_argument when the genome is of another species.
Living grow(std::shared_ptr<const Stock> stock, const dna::Genome& genome, Solver::Each each = {});
// A body from save(). Throws std::invalid_argument when the bytes are damaged or of another stock.
Living wake(std::shared_ptr<const Stock> stock, std::span<const std::uint8_t> saved, Solver::Each each = {});

// The layers above the joints, in their order; for one who holds the parts in hand, as the tests of a single layer do.
struct Dress {
  Genes genes{};
  std::span<const float> tension{};
  std::span<const Solid> solids{};
  Level level{Level::full};
  float dt{0};
  Flow* flow{};                                 // with dt over 0
  Inertia* inertia{};
  bool skin{true};
};
// skin: where the joints alone put it; becomes the finished one. Returns how many vertices touch.
int dress(Solver& solver, const Skin& link, std::span<const Pose> poses, std::vector<float>& skin, const Dress& how = {});
}  // namespace rengine::lsg::living
