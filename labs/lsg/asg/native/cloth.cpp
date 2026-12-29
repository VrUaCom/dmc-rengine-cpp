// Clothes for the page: what asg/cloth.js calls. It is a module of its own, small enough to run between two pictures.
#include "rengine/lsg/garment.hpp"

#include <cstdlib>
#include <memory>
#include <span>
#include <vector>

using namespace rengine::lsg::living;
namespace {
std::unique_ptr<Garment> worn;
std::vector<float> normals, deep;
}
#define ENTRY(name) __attribute__((export_name(#name)))
extern "C" {
ENTRY(take) void* take(int n) { return std::malloc(static_cast<std::size_t>(n)); }
ENTRY(give) void give(void* p) { std::free(p); }
// skin, form: three numbers for each of n points; inside: mm within the edge; tri: 3 * m corners.
ENTRY(cut) int cut(const float* skin, const float* form, const float* inside, int n, const int* tri, int m, int openings, float ease, float snug, float weight, float stretch, float bend, float friction, float hangs, int fine) {
  const auto k = static_cast<std::size_t>(n);
  SuitCut c;
  c.ease = ease; c.snug = snug; c.fine = fine != 0; c.hangs = hangs; c.cloth = {weight, stretch, bend, friction, 1.8f};
  worn = std::make_unique<Garment>(Garment::suit({skin, 3 * k}, {tri, 3 * static_cast<std::size_t>(m)}, {inside, k}, form ? std::span<const float>{form, 3 * k} : std::span<const float>{}, openings, c));
  deep = worn->taken({inside, k});
  return static_cast<int>(worn->vertices().size() / 3);
}
ENTRY(depths) const float* depths() { return deep.data(); }                     // mm from the edge
ENTRY(step) void step(const float* skin, int n, float dt) { worn->step({skin, 3 * static_cast<std::size_t>(n)}, dt); }
ENTRY(points) const float* points() { return worn->vertices().data(); }
ENTRY(outward) const float* outward() { normals = worn->normals(); return normals.data(); }
ENTRY(faces) const int* faces() { return worn->triangles().data(); }
ENTRY(face_numbers) int face_numbers() { return static_cast<int>(worn->triangles().size()); }
ENTRY(drawn) float drawn() { return worn->drawn(); }
ENTRY(away) float away() { return worn->away(); }
}
