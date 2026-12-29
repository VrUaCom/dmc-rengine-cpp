#pragma once
#include "dmc_rengine/modviz/character_prototype.hpp"
#include "rengine/lsg/living.hpp"

#include <string>

// The way from a living body into DMC Rengine: the body at rest as a character prototype. Its nodes stand where the joints are at
// rest, so a pose is the matter of the engine that turns them. Asks the body for a frame: the last one is no longer valid.
namespace rengine::lsg::living {
struct Bake {
  bool fine{true};                              // with the triangles added at the fine places; without them only the points of the scan
};
// The nodes are the joints of the rig, but of the 25 links of the spine every other one: the vertex skin of the game counts to 64.
dmc::rengine::modviz::CharacterPrototype bake(Living& body, const Stock& stock, std::string name, Bake how = {});
}  // namespace rengine::lsg::living
