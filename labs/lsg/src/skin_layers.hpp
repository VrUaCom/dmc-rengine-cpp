#pragma once
// Shared by the parts of the skin; not for users of the library.
#include "rengine/lsg/living_body.hpp"

namespace rengine::lsg::living {
// Tissue is almost incompressible: a volume (mm3) that was pressed away at `source` comes out around it, where the
// layers are soft. held: 1 for vertices that cannot move, 0 for free ones.
void swell(const Skin&, std::span<float> skin, std::vector<float> source, const std::vector<float>& held, double lost, int passes, float most);
double volume(std::span<const float> skin, std::span<const int> triangles);
}  // namespace rengine::lsg::living
