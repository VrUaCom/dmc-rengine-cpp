#pragma once
// Living body: bones, muscles, fascia, fat and skin as one chain of formulas. Millimetres.
//
// A bone is a smooth function of space, the distance to its surface; a muscle is a path between bones with a fixed
// volume. Muscles are not collided as meshes. Each cross-section grows until it meets a bone or
// the surface where it and its neighbour are equally deep. That shared surface is the fascia, so
// one muscle cannot pass through another. Skin keeps its own fat distance from what lies beneath.
//
// Nothing here knows about people: a body is only the tables passed in Body, so an animal is
// another table. The solver keeps no state between frames.
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace rengine::lsg::living {

struct Vec { float x{}, y{}, z{}; };
// Rotation in rows and a translation; maps the rest pose to the current pose.
struct Pose { std::array<Vec, 3> row{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}; Vec move{}; };

// Signed distance to a bone as a cubic B-spline over a turned box. body/make_bones.py describes the numbers.
// Shape and volume are one formula, so holes and arches (pelvis, vertebrae, skull) need nothing special.
struct Bone {
  std::string name, segment;                   // segment of the body the scan assigns it to
  int joint{};                                 // index into the poses
  Vec middle{};
  std::array<Vec, 3> axes{};                   // of the box
  Vec corner{};
  float cell{}, band{}, step{};
  float scanned_volume{};                      // of the scan the formula was fitted to
  std::array<int, 3> size{};
  std::vector<std::int8_t> numbers;
  // p in the rest pose. Negative inside. outward receives the direction away from the surface.
  float distance(Vec p, Vec* outward = nullptr) const noexcept;
};
std::vector<Bone> read_bones(std::span<const std::uint8_t> file);  // throws std::invalid_argument
float bone_volume(const Bone&) noexcept;

struct Point { int joint; Vec rest; };          // moves rigidly with a joint
struct Muscle {
  const char* name;
  float volume;                                 // mm3; sets the share of space when packed
  std::vector<Point> path;                      // origin, guides, insertion
  float tendon_start, tendon_end;               // share of the length without a belly
  const char* group{""};                        // muscles that one gene can change together
  int fan{0};                                   // neighbours in the table with the same number (not 0) are one wide sheet
};

// Two joints that turn against each other. A guide of a muscle inside the reach takes a share of the angle,
// so a muscle bends around the joint in an arc, with its distance to the joint kept, and never in a zigzag.
struct Hinge { int above, below; Vec centre, along; float reach; };  // along: from above to below, unit
// A place where the skin needs more triangles: edges no longer than `edge` at the centre, twice that at the rim.
struct Fine { Vec centre; float radius, edge; };
struct Body { std::vector<Bone> bones; std::vector<Muscle> muscles; std::vector<Fine> fine; std::vector<Hinge> hinges; };

// Skin with triangles added only at chosen places. The new vertices follow their two parents on a curve,
// so any pose of the original skin gives the finer one.
struct Refined {
  int base{};                                   // vertices of the original skin; new ones come after
  std::vector<std::array<int, 2>> parents;      // of each new vertex, in order
  std::vector<int> triangles;
  void apply(std::vector<float>& skin, std::vector<float>& normals) const;
};
Refined refine(std::span<const float> skin, std::span<const int> triangles, std::span<const Fine> places);

enum class Level : std::uint8_t { full, reduced, coarse, skinning };
// Picks a level from how large a millimetre appears on screen, not from distance alone.
Level level_for(float pixels_per_mm) noexcept;

// area is what the section must hold; size weighs a muscle against its neighbours.
struct Section { Vec centre, along, side, up; float area{}, size{}; };
struct Shape {                                  // one muscle in the current pose
  std::vector<Section> sections;
  std::vector<float> radius;                    // sections x rays
  float length{}, rest_length{}, volume{}, target{};
  Vec low{}, high{};
};

struct Skin {                                   // links of skin vertices to what lies beneath
  static constexpr int kNear = 6;
  std::vector<std::int16_t> near;               // vertices x kNear: muscles, then bones; -1 for none
  std::vector<float> fat;                       // thickness of the fat at rest
  std::vector<float> fill;                      // how widely fat rounds the grooves under it at rest
  std::vector<float> even;                      // the same, evened out over the neighbourhood
  std::vector<float> hold;                      // 0 outside the region, 1 inside
  std::vector<int> first, edges;                // neighbours of each vertex
};

struct Genes {
  float muscle{1}, fat{1};
  float definition{0};                          // 0: fat hides the relief as at rest; 1: an even layer that shows it
  std::span<const float> muscles{}, fats{};     // per muscle: its size, and the fat over it; empty for 1
  float bone{0};                                // mm added to every bone
};

// The editable side: one flat list of numbers with names. An editor, such as a DNA helix, changes
// only these values; everything else follows from them.
struct Gene { const char* name; const char* group; float low, high, normal; };
class Dna {
public:
  explicit Dna(const Body&);
  std::span<const Gene> genes() const noexcept { return genes_; }
  float get(int gene) const { return values_.at(static_cast<std::size_t>(gene)); }
  void set(int gene, float value);              // held inside the range of the gene
  int find(const char* name) const noexcept;    // -1 when there is none
  Genes read() noexcept;                        // valid until the next change of this Dna

private:
  std::vector<Gene> genes_;
  std::vector<float> values_, muscles_, fats_;
  std::vector<int> group_;                      // group of each muscle
  int groups_{};
};

class Solver {
public:
  explicit Solver(Body body);
  // tension: 0..1 per muscle, or empty.
  void solve(std::span<const Pose> poses, Level level, Genes genes = {}, std::span<const float> tension = {});
  // Packs the resting muscles: each grows to its neighbours, the bones and the fat under the skin.
  // The packed shape and volume become the rest state. fat is the thickness of the layer in mm.
  void pack(std::span<const Pose> rest, std::span<const float> skin, std::span<const int> triangles, float fat);
  // Depth of a point outside (positive) or inside the solved muscles and bones.
  float distance(Vec p) const noexcept;
  float muscle_distance(int muscle, Vec p, Vec* middle = nullptr) const noexcept;
  float bone_distance(int bone, Vec p, Vec* outward = nullptr) const noexcept;

  // Call after solving the rest pose. Triangles give the neighbours.
  Skin bind(std::span<const float> skin, std::span<const int> triangles, float reach = 45) const;
  // Stretches already posed skin over the muscles, with the layer of fat between them.
  void cover(const Skin&, std::span<float> skin, std::span<const float> normals, Genes genes = {}) const;

  const Body& body() const noexcept { return body_; }
  std::span<const Shape> shapes() const noexcept { return shapes_; }
  int rays() const noexcept { return rays_; }

private:
  float bone_clearance(int bone, Vec p) const noexcept;
  // Distance to what lies under a skin vertex; fat fills the grooves between muscles.
  float under(const Skin&, int vertex, Vec p, float fill) const noexcept;
  float radius_at(const Shape&, int section, Vec p, float& along) const noexcept;
  Body body_;
  std::vector<Pose> bone_poses_;
  std::vector<Shape> shapes_;
  struct Rest { float length{}, volume{}; std::vector<float> area, radius; };
  std::vector<Rest> rest_;                       // kRestSections x kRestRays once packed
  std::vector<float> wall_;                      // outer limit while packing
  int rays_{};
  float bone_grow_{};
};

// The first table: human hip, thigh, knee and calf. Takes the bones it needs out of a whole skeleton.
Body left_leg(std::span<const Bone> skeleton);
}  // namespace rengine::lsg::living
