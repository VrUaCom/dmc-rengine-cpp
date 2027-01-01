#include "rengine/lsg/bone_shape.hpp"
#include "rengine/lsg/living.hpp"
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
  for (const Try& t : {Try{"femL", nullptr, {}}, Try{"femL", nullptr, {1.15f, 1, 1}}, Try{"femL", nullptr, {.7f, 1, 1}}, Try{"femL", nullptr, {1, 1.4f, 1}}, Try{"femL", nullptr, {1.1f, .8f, 1.15f}},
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
  for (const TrunkGenes& g : {TrunkGenes{}, TrunkGenes{1.4f, 1.4f, 1.4f, 1.4f, 1.4f, 1.4f}, TrunkGenes{.7f, .7f, .7f, .7f, .7f, .7f}, TrunkGenes{1.1f, .9f, 1.2f, .8f, 1.2f, 1.25f}}) {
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

  // The pelvis alone and single vertebrae.
  TrunkGenes low{}; low.hip_high = 1.2f; low.hip_deep = .85f; low.taller[2] = .3f; low.taller[21] = -.25f;
  const Trunk odd(low);
  for (float y = 850; y <= 1650; y += 12.5f) for (float w = -200; w <= 120; w += 20) {
    const Vec p{70, y, w};
    assert(apart(odd.undo(odd.apply(p)), p) < .03f && odd.apply({70, y + 1, w}).y > odd.apply(p).y + .2f);
  }
  assert(apart(odd.apply(Places{}.hip), Places{}.hip) < 2 && odd.apply({0, 1100, -70}).y > 1115);

  // Every bone alone: only it changes its size, as much as its gene says, and what holds on to it stays on.
  const auto kinds = bone_kinds();
  for (std::size_t k = 0; k < kinds.size(); ++k) {
    assert(kind_of(kinds[k].role) == static_cast<int>(k) && kind_of(kinds[k].other) == static_cast<int>(k));
    SizeGenes g; g.bone.resize(kinds.size());
    g.bone[k] = {kinds[k].long_too ? 1.2f : 1, 1.15f, .9f};
    const Sizes sizes(usual, g);
    for (std::size_t i = 0; i < usual.bones.size(); ++i) {
      const Bone& b = usual.bones[i];
      const bool mine = b.role == kinds[k].role || b.role == kinds[k].other;
      assert(!mine || sizes.changes(i));
      for (const Vec d : {Vec{9, 4, -7}, Vec{-6, 12, 3}, Vec{2, -15, 8}}) {
        const Vec p{b.middle.x + d.x, b.middle.y + d.y, b.middle.z + d.z};
        assert(apart(sizes.undo(i, sizes.bone(i, p)), p) < .02f);
        const Vec q = sizes.soft(b.joint, p), twin = sizes.soft(b.joint, {-p.x, p.y, p.z});
        assert(std::isfinite(q.x + q.y + q.z) && apart(q, p) < 45);
        if (b.role.flank == Flank::middle && b.joint < 35) assert(apart({-twin.x, twin.y, twin.z}, q) < 4);   // the spine is not quite even
      }
    }
  }
  {
    // A hand and a foot with one longer link: the links after it go out with it and nothing else does.
    SizeGenes g; g.bone.resize(kinds.size());
    g.bone[static_cast<std::size_t>(kind_of(left(Part::finger, 1, 1)))].length = 1.4f;
    g.bone[static_cast<std::size_t>(kind_of(middle(Part::vault)))].width = 1.1f;
    g.girdle.length = 1.15f; g.head = {1.1f, 1.1f, 1.1f};
    Limbs limbs; limbs.sizes = g;
    const Figure figure(usual, limbs);
    const Body now = figure.body();
    const auto way = [&](const char* name) { return apart(named(now, name).middle, named(usual, name).middle); };
    const auto gone = [&](const char* name) { const Vec a = named(now, name).middle, b = named(usual, name).middle; return Vec{a.x - b.x, a.y - b.y, a.z - b.z}; };
    const float girdle = apart(figure.places().shoulder, usual.at.shoulder);
    std::printf("shoulder %.1f mm out; a longer finger %.1f more; forehead %.1f up\n", static_cast<double>(girdle), static_cast<double>(apart(gone("f13L"), gone("f23L"))), static_cast<double>(gone("front").y));
    assert(girdle > 18 && girdle < 28 && std::abs(way("f23L") - girdle) < .1f && std::abs(way("hR") - girdle) < .1f && apart(gone("f13L"), gone("f23L")) > 9 && apart(gone("f13L"), gone("f23L")) < 16 && gone("front").y > 8 && way("sp5") < .1f && way("femL") < .1f);
    float sum = 0; int count = 0;
    for (std::size_t i = 0; i < held.size(); ++i) if (held[i].above < 3) {
      const Point& end = held[i].end ? now.muscles[static_cast<std::size_t>(held[i].muscle)].path.back() : now.muscles[static_cast<std::size_t>(held[i].muscle)].path.front();
      sum += std::abs(std::abs(now.bones[static_cast<std::size_t>(held[i].bone)].distance(end.rest)) - held[i].above); ++count;
    }
    std::printf("%d ends of muscles move off the bone by %.2f mm\n", count, static_cast<double>(sum / static_cast<float>(count)));
    assert(count > 300 && sum < 1.f * static_cast<float>(count));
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
  const Scan scan = read_scan({text.data(), text.size()}, {reinterpret_cast<const std::uint8_t*>(bones.data()), bones.size()}, {reinterpret_cast<const std::uint8_t*>(weights.data()), weights.size()});
  const auto &skin = scan.skin; const auto &tri = scan.triangles; const auto &index = scan.index; const auto &share = scan.weight;
  struct Build { const char* name; Limbs limbs; float fat{1}, tight{1}; };
  const auto sized = [&](float more, float less) {
    Limbs l; auto& s = l.sizes; s.bone.resize(kinds.size());
    s.head = {more, less, more}; s.jaw = {less, more, more}; s.girdle = {more, less, more}; s.hand = {more, more, less}; s.foot = {more, less, more};
    const auto set = [&](Role r, BoneSize z) { s.bone[static_cast<std::size_t>(kind_of(r))] = z; };
    set(left(Part::rib, 5), {1, more, less}); set(left(Part::rib, 8), {1, less, more}); set(middle(Part::breastbone), {less, more, 1}); set(left(Part::finger, 1, 2), {more, more, more});
    set(left(Part::blade), {less, more, 1}); set(left(Part::femur), {1, more, less}); set(left(Part::fibula), {less, more, more}); set(left(Part::toe, 0, 1), {more, 1, 1}); set(middle(Part::sacrum), {more, less, 1});
    l.trunk.hip_high = less; l.trunk.hip_deep = more;
    for (std::size_t i = 0; i < 24; ++i) { l.trunk.taller[i] = i % 2 ? more - 1 : less - 1; set(middle(Part::vertebra, static_cast<int>(i)), {1, more, less}); }
    return l;
  };
  const std::array<Build, 11> builds{Build{"long and strong", {{1.12f, 1.15f, 1.05f}, {1.1f, 1.15f, 1}, {1.12f, 1.2f, 1}, {1.12f, 1.2f, 1}}}, Build{"short", {{.88f, 1, 1}, {.88f, 1, 1}, {.88f, 1, 1}, {.88f, 1, 1}}},
                          Build{"thick thigh bones", {{1, 1.5f, 1.1f}, {}, {}, {}}},
                          Build{"long trunk, wide chest", {{}, {}, {}, {}, {1.12f, 1.12f, 1.12f, 1.15f, 1.12f, 1.1f}}}, Build{"short trunk, wide hips", {{.95f, 1, 1}, {}, {1.05f, 1, 1}, {}, {.88f, .88f, .85f, .88f, .92f, 1.2f}}},
                          Build{"a big belly in loose skin", {{}, {}, {}, {}, {}, 1}, 2, 0}, Build{"taut skin", {{}, {}, {}, {}, {}, .3f}, .5f, 2},
    Build{"full forms", {{}, {}, {}, {}, {}, 0, {{2.2f, 1.2f, 1.2f, 10, -20, 15, 10, .5f, .6f, 0}, {1, 1.6f, 1.2f, 0, 20, 10, 0, .6f, .5f, 15}, {32, 30, 25, 25}}}},
    Build{"flat forms", {{}, {}, {}, {}, {}, 0, {{.1f, .6f, .8f, -10, 20, -15, -10, -1, 0, 0}, {1, .7f, .8f, 0, -20, -10, 0, -1, 0, -20}, {-8, -30, -30, -25}}}},
    Build{"large single bones", sized(1.18f, .92f)}, Build{"small single bones", sized(.85f, 1.1f)}};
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
      dress(body, link, poses, x, {.genes = genes});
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
        dress(body, link, poses, x, {.genes = genes});
        body.move({});
        std::printf("%s, a deep breath: diaphragm %.0f mm, outside the skin %d\n", name, static_cast<double>(breath.dome()), outside(body, x, tri));
        assert(outside(body, x, tri) == 0 && breath.dome() > 15 && breath.dome() < 60);
      }
    }
  }
  std::puts("bone shape: muscles, skin and joints follow the bones of the limbs");
}
