#include "rengine/lsg/bone_shape.hpp"
#include "rengine/lsg/joint_skin.hpp"
#include "rengine/lsg/breath.hpp"
#include "real_poses.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <tuple>

// The bones of the limbs as shapes: longer, shorter, thicker. Muscles must stay on it, and the whole body must still hold.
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

  struct Try { const char *name, *beside; BoneGene gene; };
  for (const Try& t : {Try{"femL", nullptr, {}}, Try{"femL", nullptr, {1.15f, 1, 1}}, Try{"femL", nullptr, {.85f, 1, 1}}, Try{"femL", nullptr, {1, 1.4f, 1}}, Try{"femL", nullptr, {1.1f, .8f, 1.15f}},
                       Try{"tibL", "fibL", {1.15f, 1.3f, 1}}, Try{"tibL", "fibL", {.85f, .8f, 1}}, Try{"hL", nullptr, {1.15f, 1.3f, 1}}, Try{"hL", nullptr, {.85f, .8f, 1}},
                       Try{"ulL", "radL", {1.2f, 1.2f, 1}}, Try{"ulL", "radL", {.8f, .8f, 1}}}) {
    const Bone& main = named(usual, t.name);
    const Segment piece(main, t.beside ? &named(usual, t.beside) : nullptr, t.gene);
    const Vec m = main.middle;
    for (float y = -260; y <= 260; y += 20) for (const float x : {-90.f, -30.f, -8.f, 5.f, 40.f, 80.f}) for (const float w : {-90.f, -20.f, 6.f, 60.f})
      assert(apart(piece.undo(piece.apply({m.x + x, m.y + y, m.z + w})), {m.x + x, m.y + y, m.z + w}) < .02f);
    for (const char* name : {t.name, t.beside}) {
      if (!name) continue;
      const Bone& before = named(usual, name);
      const Bone now = piece.changed(before);
      const LongBone was(before);
      assert(std::abs(LongBone(now).length() - was.length() - LongBone(main).length() * (t.gene.length - 1)) < 4);
      float most = 0, sum = 0; int count = 0;
      for (const auto& g : held) {
        if (usual.bones[static_cast<std::size_t>(g.bone)].name != name || g.above > before.band) continue;
        const float off = std::abs(std::abs(now.distance(piece.apply(g.rest))) - g.above);
        most = std::max(most, off); sum += off; ++count;
      }
      std::printf("%s length %.2f shaft %.2f knee %.2f: %.0f cm3 to %.0f, %d ends of muscles move off the bone by %.2f mm, at most %.2f\n", name, static_cast<double>(t.gene.length), static_cast<double>(t.gene.shaft),
                  static_cast<double>(t.gene.knee), static_cast<double>(bone_volume(before) / 1000), static_cast<double>(bone_volume(now) / 1000), count, static_cast<double>(sum / static_cast<float>(count)), static_cast<double>(most));
      assert(count >= 6 && sum < .8f * static_cast<float>(count) && most < 4);
    }
  }

  // The trunk: the map goes there and back, muscles stay on ribs, spine and pelvis, and the bones keep their neighbours.
  for (const TrunkGenes& g : {TrunkGenes{}, TrunkGenes{1.3f, 1.3f, 1.3f, 1.3f, 1.3f, 1.3f}, TrunkGenes{.75f, .75f, .75f, .75f, .75f, .75f}, TrunkGenes{1.1f, .9f, 1.2f, .8f, 1.2f, 1.25f}}) {
    const Trunk trunk(g);
    for (float x = -200; x <= 200; x += 25) for (float y = 850; y <= 1650; y += 25) for (float w = -200; w <= 120; w += 20) {
      const Vec p{x, y, w}, q = trunk.apply(p), twin = trunk.apply({-x, y, w});
      assert(apart(trunk.undo(q), p) < .03f && apart({-twin.x, twin.y, twin.z}, q) < .01f);
      // Nothing turns over: height depends on height alone, the other two on themselves and on height, so each has to grow.
      assert(trunk.apply({x + 1, y, w}).x > q.x + .2f && trunk.apply({x, y + 1, w}).y > q.y + .2f && trunk.apply({x, y, w + 1}).z > q.z + .2f);
    }
    const Body now = Figure(usual, {{}, {}, {}, {}, g}).body();
    const auto moved = grips(now);
    float most = 0, sum = 0; int count = 0;
    for (std::size_t i = 0; i < held.size(); ++i) {
      const Bone& bone = usual.bones[static_cast<std::size_t>(held[i].bone)];
      if (held[i].above > 3 || (bone.joint != 0 && (bone.joint < 11 || (bone.joint > 34 && bone.joint < 72)))) continue;
      const Point& end = held[i].end ? now.muscles[static_cast<std::size_t>(held[i].muscle)].path.back() : now.muscles[static_cast<std::size_t>(held[i].muscle)].path.front();
      const float off = std::abs(std::abs(now.bones[static_cast<std::size_t>(held[i].bone)].distance(end.rest)) - held[i].above);
      most = std::max(most, off); sum += off; ++count;
    }
    const auto gap = [&](const Body& body, const char* a, const char* b) {   // from the middle of one bone to the surface of the other
      return named(body, b).distance(named(body, a).middle);
    };
    float drift = 0;
    for (const auto& [a, b] : {std::pair{"cost3L", "rib3L"}, {"cost3L", "stern"}, {"sp4", "sp5"}, {"sp10", "sp11"}, {"sp0", "sac"}, {"iliumL", "sac"}, {"sp20", "sp21"}})
      drift = std::max(drift, std::abs(gap(now, a, b) / std::max(4.f, gap(usual, a, b)) - 1));
    std::printf("trunk %.2f %.2f %.2f, chest %.2f x %.2f, hips %.2f: %d ends of muscles move off the bone by %.2f mm, at most %.2f; neighbours by %.0f%%\n", static_cast<double>(g.loin), static_cast<double>(g.chest), static_cast<double>(g.neck),
                static_cast<double>(g.wide), static_cast<double>(g.deep), static_cast<double>(g.hips), count, static_cast<double>(sum / static_cast<float>(count)), static_cast<double>(most), 100 * static_cast<double>(drift));
    assert(count > 60 && sum < .8f * static_cast<float>(count) && most < 4 && drift < .45f);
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

  // The whole body with other limbs, standing and in a lunge.
  const std::string json(text.begin(), text.end());
  const auto skin = numbers<float>(json, "v");
  const auto tri = numbers<int>(json, "tri");
  const std::size_t n = skin.size() / 3;
  assert(weights.size() == 4 + 8 * n);
  const auto* w = reinterpret_cast<const std::uint8_t*>(weights.data()) + 4;
  const std::vector<std::uint8_t> index(w, w + 4 * n);
  std::vector<float> share(4 * n);
  for (std::size_t i = 0; i < share.size(); ++i) share[i] = static_cast<float>(w[4 * n + i]) / 255;
  struct Build { const char* name; Limbs limbs; float fat{1}, tight{1}; };
  const std::array<Build, 9> builds{Build{"long and strong", {{1.12f, 1.15f, 1.05f}, {1.1f, 1.15f, 1}, {1.12f, 1.2f, 1}, {1.12f, 1.2f, 1}}}, Build{"short", {{.88f, 1, 1}, {.88f, 1, 1}, {.88f, 1, 1}, {.88f, 1, 1}}},
                          Build{"thick thigh bones", {{1, 1.5f, 1.1f}, {}, {}, {}}},
                          Build{"long trunk, wide chest", {{}, {}, {}, {}, {1.12f, 1.12f, 1.12f, 1.15f, 1.12f, 1.1f}}}, Build{"short trunk, wide hips", {{.95f, 1, 1}, {}, {1.05f, 1, 1}, {}, {.88f, .88f, .85f, .88f, .92f, 1.2f}}},
                          Build{"a big belly in loose skin", {{}, {}, {}, {}, {}, 1}, 2, 0}, Build{"taut skin", {{}, {}, {}, {}, {}, .3f}, .5f, 2},
    Build{"full forms", {{}, {}, {}, {}, {}, 0, {{2.2f, 1.2f, 1.2f, 10, -20, 15, 10, .5f, .6f, 0}, {1, 1.6f, 1.2f, 0, 20, 10, 0, .6f, .5f, 15}, {32, 30, 25, 25}}}},
    Build{"flat forms", {{}, {}, {}, {}, {}, 0, {{.1f, .6f, .8f, -10, 20, -15, -10, -1, 0, 0}, {1, .7f, .8f, 0, -20, -10, 0, -1, 0, -20}, {-8, -30, -30, -25}}}}};
  // A number after the three files runs one of them alone.
  const std::size_t only = argc > 4 ? static_cast<std::size_t>(std::atoi(argv[4])) : builds.size();
  for (std::size_t which = 0; which < builds.size(); ++which) {
    if (only < builds.size() && which != only) continue;
    const auto& [name, limbs, fat, tight] = builds[which];
    Genes genes; genes.fat = fat; genes.tight = tight;
    const Figure figure(usual, limbs);
    Solver body(figure.body());
    const auto rest = figure.skin(skin, index, share);
    const auto joints = whole_body_skin(rest, tri, index, share, figure.places(), skin);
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
      figure.repose(poses);
      std::vector<float> x(rest.size());
      joints.pose(poses, x);
      body.fold(link, x);
      const auto normals = skin_normals(x, tri);
      body.solve(poses, Level::full, genes, {}, {}, {&link, x});
      body.cover(link, x, normals, genes); body.tighten(link, x, genes); body.contact(link, x); body.enclose(link, x);
      for (const float v : x) assert(std::isfinite(v) && std::abs(v) < 4000);
      float now = 0, target = 0;
      for (const auto& a : body.shapes()) { now += a.volume; target += a.target; }
      const int out = outside(body, x, tri);
      std::printf("%s, %s: muscles %.0f%%, outside the skin %d\n", name, lunge ? "lunge" : "standing", 100 * static_cast<double>(now / target), out);
      assert(out == 0 && now > .82f * target && now < 1.05f * target);
      // Nothing comes out of joint: the ball of each long bone is as deep in its socket as on the usual body.
      const auto poses0 = whole_body_poses(lunge ? real::stand(real::acts().back()) : std::vector<Pose>(kRigJoints));
      for (const auto& [ball, socket, at] : {std::tuple{"hL", "scL", Places{}.shoulder}, {"femL", "iliumL", Places{}.hip}, {"sp12", "sp11", Vec{0, 1335, -116}}, {"sp3", "sp2", Vec{0, 1088, -68}}, {"occ", "sp23", Vec{0, 1600, -80}}}) {
        const auto depth = [&](const Body& b, const std::vector<Pose>& p, const char* bone, Vec v) {
          const auto& one = named(b, bone); const auto& q = p[static_cast<std::size_t>(one.joint)];
          const Vec d = real::minus(v, q.move);
          return one.distance({real::dot({q.row[0].x, q.row[1].x, q.row[2].x}, d), real::dot({q.row[0].y, q.row[1].y, q.row[2].y}, d), real::dot({q.row[0].z, q.row[1].z, q.row[2].z}, d)});
        };
        const auto stand = [&](const std::vector<Pose>& p, const char* bone, Vec v) { const auto& q = p[static_cast<std::size_t>(named(usual, bone).joint)]; return real::sum(real::turned(q, v), q.move); };
        const Places places = figure.places();
        const Vec here = std::string(ball) == "hL" ? places.shoulder : std::string(ball) == "femL" ? places.hip : Trunk(limbs.trunk).apply(at);
        const float was = depth(usual, poses0, socket, stand(poses0, ball, at)), is = depth(body.body(), poses, socket, stand(poses, ball, here));
        if (std::abs(is - was) > 6) std::printf("%s in %s: %.1f mm, was %.1f\n", ball, socket, static_cast<double>(is), static_cast<double>(was));
        assert(std::abs(is - was) < 6);
      }
      if (lunge && !Trunk(limbs.trunk).usual())                     // bone_view/check.mjs asks the page for the same
        for (const char* bone : {"sphen", "stern", "scR", "f11L", "mc3R", "patL", "calcR", "sp18", "iliumR"}) {
          const auto& one = named(body.body(), bone); const auto& q = poses[static_cast<std::size_t>(one.joint)]; const Vec at = real::sum(real::turned(q, one.middle), q.move);
          std::printf("place %s %.1f %.1f %.1f\n", bone, static_cast<double>(at.x), static_cast<double>(at.y), static_cast<double>(at.z));
        }
      if (!lunge && !Trunk(limbs.trunk).usual()) {                  // and it breathes
        const Breath breath(body.body());
        const auto reach = breath.reach(rest, index, share);
        joints.pose(poses, x, reach, 1);
        body.move(breath.at(1));
        body.fold(link, x);
        const auto again = skin_normals(x, tri);
        body.solve(poses, Level::full, genes, {}, {}, {&link, x});
        body.cover(link, x, again, genes); body.tighten(link, x, genes); body.contact(link, x); body.enclose(link, x);
        body.move({});
        std::printf("%s, a deep breath: diaphragm %.0f mm, outside the skin %d\n", name, static_cast<double>(breath.dome()), outside(body, x, tri));
        assert(outside(body, x, tri) == 0 && breath.dome() > 15 && breath.dome() < 60);
      }
    }
  }
  std::puts("bone shape: muscles, skin and joints follow the bones of the limbs");
}
