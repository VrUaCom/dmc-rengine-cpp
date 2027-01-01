#pragma once
#include "rengine/lsg/bone_role.hpp"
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
#include <functional>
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
  std::string name;                             // only to be read by people
  Role role;                                    // what it is
  int joint{};                                 // index into the poses
  Vec middle{};
  std::array<Vec, 3> axes{};                   // of the box
  Vec corner{};
  float cell{}, band{}, step{};
  float scanned_volume{};                      // of the scan the formula was fitted to
  std::array<int, 3> size{};
  std::vector<std::int8_t> numbers;
  bool thin{false};                            // skin is only a film here, as on fingers and face: it follows the joints alone
  bool deep{false};                            // lies where it is written: not moved to fit the skin, and never presses on it
  // p in the rest pose. Negative inside. outward receives the direction away from the surface.
  float distance(Vec p, Vec* outward = nullptr) const noexcept;
};
const Bone* find_bone(std::span<const Bone>, Role) noexcept;       // nullptr when there is none
const Bone& need_bone(std::span<const Bone>, Role);                // throws std::invalid_argument, naming the bone
// Throws when a left half with the middle lacks a bone that the plan has, or has one too many.
void check_plan(const Plan&, std::span<const Bone> half);
std::vector<Bone> read_bones(std::span<const std::uint8_t> file);  // throws std::invalid_argument
float bone_volume(const Bone&) noexcept;
// The muscles between the ribs: a closed wall in three pieces, each with the number of the rib it goes with as its joint.
std::vector<Bone> rib_cage(std::span<const Bone> skeleton);

struct Point { int joint; Vec rest; };          // moves rigidly with a joint
struct Muscle {
  std::string name;
  float volume;                                 // mm3; sets the share of space when packed
  std::vector<Point> path;                      // origin, guides, insertion
  float tendon_start, tendon_end;               // share of the length without a belly
  const char* group{""};                        // muscles that one gene can change together
  int fan{0};                                   // neighbours in the table with the same number (not 0) are one wide sheet
  bool heads{false};                            // of such a sheet: its parts show under the skin, as the heads of the deltoid
  bool thin{false};                             // see Bone::thin
  bool inner{false};                            // inside the chest, as the diaphragm: the wall of the ribs does not push it out
  bool rides{false};                            // so small that it only follows its two bones, and never pushes back
  float slack{1e9f};                            // mm that packing may shift a guide to give the muscle room; 0 in mouth and throat; below 0 nothing moves it, as around the eye
  float cover{1};                               // the fat over it, as a share of the whole body's: thin on hand and forearm, thick on the hip
  bool cord{false};                             // a ligament: stays as thick as the table says, and never tightens or swells
  float scalp{0};                               // over 0: a flat sheet of scalp or face, this far up from the bone (0) to the skin (1)
  int row{0};                                   // bellies in the table with the same number (not 0) follow each other: the bands of tendon between
                                                // them slide, so that all take the same share when the whole row shortens
  float flat{0};                                // over 0: a sheet of the wall of the belly, never thicker than this at rest, mm
  Vec dome{};                                   // of a sheet that is a vault and not a wall, as the diaphragm: the middle of its foot
  bool outer{false};                            // the outermost layer: lies right under the fat, over everything deep
};

// Two joints that turn against each other. A guide of a muscle inside the reach takes a share of the angle,
// so a muscle bends around the joint in an arc, with its distance to the joint kept, and never in a zigzag.
struct Hinge { int above, below; Vec centre, along; float reach; };  // along: from above to below, unit
// A place where the skin needs more triangles: edges no longer than `edge` at the centre, twice that at the rim.
struct Fine { Vec centre; float radius, edge; };
// Soft tissue that no muscle carries, such as a breast: how deep it is and how fast a shear wave runs in it.
struct Soft { Vec centre; float radius, depth, speed; };       // mm, mm, mm, m/s; depth fades to 0 at the radius
// One hinge in one pose. The turn is shared out by the angle around the joint, not by height: skin and muscle
// inside the bend are pressed together in an arc and never pass through each other.
class Turn {
public:
  Turn(const Hinge& hinge, const Pose& above, const Pose& below);
  float share(Vec rest) const noexcept;                         // 0 stays with the joint above, 1 goes with the one below
  Vec place(const Pose& above, Vec rest, float share) const noexcept;

private:
  Hinge hinge_;
  Vec axis_{}, down_{}, toward_{}, shift_{};                    // in the frame of the joint above
  float angle_{}, from_{}, to_{}, level_{};
};

