#include "body_checks.hpp"
#include "real_poses.hpp"
#include "rengine/lsg/breath.hpp"
#include "rengine/lsg/joint_skin.hpp"
#include <cassert>
#include <cstdint>

// The whole body breathes: ribs, breastbone, diaphragm, belly and skin move as one, also in a pose.
using namespace rengine::lsg::living;
using namespace checks;

int main(int argc, char** argv) {
  if (argc < 4) return 2;
  const auto text = file(argv[1]), bones = file(argv[2]), weights = file(argv[3]);
  const std::string json(text.begin(), text.end());
  const auto skin = numbers<float>(json, "v");
  const auto tri = numbers<int>(json, "tri");
  const std::size_t n = skin.size() / 3;
  assert(weights.size() == 4 + 8 * n);
  const auto* w = reinterpret_cast<const std::uint8_t*>(weights.data()) + 4;
  const std::vector<std::uint8_t> index(w, w + 4 * n);
  std::vector<float> share(4 * n);
  for (std::size_t i = 0; i < share.size(); ++i) share[i] = static_cast<float>(w[4 * n + i]) / 255;

  Solver body(whole_body(read_bones({reinterpret_cast<const std::uint8_t*>(bones.data()), bones.size()})));
  const auto joints = whole_body_skin(skin, tri, index, share);
  const std::vector<Pose> rest(kBodyJoints);
  body.pack(rest, skin, tri, 12);
  const auto link = body.bind(skin, tri);
  const Breath breath(body.body());
  const auto reach = breath.reach(skin, index, share);
  const auto dress = [&](std::span<const Pose> poses, float depth, float effort) {
    std::vector<float> x(skin.size());
    joints.pose(poses, x, reach, depth);
    body.move(breath.at(depth));
    body.fold(link, x);
    const auto normals = skin_normals(x, tri);
    body.solve(poses, Level::full, {}, breath.tension(depth, effort), {}, {&link, x});
    body.cover(link, x, normals);
    body.tighten(link, x);
    body.contact(link, x);
    body.enclose(link, x);
    return x;
  };
  const auto bone = [&](const std::string& name) { for (std::size_t i = 0; i < body.body().bones.size(); ++i) if (body.body().bones[i].name == name) return i; assert(false); return std::size_t{}; };
  const auto went = [](const Pose& p, Vec v) { return real::minus(real::sum(real::turned(p, v), p.move), v); };

  // The bones: the breastbone goes up and forwards, the low ribs outwards, and both sides alike.
  const Give full = breath.at(1), none = breath.at(0);
  for (std::size_t i = 0; i < none.bones.size(); ++i) { const Vec d = went(none.bones[i], body.body().bones[i].middle); assert(real::dot(d, d) < 1e-6f); }
  const Vec chest = went(full.bones[bone("stern")], body.body().bones[bone("stern")].middle), low = went(full.bones[bone("rib8L")], {110, 1160, -60}), twin = went(full.bones[bone("rib8R")], {-110, 1160, -60});
  std::printf("a full breath: breastbone %.1f mm up, %.1f forwards; ninth rib %.1f outwards; diaphragm %.1f down\n", static_cast<double>(chest.y), static_cast<double>(chest.z), static_cast<double>(low.x), static_cast<double>(breath.dome()));
  assert(chest.y > 8 && chest.y < 20 && chest.z > 4 && chest.z < 20 && low.x > 3 && low.x < 20);
  assert(std::abs(low.x + twin.x) < 1.5f && std::abs(low.y - twin.y) < 1.5f);
  assert(breath.dome() > 15 && breath.dome() < 60);
  // Ribs stay on their cartilage, and the cartilage on the breastbone.
  const auto gap = [&](std::size_t a, std::size_t b, const Pose& p, const Pose& q) {
    const Bone &one = body.body().bones[a], &two = body.body().bones[b];
    float best = 1e9f;
    for (int i = 0; i < one.size[0]; ++i) for (int j = 0; j < one.size[1]; ++j) for (int k = 0; k < one.size[2]; ++k) {
      const auto at = [&](int c, float from) { return from + one.cell * static_cast<float>(c); };
      const Vec v = real::sum(one.middle, real::sum(real::scaled(one.axes[0], at(i, one.corner.x)), real::sum(real::scaled(one.axes[1], at(j, one.corner.y)), real::scaled(one.axes[2], at(k, one.corner.z)))));
      if (one.distance(v) > 0) continue;
      const Vec here = real::minus(real::sum(real::turned(p, v), p.move), q.move);
      best = std::min(best, two.distance({real::dot({q.row[0].x, q.row[1].x, q.row[2].x}, here), real::dot({q.row[0].y, q.row[1].y, q.row[2].y}, here), real::dot({q.row[0].z, q.row[1].z, q.row[2].z}, here)}));
    }
    return best;
  };
  float widest = 0;
  for (int k = 0; k < 7; ++k) for (const char* side : {"L", "R"}) {
    const auto a = bone("rib" + std::to_string(k) + side), b = bone("cost" + std::to_string(k) + side);
    widest = std::max(widest, gap(a, b, full.bones[a], full.bones[b]) - gap(a, b, none.bones[a], none.bones[b]));
  }
  std::printf("ribs leave their cartilage by %.1f mm at most\n", static_cast<double>(widest));
  assert(widest < 3);

  // The air: a third of a litre to a litre at rest, some litres in a deep breath. All of it shows in the volume of the body.
  const auto out = dress(rest, 0, 0);
  const double empty = static_cast<double>(inside_volume(out, tri)) / 1e6;
  assert(muscle_outside(body, out, tri) == 0);
  for (const float depth : {.25f, 1.f}) {
    const auto x = dress(rest, depth, 1);
    const double air = static_cast<double>(inside_volume(x, tri)) / 1e6 - empty;
    std::printf("depth %.2f: %.2f litres\n", static_cast<double>(depth), air);
    assert(depth < .5f ? air > .2 && air < .9 : air > 1.2 && air < 3.5);
    assert(muscle_outside(body, x, tri) == 0);
    const std::size_t half = body.shapes().size() / 2;
    for (std::size_t m = 0; m < body.shapes().size(); ++m) {
      const auto& a = body.shapes()[m]; const auto& name = body.body().muscles[m].name;
      if (!std::string(body.body().muscles[m].group).starts_with("breath") && !name.starts_with("rectus abd") && !name.starts_with("serratus")) continue;
      if (a.volume < .85f * a.target || a.volume > 1.2f * a.target) std::printf("%s holds %.2f\n", name.c_str(), static_cast<double>(a.volume / a.target));
      assert(a.volume > .85f * a.target && a.volume < 1.2f * a.target);
      if (m < half) assert(std::abs(a.length / body.shapes()[m + half].length - 1) < .06f);
    }
  }
  // Belly alone leaves the ribs where they are; chest alone leaves the diaphragm.
  const Breath belly(body.body(), {0, 1}), ribs(body.body(), {1, 0});
  const Vec still = went(belly.at(1).bones[bone("stern")], {0, 1327, 6});
  assert(real::dot(still, still) < .01f && belly.dome() > 15 && ribs.dome() == 0);
  assert(belly.shift({0, 1080, 40}).z > 8 && std::abs(ribs.shift({0, 1040, 40}).z) < 2);

  // Breathing in a pose, and one whole cycle that never jumps.
  const auto cat = whole_body_poses(real::stand(real::acts().front()));
  const auto x = dress(cat, 1, 1);
  const int over = muscle_outside(body, x, tri);
  std::printf("a deep breath as a cat: outside the skin %d\n", over);
  assert(over == 0);
  assert(breath_curve(0) < 1e-6f && std::abs(breath_curve(.8f * 3.1415927f) - 1) < 1e-4f && breath_curve(6.283f) < .01f);
  std::vector<float> before; float most = 0;
  for (int frame = 0; frame < 8; ++frame) {                         // 60 frames a second, in the middle of breathing in
    const float phase = 6.2831853f * (.17f + static_cast<float>(frame) / 60 / 4);
    const auto now = dress(rest, .5f * breath_curve(phase), 1);
    if (!before.empty()) for (std::size_t v = 0; v < now.size(); v += 3) most = std::max(most, std::hypot(now[v] - before[v], now[v + 1] - before[v + 1], now[v + 2] - before[v + 2]));
    before = now;
  }
  std::printf("the skin moves %.2f mm in a frame at most\n", static_cast<double>(most));
  assert(most < 4);
  std::puts("breath: ribs, diaphragm, belly and skin move together");
}
