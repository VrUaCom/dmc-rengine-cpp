#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dmc::rengine::modviz {

// A generated character before it belongs to any game file: one skinned mesh
// in millimetres, y up, z to the front, left side on +x. It is held to the
// limits of the recovered MOD vertex skin (three influences, five-bit weights
// with the sum of 31, node index * 4 in one byte), so a later writer has
// nothing to give up. This is not a MOD document and no game resource: what
// comes from the game still goes through GDSpaces.
struct PrototypeNode final {
    int parent{-1};  // always before its children; -1 for the root
    std::array<float, 3> rest{};
    std::string name;
};

struct PrototypeInfluence final {
    std::uint8_t node{};
    std::uint8_t quantized_weight{};  // 0: unused
};

using PrototypeVertexSkin = std::array<PrototypeInfluence, 3>;

struct CharacterPrototype final {
    std::string name;
    std::vector<float> positions;  // x, y, z
    std::vector<float> normals;    // of the length 1
    std::vector<std::uint32_t> triangles;
    std::vector<PrototypeNode> nodes;
    std::vector<PrototypeVertexSkin> skin;

    [[nodiscard]] std::size_t vertex_count() const noexcept {
        return positions.size() / 3U;
    }
};

inline constexpr std::size_t prototype_node_limit = 64U;

enum class PrototypeStatus : std::uint8_t {
    ok,
    empty,
    stream_size_mismatch,
    triangle_out_of_range,
    not_finite,
    normal_not_unit,
    node_limit_exceeded,
    node_order,
    skin_sum_mismatch,
    skin_node_invalid,
};

[[nodiscard]] std::string_view to_string(PrototypeStatus status) noexcept;
[[nodiscard]] PrototypeStatus validate(const CharacterPrototype& prototype);

struct EncodedVertexSkin final {
    std::array<std::uint8_t, 4> blend_indices{};
    std::uint16_t packed_weights{};
};

// The bytes that formats::mod::decode_vertex_skin reads. The topology bit
// stays clear: strips are the matter of a writer.
[[nodiscard]] EncodedVertexSkin encode_vertex_skin(
    const PrototypeVertexSkin& skin) noexcept;

} // namespace dmc::rengine::modviz
