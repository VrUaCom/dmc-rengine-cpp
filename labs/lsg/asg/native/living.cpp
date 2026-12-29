// The living body for the browser: what asg/engine.js calls. All numbers go through the memory; a pointer stays good until the next call.
#include "rengine/lsg/bone_shape.hpp"
#include "rengine/lsg/living.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

using namespace rengine::lsg;
using namespace rengine::lsg::living;
namespace {
std::shared_ptr<const Stock> stock;
std::unique_ptr<Living> body;
std::vector<Grip> held;                                              // which bones the muscles hold on to: of the table, for whoever grows from it
std::unique_ptr<dna::Genome> genome;
std::vector<std::uint8_t> bytes;
std::string text;
std::vector<float> points, places;
Surface surface;
Frame frame;
int sections{}, rays{};
std::span<const std::uint8_t> seen(const std::uint8_t* p, int n) { return {p, static_cast<std::size_t>(n)}; }
}  // namespace

#define ENTRY(name) __attribute__((export_name(#name)))
extern "C" {
ENTRY(take) void* take(int n) { return std::malloc(static_cast<std::size_t>(n)); }
ENTRY(give) void give(void* p) { std::free(p); }
ENTRY(load) void load(const char* scan, int n, const std::uint8_t* bones, int m, const std::uint8_t* weights, int k) {
  stock = std::make_shared<const Stock>(read_scan({scan, static_cast<std::size_t>(n)}, seen(bones, m), seen(weights, k)));
  genome = std::make_unique<dna::Genome>(stock->species());
  held = grips(stock->usual());
}
// From here on the other body of the same plan: see Stock.
ENTRY(cast) void cast(const std::uint8_t* mould, int n, const char* other, int m, float fat) {
  stock = std::make_shared<const Stock>(*stock, Mould(seen(mould, n)), std::string_view(other, static_cast<std::size_t>(m)), fat);
  body.reset(); genome = std::make_unique<dna::Genome>(stock->species());
}
ENTRY(wake_up) void wake_up(const std::uint8_t* saved, int n) { body = std::make_unique<Living>(wake(stock, seen(saved, n))); *genome = body->genome(); }
ENTRY(be_born) void be_born() { body = std::make_unique<Living>(grow(stock, *genome)); }
ENTRY(keep) const std::uint8_t* keep() { bytes = body->save(); return bytes.data(); }
ENTRY(kept) int kept() { return static_cast<int>(bytes.size()); }

// Genes: begin with the usual ones, set some, then change the body. quick: only those that need no packing.
ENTRY(usual) void usual() { *genome = dna::Genome(stock->species()); }
ENTRY(gene) int gene(int id, float value) { return genome->set(static_cast<dna::GeneId>(id), value); }
// The genes by name, in the order of their numbers: number, name, least, most.
ENTRY(gene_names) const char* gene_names() {
  text.clear();
  for (const auto& g : dna::genes()) if (const auto* r = stock->species().range(g.id)) text += std::to_string(static_cast<int>(g.id)) + '|' + std::string(g.name) + '|' + std::to_string(r->low) + '|' + std::to_string(r->high) + '\n';
  return text.c_str();
}
ENTRY(change) int change(int quick) {
  dna::Genome to = quick ? body->genome() : *genome;
  if (quick) for (const auto& g : dna::genes()) if (g.cost == dna::Cost::frame) for (const auto side : {dna::Side::left, dna::Side::right})
    if (side == dna::Side::left || g.paired) to.set(g.id, genome->get(g.id, side), g.paired ? side : dna::Side::both);
  return static_cast<int>(body->change(to));
}
// Whether change(0) is a matter of a moment.
ENTRY(swift) int swift() { return body->swift(*genome); }
ENTRY(differs) int differs() { return !(body->genome() == *genome); }

// Muscles, a line each: name, group, volume in mm3, 1 for a ligament, the bones of both ends. Then the bones: name and joint.
ENTRY(names) const char* names() {
  const auto& b = body->body();
  std::vector<std::array<int, 2>> ends(b.muscles.size(), {-1, -1});
  for (const auto& g : held) ends[static_cast<std::size_t>(g.muscle)][g.end ? 1 : 0] = g.bone;
  text.clear();
  const auto bone = [&](int i) { return i < 0 ? std::string() : b.bones[static_cast<std::size_t>(i)].name; };
  for (std::size_t m = 0; m < b.muscles.size(); ++m) {
    const auto& a = b.muscles[m];
    text += a.name + '|' + a.group + '|' + (a.cord ? '1' : '0') + '|' + bone(ends[m][0]) + '|' + bone(ends[m][1]) + '\n';
  }
  text += '\n';
  for (const auto& a : b.bones) text += a.name + '|' + std::to_string(a.joint) + '\n';
  return text.c_str();
}

// pose: 12 numbers for each joint of the rig, three rows and a way; none for the resting pose. tension: .5 is at ease.
ENTRY(show) int show(const float* pose, float depth, float effort, float tension, int level, int skin) {
  std::vector<Pose> joints;
  if (pose) for (int j = 0; j < kRigJoints; ++j, pose += 12)
    joints.push_back({{Vec{pose[0], pose[1], pose[2]}, Vec{pose[4], pose[5], pose[6]}, Vec{pose[8], pose[9], pose[10]}}, Vec{pose[3], pose[7], pose[11]}});
  const std::vector<float> pull(tension == .5f ? 0 : body->body().muscles.size(), tension);
  Motion motion{.joints = joints, .tension = pull, .level = static_cast<Level>(level), .skin = skin != 0};
  if (depth > 0 || effort > 0) motion.breath = Breathing{depth, effort};
  frame = body->frame(motion);
  // Each muscle: its sections with their rays, then the middle of the first and of the last.
  points.clear();
  rays = body->solver().rays(); sections = 0;
  for (const auto& m : frame.muscles) {
    sections = static_cast<int>(m.sections.size());
    const auto put = [&](Vec v) { points.insert(points.end(), {v.x, v.y, v.z}); };
    for (int i = 0; i < sections; ++i) for (int j = 0; j < rays; ++j) {
      const auto& s = m.sections[static_cast<std::size_t>(i)];
      const float a = 6.2831853f * static_cast<float>(j) / static_cast<float>(rays), r = m.radius[static_cast<std::size_t>(i * rays + j)], u = r * std::cos(a), v = r * std::sin(a);
      put({s.centre.x + s.side.x * u + s.up.x * v, s.centre.y + s.side.y * u + s.up.y * v, s.centre.z + s.side.z * u + s.up.z * v});
    }
    put(m.sections.front().centre); put(m.sections.back().centre);
  }
  places.clear();
  for (const auto& p : frame.bones) for (std::size_t r = 0; r < 3; ++r)
    places.insert(places.end(), {p.row[r].x, p.row[r].y, p.row[r].z, r == 0 ? p.move.x : r == 1 ? p.move.y : p.move.z});
  return static_cast<int>(points.size() / 3);
}
ENTRY(section_count) int section_count() { return sections; }
ENTRY(ray_count) int ray_count() { return rays; }
ENTRY(muscle_points) const float* muscle_points() { return points.data(); }
ENTRY(bone_places) const float* bone_places() { return places.data(); }
ENTRY(bone_count) int bone_count() { return static_cast<int>(frame.bones.size()); }
ENTRY(skin_points) const float* skin_points() { return frame.skin.data(); }
ENTRY(skin_numbers) int skin_numbers() { return static_cast<int>(frame.skin.size()); }
ENTRY(rest_skin) const float* rest_skin() { return body->skin().data(); }       // the points of the scan come first
// The skin: points of the scan, then those between two earlier ones.
ENTRY(all_points) int all_points() { return static_cast<int>(stock->scan().skin.size() / 3); }
ENTRY(all_faces) const int* all_faces() { return stock->scan().triangles.data(); }
ENTRY(face_numbers) int face_numbers() { return static_cast<int>(stock->scan().triangles.size()); }
ENTRY(parents) const int* parents() { return stock->finer().parents.front().data(); }
ENTRY(meat) const float* meat() { return body->link().meat.data(); }           // mm of muscle under each vertex of the skin
ENTRY(muscle_length) float muscle_length(int m) { return frame.muscles[static_cast<std::size_t>(m)].length; }
ENTRY(muscle_volume) float muscle_volume(int m) { return frame.muscles[static_cast<std::size_t>(m)].volume; }

ENTRY(bone_mesh) int bone_mesh(int i, float edge) {
  const auto& b = body->body().bones[static_cast<std::size_t>(i)];
  surface = bone_surface(b, std::min(edge, 1.3f * b.cell));
  return static_cast<int>(surface.points.size());
}
ENTRY(mesh_points) const float* mesh_points() { return surface.points.data(); }
ENTRY(mesh_faces) const int* mesh_faces() { return surface.triangles.data(); }
ENTRY(mesh_indices) int mesh_indices() { return static_cast<int>(surface.triangles.size()); }
}
