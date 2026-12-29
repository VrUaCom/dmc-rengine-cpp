#pragma once

#include "rengine/lsg/living_body.hpp"

#include <span>
#include <vector>

namespace rengine::lsg::living {

// A muscle that is solved ends where its flesh and cord get too thin to take room. Its last fibres go on from there: into the skin
// of a bone, or into a sheet that it shares with another muscle, as the muscles of the belly do in the white line.
// One fibre goes on from each ray of the last section.
struct Fibre {
  int bone{-1};                                 // it ends on this bone,
  Vec rest{};                                   // here in the resting pose;
  int muscle{-1}, section{}, ray{};             // or, without a bone, on this place of another muscle
};
// atrest: the muscles in the resting pose, `rays` around each section. Returns muscles x 2 ends x rays; a fibre that finds nothing holds neither.
std::vector<Fibre> fibres(const Body& body, std::span<const Shape> atrest, int rays);
// Where they end in a pose: bones as in Frame::bones, muscles of the same level as those they were made from.
// A fibre without a hold ends where it begins.
std::vector<Vec> fibre_ends(std::span<const Fibre> fibres, std::span<const Shape> muscles, std::span<const Pose> bones, int rays);
Vec surface_point(const Shape& muscle, int section, int ray, int rays) noexcept;
}  // namespace rengine::lsg::living