// Where fat gathers. Fat does not grow evenly: the belly, hips and thighs take most, shins and hands almost none.
// The layer over a vertex grows as (whole fat) to the power `share`; 1 where no depot is near.
struct Depot { Vec centre; float radius, share; };
// A place where the skin stays smooth: fat and skin cover the muscles there whatever the tension, as in the groin.
struct Calm { Vec centre; float radius, amount; };
// How the fascia holds the muscles together (src/muscle_fascia.cpp). Shares of a fault that one round takes back.
struct Fascia {
  float taut{.4f};                              // a muscle bent more than at rest straightens
  float slack{.006f};                           // 1/mm: bend that is always allowed, a circle of 170 mm
  float sheet{.5f};                             // bundles of a wide muscle stay side by side
  float tie{.2f};                               // neighbours stay on each other
};
// Fascia that is thick along a line, as the band on the outside of the thigh. In mm at rest.
struct Sheet { const char* name; Vec from, to; float radius, thickness; };
// Joints of the left side at rest, and a few places of the shoulder girdle. They move when bones change.
struct Places {
  Vec hip{103, 907, -92}, knee{145, 511, -59}, shoulder{164, 1390, -88}, elbow{332, 1206, -85};
  Vec collar{16, 1402, -34}, tip{164, 1432, -92};  // the two ends of the collar bone
  Vec corner{112, 1250, -150}, chest{0, 1250, -62};  // the lower corner of the blade, and the axis of the chest behind it
  Vec eye{31, 1634, 32}, nose{0, 1599, 54}, mouth{0, 1569, 46}, chin{0, 1536, 34};  // on the skin: the middle of the lids, the tip, the line of the lips, the front of the chin
};
struct Body { std::vector<Bone> bones; std::vector<Muscle> muscles; std::vector<Fine> fine; std::vector<Hinge> hinges; std::vector<Soft> soft; std::vector<Calm> calm;
  std::vector<Depot> depots;
  std::vector<Sheet> sheets;
  Fascia fascia{};
  Places at{};
};

// Something hard the body rests on: a box with rounded edges in the current pose. A seat, a wall, a floor.
struct Solid {
  Vec centre;
  Vec half;                                     // half sizes
  std::array<Vec, 3> axes{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  float round{8};
  float distance(Vec p, Vec* outward = nullptr) const noexcept;
};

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
  static constexpr int kMaxMuscles = 768;       // that a vertex can remember as its own
  std::vector<std::int16_t> near;               // vertices x kNear: muscles, then bones; -1 for none
  std::vector<float> fat;                       // thickness of the fat at rest
  std::vector<float> fill;                      // how widely fat rounds the grooves under it at rest
  std::vector<float> even;                      // the same, evened out over the neighbourhood
  std::vector<float> hold;                      // 0 outside the region, 1 inside
  std::vector<char> blunt;                      // 1 on hands and feet: they press other flesh in, and do not yield themselves
  std::vector<int> first, edges;                // neighbours of each vertex
  std::vector<float> where;                     // vertices x kNear: place along that muscle, 0..1
  std::vector<std::array<std::uint64_t, kMaxMuscles / 64>> kin;  // muscles that lie within reach at rest and may slide under it
  std::vector<float> wide;                      // 1 over the bundles of one wide muscle: its sheath spans them
  std::vector<float> calm;                      // 1 where no relief may show
  std::vector<float> cleft;                     // 1 where skin faces skin across a narrow gap
  std::vector<float> sheet;                     // thickness of the deep fascia here, mm
  std::vector<float> meat;                      // thickness of the muscle below
  struct Flesh { std::int16_t muscle; float thick; };   // what lies between a vertex and the bone below it, mm
  std::vector<int> flesh_first; std::vector<Flesh> flesh;
  std::vector<float> round;                     // radius of the body here, as flesh around its bone: great on the trunk
  std::vector<float> depth, speed;              // of the soft tissue without a muscle
  std::vector<float> broad;                     // the fat over a vertex, evened out over a hand: how what is gained is spread
  std::vector<float> gain;                      // 0..1, how much of the gained fat a vertex takes: none beside a breast, which keeps its form
  std::vector<float> depot;                     // how strongly the fat here follows the fat of the whole body
  std::vector<float> length;                    // of each edge at rest
  struct Stud { int bone, vertex; Vec rest; float deep; };   // a point of a bone close under the skin, and the skin over it (-1: deep inside)
  std::vector<Stud> studs;
  std::vector<int> fan_first, fan;              // triangles around each vertex
  std::vector<float> rest, normal;              // the skin it was made for
  std::vector<int> triangles, inner;            // all, and those inside the region
};

