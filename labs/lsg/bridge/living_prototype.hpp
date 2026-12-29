#pragma once
#include "dmc_rengine/modviz/character_prototype.hpp"
#include "rengine/lsg/living.hpp"

#include <string>

// The way from a living body into DMC Rengine: the body at rest, or in any pose, as a character prototype.
namespace rengine::lsg::living {
struct Bake {
  bool fine{true};                              // with the triangles added at the fine places; without them only the points of the scan
};
// The nodes are the joints of the rig, but of the 25 links of the spine every other one: the vertex skin of the game counts to 64.
dmc::rengine::modviz::CharacterPrototype bake(Living& body, const Stock& stock, std::string name, Bake how = {});
}  // namespace rengine::lsg::living
