#include "dmc_rengine/modviz/character_prototype.hpp"

#include "dmc_rengine/formats/mod_skin.hpp"

#include <algorithm>
#include <cmath>

namespace dmc::rengine::modviz {

std::string_view to_string(PrototypeStatus status) noexcept {
    switch (status) {
    case PrototypeStatus::ok: return "ok";
    case PrototypeStatus::empty: return "empty";
    case PrototypeStatus::stream_size_mismatch: return "stream-size-mismatch";
    case PrototypeStatus::triangle_out_of_range: return "triangle-out-of-range";
    case PrototypeStatus::not_finite: return "not-finite";
    case PrototypeStatus::normal_not_unit: return "normal-not-unit";
    case PrototypeStatus::node_limit_exceeded: return "node-limit-exceeded";
    case PrototypeStatus::node_order: return "node-order";
    case PrototypeStatus::skin_sum_mismatch: return "skin-sum-mismatch";
    case PrototypeStatus::skin_node_invalid: return "skin-node-invalid";
    }
    return "empty";
}

PrototypeStatus validate(const CharacterPrototype& prototype) {
    const auto count = prototype.vertex_count();
    if (count == 0U || prototype.triangles.empty() || prototype.nodes.empty()) {
        return PrototypeStatus::empty;
    }
    if (prototype.positions.size() % 3U != 0U ||
        prototype.normals.size() != prototype.positions.size() ||
        prototype.skin.size() != count ||
        prototype.triangles.size() % 3U != 0U) {
        return PrototypeStatus::stream_size_mismatch;
    }
    if (std::ranges::any_of(prototype.triangles, [count](std::uint32_t v) {
            return v >= count;
        })) {
        return PrototypeStatus::triangle_out_of_range;
    }
    if (!std::ranges::all_of(prototype.positions, [](float v) {
            return std::isfinite(v);
        })) {
        return PrototypeStatus::not_finite;
    }
    for (std::size_t i = 0U; i < prototype.normals.size(); i += 3U) {
        const float length = std::hypot(
            prototype.normals[i],
            prototype.normals[i + 1U],
            prototype.normals[i + 2U]);
        if (!(std::abs(length - 1.0F) < 1e-3F)) {
            return PrototypeStatus::normal_not_unit;
        }
    }
    if (prototype.nodes.size() > prototype_node_limit) {
        return PrototypeStatus::node_limit_exceeded;
    }
    for (std::size_t i = 0U; i < prototype.nodes.size(); ++i) {
        const int parent = prototype.nodes[i].parent;
        if (i == 0U ? parent != -1
                    : parent < 0 || static_cast<std::size_t>(parent) >= i) {
            return PrototypeStatus::node_order;
        }
    }
    for (const auto& vertex : prototype.skin) {
        unsigned sum = 0U;
        for (std::size_t i = 0U; i < vertex.size(); ++i) {
            if (vertex[i].quantized_weight == 0U) continue;
            sum += vertex[i].quantized_weight;
            if (vertex[i].node >= prototype.nodes.size()) {
                return PrototypeStatus::skin_node_invalid;
            }
            for (std::size_t j = 0U; j < i; ++j) {
                if (vertex[j].quantized_weight != 0U &&
                    vertex[j].node == vertex[i].node) {
                    return PrototypeStatus::skin_node_invalid;
                }
            }
        }
        if (sum != formats::mod::quantized_weight_sum) {
            return PrototypeStatus::skin_sum_mismatch;
        }
    }
    return PrototypeStatus::ok;
}

EncodedVertexSkin encode_vertex_skin(const PrototypeVertexSkin& skin) noexcept {
    EncodedVertexSkin out;
    unsigned packed = 0U;
    for (std::size_t i = 0U; i < skin.size(); ++i) {
        out.blend_indices[i + 1U] = static_cast<std::uint8_t>(
            skin[i].node * formats::mod::matrix_row_stride);
        packed |= (static_cast<unsigned>(skin[i].quantized_weight) & 0x1FU)
                  << (5U * i);
    }
    out.packed_weights = static_cast<std::uint16_t>(packed);
    return out;
}

} // namespace dmc::rengine::modviz
