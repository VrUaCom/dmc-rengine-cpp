#pragma once
#include "rengine/lsg/living_body.hpp"

#include <span>
#include <vector>

// Clothes: a separate layer of cloth over any skin. It is cut from the skin at rest, but then lives on its own:
// it has weight, stretches, folds, rubs against the body and lags behind it. The body does not know about it,
// so a garment can be put on, taken off or changed at any time.
namespace rengine::lsg::living {
struct Cloth {
  float weight{.22f};                           // kg/m2
  float stretch{900};                           // N/m: resistance along the threads; more is stiffer
  float bend{6};                                // N/m: resistance to folding
  float friction{.45f};                         // against the skin, 0..1
  float thickness{1.6f};                        // mm from skin to cloth
};
struct LegCut {
  float waist{985}, hem{690};                   // heights in the rest pose, mm
  float ease{3};                                // room at the hips, mm
  float flare{14};                              // extra room at the hem, mm
  float band{28};                               // height of the elastic waistband, mm
  float snug{0};                                // sewn this much smaller than the body, 0..0.3
  float grip{0};                                // how firmly it follows the skin below the band, 0..1
  Cloth cloth{};
};
LegCut shorts_cut();                            // loose woven cloth down to the middle of the thigh
LegCut leggings_cut();                          // thin elastic knit down to the ankle, tight all over

class Garment {
public:
  // skin: the body at rest, standing. Throws std::invalid_argument if the cut does not give one waist and two legs.
  static Garment legwear(std::span<const float> skin, std::span<const int> triangles, const LegCut& cut);

  // skin: the final skin of this frame, same vertices as at rest. dt in seconds.
  void step(std::span<const float> skin, float dt);
  // Dresses the body anew on the next step: after a teleport, or when it is put on.
  void reset() noexcept { worn_ = false; }

  std::span<const float> vertices() const noexcept { return place_; }
  std::span<const int> triangles() const noexcept { return faces_; }
  std::vector<float> normals() const;
  // One flag per skin triangle that is fully under the cloth and need not be drawn.
  const std::vector<char>& hidden() const noexcept { return hidden_; }
  // For drawing only: presses the skin a few mm inwards under the cloth, so that no corner of it shows through.
  void tuck(std::span<float> skin) const;
  int openings() const noexcept { return openings_; }

private:
  struct Tie { int a, b; float length, give; };              // give: compliance, m/N
  struct Touch { int triangle; float u, v, w; };
  struct Root { int a, b, c; float u, v, w; };                // where on the skin it was cut from
  void fill(std::span<const float> skin, std::vector<float>& out) const;
  void dress(std::span<const float> skin);
  void find(std::span<const float> skin);
  void advance(std::span<const float> skin, std::span<const float> from, float dt);

  Cloth cloth_;
  std::vector<Root> roots_;
  std::vector<float> lift_, mass_, hold_, place_, speed_, old_, skin_, before_, now_, normal_;
  std::vector<int> faces_, skin_faces_, first_, around_;       // triangles around every skin vertex
  std::vector<int> beside_, begin_;                            // neighbours of every skin vertex
  std::vector<int> last_;                                      // nearest skin vertex
  std::vector<int> region_, region_faces_;                     // the part of the skin that can touch it
  std::vector<Tie> ties_;
  std::vector<Touch> touch_;
  std::vector<char> hidden_;
  std::vector<float> tuck_;                                    // mm, for every vertex of region_
  int openings_{};
  bool worn_{};
};
}  // namespace rengine::lsg::living