// The deep fascia: one film around all muscles, right under the fat. It lies on the bellies, spans the grooves between
// them and has one point under every vertex of the skin, so it shares the triangles of the skin.
// Tissue is viscous: a fold opens and closes within some hundredths of a second, it never jumps. Contact decides anew in
// every frame, so without this skin on the edge of a contact would flicker. One Flow belongs to one body in motion.
class Flow {
public:
  // At the start of a frame, with the skin as the joints alone put it: what was remembered rides along with the bones.
  void start(std::span<const float> joint_skin, float dt);           // dt <= 0 begins anew, as after a cut
  // Movement that is meant, as the shaking of Inertia: the skin before and after it.
  void ride(std::span<const float> before, std::span<const float> after);
  void step(std::span<float> skin);                                  // Solver::enclose calls it
  float settle{.04f};                                                // s, to take a new shape for two thirds
  float fastest{600};                                                // mm/s of change of shape

private:
  std::vector<float> body_, last_;
  float dt_{};
  bool known_{};
};

// What joins the bundles of one wide muscle: a closed band between two neighbours, nine points across each face.
struct Join { int first, second; std::vector<float> points; std::vector<int> triangles; };
struct Envelope { std::vector<float> points, thickness; };

// How the soft layers answer when the body moves. All 1 as usual.
struct Tissue {
  float fat{1};                                 // softness of fat
  float side{1};                                // how easily it goes along the skin, on top of what its thickness gives
  float muscle{1}, skin{1};                     // stiffness
  float damping{1};
  float breast{1}, buttock{1};                  // firmness
};
struct Genes {
  float muscle{1}, fat{1};
  float definition{0};                          // 0: fat hides the relief as at rest; 1: an even layer that shows it
  std::span<const float> muscles{}, fats{};     // per muscle: its size, and the fat over it; empty for 1
  float bone{0};                                // mm added to every bone
  float tight{1};                               // how strongly the skin is drawn: 0 lies loose, 1 is usual, 2 spans the hollows
  Tissue tissue{};
};

// Triangles of a skin, asked from the inside: how far a flat section can grow before it meets them.
class Shell {
public:
  Shell(std::span<const float> skin, std::span<const int> triangles);
  std::vector<int> close(Vec low, Vec high) const;                  // triangles whose box meets this one
  // For every ray around the centre the distance to the skin, and whether it leaves (1) or enters (-1) the body there.
  void look(const std::vector<int>& close, const Section&, float reach, std::span<float> limit, std::span<int> facing) const;
  // Exact for a closed skin, folds that overlap included: counts how often the skin goes around the point.
  bool inside(Vec) const;
  // Moves a centre that stands outside back in. False when it was inside.
  static bool enter(Section&, std::span<const float> limit, std::span<const int> facing);

private:
  std::span<const float> x_;
  std::span<const int> tri_;
  std::vector<float> box_;
  Vec low_{};                                     // columns along x, for inside()
  int wide_{}, deep_{};
  std::vector<int> column_, listed_;
};

// Skin after Solver::fold(). Muscles then find their place inside it: what a fold takes away flows elsewhere.
struct Within { const Skin* skin{}; std::span<const float> now{}; bool path{}; };   // path: only how the muscles run between the bones

// What moves within the joints, as breathing does: a movement of every bone in the rest pose, and a way for every point of
// every path. Empty when nothing does.
struct Give { std::vector<Pose> bones; std::vector<std::vector<Vec>> points; };

// One muscle as it was packed: its guides at rest, its length, and 24 x 24 radii in steps of 2 um. Kept, it saves the packing.
struct Packed { static constexpr float kStep = .002f; std::vector<Vec> path; float length{}; std::vector<float> radius; };

