#pragma once
#include "rengine/lsg/living_body.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

// How one body becomes another of the same plan: the usual woman the usual man. The table of muscles is written once, in
// the measures of one scan; here its paths, bones and joints are carried over to another body.
namespace rengine::lsg::living {
class Mould {
public:
  struct Twin {                                 // of a bone of the left half or the middle
    Role role;
    Vec middle{}, half{};                       // the box where the correction holds
    std::array<Vec, 3> row{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}, back{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    Vec move{};
    std::array<Vec, 20> bend{};
    bool bends{false};
    Vec bent(Vec p) const noexcept;
    Vec apply(Vec rest) const noexcept;
    Vec undo(Vec other) const noexcept;
  };
  explicit Mould(std::span<const std::uint8_t> file);   // of body/make_mould.py; throws std::invalid_argument
  const Twin* find(const Role&) const noexcept;
  float away() const noexcept { return away_; }  // mm forwards that the other body is moved, skin and all
  std::uint32_t mark() const noexcept { return mark_; }  // tells moulds apart

private:
  std::vector<Twin> twin_;
  float away_{};
  std::uint32_t mark_{};
};
// skin, other: the two skins, vertex for vertex; the other one already moved by away().
Body moulded(const Body& usual, const Mould& mould, std::span<const float> skin, std::span<const float> other);
}  // namespace rengine::lsg::living
