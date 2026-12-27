#include "rengine/lsg/bone_shape.hpp"
#include "rengine/lsg/joint_skin.hpp"
#include "real_poses.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

// The thigh bone as a shape: longer, shorter, thicker. Muscles must stay on it, and the whole body must still hold.
using namespace rengine::lsg::living;
namespace {
template <class T> std::vector<T> numbers(const std::string& json, const char* key) {
  std::vector<T> out;
  auto at = json.find('[', json.find(std::string("\"") + key + "\":")) + 1;
  while (json[at - 1] != ']') {
    char* end = nullptr;
    out.push_back(static_cast<T>(std::strtod(json.c_str() + at, &end)));
    at = static_cast<std::size_t>(end - json.c_str()) + 1;
  }
  return out;
}
std::vector<char> file(const char* name) { std::ifstream in(name, std::ios::binary); return {std::istreambuf_iterator<char>(in), {}}; }
float apart(Vec a, Vec b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }
const Bone& named(const Body& body, const char* name) { for (const auto& b : body.bones) if (b.name == name) return b; std::abort(); }
int outside(const Solver& body, const std::vector<float>& x, const std::vector<int>& tri) {
  const Shell skin(x, tri);
  int out = 0;
  for (std::size_t m = 0; m < body.shapes().size(); ++m) for (const auto& s : body.shapes()[m].sections) if (!body.in_hollow(m) && !skin.inside(s.centre)) ++out;
  return out;
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 4) return 2;
  const auto text = file(argv[1]), bones = file(argv[2]), weights = file(argv[3]);
  const Body usual = whole_body(read_bones({reinterpret_cast<const std::uint8_t*>(bones.data()), bones.size()}));
  const Bone& femur = named(usual, "femL");
  const auto held = grips(usual);
  assert(held.size() == 2 * usual.muscles.size());

  for (const BoneGene gene : {BoneGene{}, BoneGene{1.15f, 1, 1}, BoneGene{.85f, 1, 1}, BoneGene{1, 1.4f, 1}, BoneGene{1.1f, .8f, 1.15f}}) {
    const LongBone bone(femur, gene);
    for (float y = 940; y > 440; y -= 10) for (const float x : {60.f, 110.f, 150.f, 210.f}) for (const float z : {-160.f, -90.f, -50.f, 30.f})
      assert(apart(bone.undo(bone.apply({x, y, z})), {x, y, z}) < .01f);
    const Bone now = bone.changed(femur);
    assert(std::abs(LongBone(now).length() - LongBone(femur).length() * gene.length) < 3);
    float most = 0, sum = 0; int count = 0;
    for (const auto& g : held) {
      if (usual.bones[static_cast<std::size_t>(g.bone)].name != "femL" || g.above > femur.band) continue;
      const float off = std::abs(std::abs(now.distance(bone.apply(g.rest))) - g.above);
      most = std::max(most, off); sum += off; ++count;
    }
    std::printf("length %.2f shaft %.2f knee %.2f: %.0f cm3, %d ends of muscles move off the bone by %.2f mm, at most %.2f\n", static_cast<double>(gene.length), static_cast<double>(gene.shaft),
                static_cast<double>(gene.knee), static_cast<double>(bone_volume(now) / 1000), count, static_cast<double>(sum / static_cast<float>(count)), static_cast<double>(most));
    assert(count > 20 && sum < .6f * static_cast<float>(count) && most < 3);
  }

  // The bone in short against the scan.
  const LongBone brief(femur);
  double whole = 0, common = 0, both = 0;
  for (float x = 60; x < 215; x += 3) for (float y = 470; y < 960; y += 3) for (float z = -130; z < 20; z += 3) {
    const bool a = femur.distance({x, y, z}) < 0, b = brief.brief({x, y, z}) < 0;
    whole += a; common += a && b; both += a || b;
  }
  std::printf("short formula: %d numbers for %zu, %.1f%% of the bone is common to both\n", LongBone::kNumbers, femur.numbers.size(), 100 * common / both);
  assert(common > .85 * both);

  // The whole body on longer and thicker thigh bones, standing and in a lunge.
  const std::string json(text.begin(), text.end());
  const auto skin = numbers<float>(json, "v");
  const auto tri = numbers<int>(json, "tri");
  const std::size_t n = skin.size() / 3;
  assert(weights.size() == 4 + 8 * n);
  const auto* w = reinterpret_cast<const std::uint8_t*>(weights.data()) + 4;
  const std::vector<std::uint8_t> index(w, w + 4 * n);
  std::vector<float> share(4 * n);
  for (std::size_t i = 0; i < share.size(); ++i) share[i] = static_cast<float>(w[4 * n + i]) / 255;
  for (const BoneGene gene : {BoneGene{1.12f, 1.15f, 1.05f}, BoneGene{.88f, 1, 1}, BoneGene{1, 1.5f, 1.1f}}) {
    const LongBone thigh(femur, gene);
    Solver body(reshaped(usual, thigh));
    const auto rest = reshaped(skin, thigh);
    const auto joints = whole_body_skin(rest, tri, index, share, thigh.apply({145, 511, -59}));
    body.pack(std::vector<Pose>(kBodyJoints), rest, tri, 12);
    // Away from the thighs nothing may change its place.
    for (const auto& m : body.body().muscles) for (const auto& p : m.path) if (p.joint == 0) for (const auto& u : usual.muscles) if (u.name == m.name) {
      float near = 1e9f;
      for (const auto& q : u.path) near = std::min(near, apart(q.rest, p.rest));
      assert(near < 45);
    }
    const auto link = body.bind(rest, tri);
    for (const bool lunge : {false, true}) {
      auto poses = whole_body_poses(lunge ? real::stand(real::acts().back()) : std::vector<Pose>(kRigJoints));
      if (lunge) repose(poses, thigh);
      std::vector<float> x(rest.size());
      joints.pose(poses, x);
      body.fold(link, x);
      const auto normals = skin_normals(x, tri);
      body.solve(poses, Level::full, {}, {}, {}, {&link, x});
      body.cover(link, x, normals); body.tighten(link, x); body.contact(link, x); body.enclose(link, x);
      for (const float v : x) assert(std::isfinite(v) && std::abs(v) < 4000);
      float now = 0, target = 0;
      for (const auto& a : body.shapes()) { now += a.volume; target += a.target; }
      const int out = outside(body, x, tri);
      std::printf("thigh %.2f long, %.2f thick, %s: muscles %.0f%%, outside the skin %d\n", static_cast<double>(gene.length), static_cast<double>(gene.shaft), lunge ? "lunge" : "standing", 100 * static_cast<double>(now / target), out);
      assert(out == 0 && now > .82f * target && now < 1.05f * target);
    }
  }
  std::puts("bone shape: muscles, skin and joints follow the thigh bone");
}