class Solver {
public:
  // Runs work(0..count-1) in any order; an engine can pass its own job system. The result does not depend on it.
  using Each = std::function<void(int count, const std::function<void(int)>& work)>;
  explicit Solver(Body body);
  void run_on(Each each) { each_ = std::move(each); }
  // tension, per muscle: 0 is loose, .5 is at ease (also when empty), 1 is hard.
  // solids press the muscles flat; they widen to the sides and keep their volume.
  void solve(std::span<const Pose> poses, Level level, Genes genes = {}, std::span<const float> tension = {}, std::span<const Solid> solids = {}, Within within = {});
  // Stays until it is called again.
  void move(Give give);
  // Packs the resting muscles: each grows to its neighbours, the bones and the fat under the skin.
  // The packed shape and volume become the rest state. fat is the thickness of the layer in mm.
  void pack(std::span<const Pose> rest, std::span<const float> skin, std::span<const int> triangles, float fat);
  // What pack() found, and the short way back to it for the same body and skin. Empty before pack().
  std::vector<Packed> packed() const;
  void unpack(std::span<const Packed> packed, std::span<const Pose> rest, std::span<const float> skin, std::span<const int> triangles, float fat);
  // Depth of a point outside (positive) or inside the solved muscles and bones.
  float distance(Vec p) const noexcept;
  // hint: section to start from, updated; saves the search along the whole muscle.
  float muscle_distance(int muscle, Vec p, Vec* middle = nullptr, int* hint = nullptr) const noexcept;
  float bone_distance(int bone, Vec p, Vec* outward = nullptr) const noexcept;
  // Stands in the open hollow of the mouth or the eye, as the tongue: there the skin is not a wall around it.
  bool in_hollow(std::size_t muscle) const noexcept { return muscle < hollow_.size() && hollow_[muscle] != 0; }

  // Call after solving the rest pose. Triangles give the neighbours.
  // The surface between the bundles of the wide muscles, to be drawn together with them; it goes around bone.
  // With a finished skin nothing of it comes through that skin.
  std::vector<Join> joins(std::span<const float> skin = {}, std::span<const int> triangles = {}) const;
  // The deep fascia under a finished skin; the pose must be solved.
  Envelope envelope(const Skin& skin, std::span<const float> x) const;
  Skin bind(std::span<const float> skin, std::span<const int> triangles, float reach = 45) const;
  // Stretches already posed skin over the muscles, with the layer of fat between them. A loose muscle
  // hides under the fat, a hard one shows.
  // Larger muscles need a larger room: the skin steps back before they look for their place inside it.
  void make_room(const Skin&, std::span<float> skin, const Genes&) const;
  void cover(const Skin&, std::span<float> skin, std::span<const float> normals, Genes genes = {}) const;

  // Skin is a stretched sheet that slides over the fascia. Where a bend stretches it, it draws skin from around,
  // lies closer on what is convex and spans what is hollow. Call after cover().
  void tighten(const Skin&, std::span<float> skin, const Genes& genes = {}) const;
  // The last word: nothing leaves the skin. Skin gives way to bone; a muscle gives way to skin that a fold holds.
  // Call after contact(). Without it a muscle may show through in a deep fold.
  // With a flow the skin takes its new shape as thick tissue does, and the muscles are then held inside that skin.
  void enclose(const Skin&, std::span<float> skin, Flow* flow = nullptr);

  // Fat as a share of body mass, 0..1, and the value of Genes::fat that gives it.
  float fat_share(const Skin&, const Genes& genes = {}) const;
  float fat_for(const Skin&, float share, Genes genes = {}) const;
  // How far muscles have slid along each other since rest, for every pair that touches.
  struct Slide { int a, b; float mm; };
  std::vector<Slide> slides() const;

  // First step after the joints, before solve(): closes the folds of the bare posed skin. Tissue is not lost there,
  // it comes out around the fold.
  int fold(const Skin&, std::span<float> skin, Level level = Level::full) const;
  // Skin meets skin in the folds, both sides halfway, and lies flat on the solids; what was pressed
  // out swells around them. Returns how many vertices touched.
  int contact(const Skin&, std::span<float> skin) const;
  // A bent knee or elbow draws the tendons beside it like the string of a bow, away from the joint. They are harder than the skin over
  // them: it is lifted, and stands between them like a tent. Before solve(), on the bare paths, and once more after tighten().
  void string(const Skin&, std::span<float> skin, std::span<const Pose> poses) const;
  // Fascia is drawn over the outer side of the hip and both sides of the knee: when the joint is bent far, the skin there does not sink in or crumple.
  void span(const Skin&, std::span<float> skin, std::span<const Pose> poses) const;
  float tension_at(const Skin&, int vertex) const noexcept;

