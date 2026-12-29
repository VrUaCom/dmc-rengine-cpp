#include "dmc_rengine/formats/mod_skin.hpp"
#include "dmc_rengine/modviz/character_prototype.hpp"

#include <cstdlib>
#include <iostream>

namespace {
using namespace dmc::rengine;

void require(bool ok, const char* what) {
    if (!ok) {
        std::cerr << "FAILED: " << what << '\n';
        std::exit(1);
    }
}

modviz::CharacterPrototype triangle() {
    modviz::CharacterPrototype p;
    p.name = "triangle";
    p.positions = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    p.normals = {0, 0, 1, 0, 0, 1, 0, 0, 1};
    p.triangles = {0, 1, 2};
    p.nodes = {{-1, {}, "root"}, {0, {0, 1, 0}, "child"}};
    p.skin.assign(3, {{{0, 20}, {1, 11}, {0, 0}}});
    return p;
}
} // namespace

int main() {
    using modviz::PrototypeStatus;
    require(modviz::validate(triangle()) == PrototypeStatus::ok, "a whole prototype");
    require(modviz::validate({}) == PrototypeStatus::empty, "nothing");

    auto p = triangle();
    p.triangles[1] = 3;
    require(modviz::validate(p) == PrototypeStatus::triangle_out_of_range, "triangle");
    p = triangle();
    p.normals[2] = .5F;
    require(modviz::validate(p) == PrototypeStatus::normal_not_unit, "normal");
    p = triangle();
    p.nodes[1].parent = 1;
    require(modviz::validate(p) == PrototypeStatus::node_order, "own parent");
    p = triangle();
    p.skin[2][0].quantized_weight = 19;
    require(modviz::validate(p) == PrototypeStatus::skin_sum_mismatch, "sum");
    p = triangle();
    p.skin[2][1].node = 0;
    require(modviz::validate(p) == PrototypeStatus::skin_node_invalid, "the same node twice");
    p = triangle();
    for (int i = 0; i < 63; ++i) p.nodes.push_back({0, {}, "more"});
    require(modviz::validate(p) == PrototypeStatus::node_limit_exceeded, "65 nodes");

    // What is written, the recovered decoder reads back, up to the last node.
    for (int node = 2; node < 64; ++node) {
        const modviz::PrototypeVertexSkin skin{{{static_cast<std::uint8_t>(node), 17}, {1, 9}, {0, 5}}};
        const auto raw = modviz::encode_vertex_skin(skin);
        const auto back = formats::mod::decode_vertex_skin(raw.blend_indices, raw.packed_weights, 64);
        require(back.ok() && !back.skin.topology_break && back.skin.influence_count == 3, "decodes");
        for (std::size_t i = 0; i < 3; ++i) {
            require(back.skin.influences[i].bone_index == skin[i].node &&
                        back.skin.influences[i].quantized_weight == skin[i].quantized_weight,
                    "the same influence");
        }
    }
    std::cout << "character prototype contract holds\n";
}