  const Body& body() const noexcept { return body_; }
  std::span<const Shape> shapes() const noexcept { return shapes_; }
  std::span<const Pose> bone_poses() const noexcept { return bone_poses_; }   // after solve(), what moves within the joints included
  int rays() const noexcept { return rays_; }

private:
  float bone_clearance(int bone, Vec p) const noexcept;
  // What a vertex remembers between rounds: which neighbours matter and where on them it stands.
  struct Memory { std::array<std::int8_t, Skin::kNear + 2> section{}; std::array<bool, Skin::kNear + 2> skip{}; std::array<std::int16_t, 2> guest{-1, -1}; bool known{}; };
  // Distance to what lies under a skin vertex; fat fills the grooves between muscles.
  float under(const Skin&, int vertex, Vec p, float fill, Memory&) const noexcept;
  void each(int count, const std::function<void(int)>& work) const;
  float radius_at(const Shape&, int section, Vec p, float& along) const noexcept;
  Body body_;
  std::vector<Pose> bone_poses_;
  Give give_;
  std::vector<Shape> shapes_;
  struct Rest { float length{}, volume{}; std::vector<float> area, radius; };
  static void weigh(Rest&);
  void settle(std::span<const Pose> rest, std::span<const float> skin, std::span<const int> triangles);
  std::vector<Rest> rest_;                       // kRestSections x kRestRays once packed
  std::vector<float> wall_;                      // outer limit while packing
  struct Touch { int a, b; float s, u, gap; };   // section s of a (0..1) lies on place u of b at rest, that far from its path
  struct Web { std::vector<float> bend; std::array<std::vector<float>, 2> gap; };   // per section: curvature, way to the bundles beside
  std::vector<Web> web_;
  void weave();
  void fascia(std::vector<std::array<Vec, 24>>& push, int level) const;
  std::vector<Touch> touches_;
  std::vector<char> hollow_;
  std::vector<Shape> still_;                     // muscles that never change, such as those of the head, in the frame of their joint
  void ride(std::size_t m, std::span<const Pose> poses, int sections, int rays, Shape& out) const;
  bool still(std::size_t m) const noexcept { return m < still_.size() && !still_[m].sections.empty(); }
  int close_folds(const Skin&, std::span<float> skin, bool fine, std::vector<char>& touched, std::span<const float> stiff = {}) const;
  void attach(Skin&) const;                      // what the layers of the skin need, once
  void fit(std::span<const float> skin, std::span<const int> triangles);
  int rays_{};
  float bone_grow_{}, fat_{};
  std::vector<float> tension_;
  std::vector<Solid> solids_;
  Each each_;
};

// Inertia of soft tissue: fat, loose muscles and breasts lag behind the bones and shake. Every vertex is a
// damped oscillator with an exact step, so any frame time is stable. Its frequency is that of a shear wave
// through the layers below: thick and soft is slow, a hard muscle barely moves. This is the only part with
// a memory of the previous frames.
class Inertia {
public:
  // skin: stretched, before contact(); changed in place. dt in seconds. Call reset() after a teleport.
  void step(const Solver&, const Skin&, std::span<float> skin, float dt, const Genes& genes = {});
  void reset() noexcept { ready_ = 0; }
  std::span<const Vec> offsets() const noexcept { return offset_; }

private:
  std::vector<Vec> place_, speed_, offset_, rate_, next_;
  int ready_{};
};
// How much longer (or shorter, below 0) the skin around each vertex is than at rest.
std::vector<float> skin_strain(const Skin&, std::span<const float> skin);
float fat_layer(const Skin&, int vertex, float rest, float fat) noexcept;
std::vector<float> skin_normals(std::span<const float> skin, std::span<const int> triangles);

// The first table: human hip, thigh, knee and calf. Takes the bones it needs out of a whole skeleton.
Body left_leg(std::span<const Bone> skeleton);
// The whole body: legs, trunk, shoulders, arms and neck. Joints are numbered as the rig of asg/motion.js does,
// kneecaps, shoulder blades and collar bones follow after them.
constexpr int kRigJoints = 70, kKneecapLeft = 70, kKneecapRight = 71, kBladeLeft = 72, kBladeRight = 73, kCollarLeft = 74, kCollarRight = 75, kBodyJoints = 76;
// Adds to the joints of the rig the bones that no rig moves: the kneecap hangs on the shin and glides over the thigh, the
// shoulder blade glides over the ribs with a third of the lift of the arm, the collar bone follows it from the breastbone.
std::vector<Pose> whole_body_poses(std::span<const Pose> rig, const Places& at = {});
Body whole_body(std::span<const Bone> skeleton);
}  // namespace rengine::lsg::living
