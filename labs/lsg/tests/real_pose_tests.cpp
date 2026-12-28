#include "body_checks.hpp"
#include "real_poses.hpp"
#include "rengine/lsg/joint_skin.hpp"
#include <cassert>
#include <cstdint>

// The whole body in poses that people really take, with the real weights of its skin, and one of them in motion.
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
  body.pack(std::vector<Pose>(kBodyJoints), skin, tri, 12);
  const auto link = body.bind(skin, tri);
  const double home = inside_volume(skin, tri);
  const auto dress = [&](const real::Act& act, Flow* flow) {
    const auto poses = whole_body_poses(real::stand(act));
    std::vector<float> x(skin.size());
    joints.pose(poses, x);
    if (flow) flow->start(x, 1 / 60.f);
    body.fold(link, x);
    const auto normals = skin_normals(x, tri);
    body.solve(poses, Level::full, {}, {}, {}, {&link, x});
    body.cover(link, x, normals);
    body.tighten(link, x);
    body.contact(link, x);
    body.enclose(link, x, flow);
    for (const float v : x) assert(std::isfinite(v) && std::abs(v) < 4000);
    return x;
  };
  for (const auto& act : real::acts()) {
    const auto x = dress(act, nullptr);
    const int out = muscle_outside(body, x, tri);
    float held = 0, target = 0;
    for (const auto& a : body.shapes()) { held += a.volume; target += a.target; }
    const double whole = inside_volume(x, tri) / home;
    std::printf("%-8s body %.0f%%, muscles %.0f%%, outside the skin %d\n", act.name.c_str(), 100 * whole, 100 * static_cast<double>(held / target), out);
    assert(out == 0);
    assert(whole > .88 && whole < 1.06);
    assert(held > .82f * target && held < 1.05f * target);
  }

  // A sit-up: the straight muscle of the belly shortens as one, and its four bellies take the same share of it.
  {
    const real::Act up{"sit-up", -30, 40, 30, 20, {50, 5, 90, 0, 0}, {50, 5, 90, 0, 0}, {{.25f, .25f, .93f}, {-.1f, .3f, .93f}}};
    const auto x = dress(up, nullptr);
    float least = 9, most = 0, sum = 0; int count = 0;
    for (std::size_t m = 0; m < body.shapes().size(); ++m) {
      if (!body.body().muscles[m].name.starts_with("rectus abdominis")) continue;
      const auto& a = body.shapes()[m]; const float part = a.length / a.rest_length;
      least = std::min(least, part); most = std::max(most, part); sum += part; ++count;
      assert(a.volume > .85f * a.target && a.volume < 1.2f * a.target);
    }
    std::printf("sit-up: %d bellies are %.2f to %.2f of their length, outside the skin %d\n", count, static_cast<double>(least), static_cast<double>(most), muscle_outside(body, x, tri));
    assert(count == 16 && sum < .9f * 16 && most - least < .2f && muscle_outside(body, x, tri) == 0);
  }

  // Stepping into the lunge, 60 frames a second: what the skin does beyond its joints must not flicker.
  const auto lunge = real::acts().back();
  const auto part = [&](float t) {
    auto a = lunge;
    for (float* v : {&a.pitch, &a.loin, &a.chest, &a.neck}) *v *= t;
    for (real::Leg* leg : {&a.left, &a.right}) for (float* v : {&leg->hip, &leg->open, &leg->knee, &leg->ankle, &leg->toes}) *v *= t;
    return a;
  };
  std::vector<int> jumps;
  for (const bool viscous : {false, true}) {
    Flow flow;
    std::vector<std::vector<float>> away;
    int count = 0;
    for (int frame = 0; frame < 7; ++frame) {
      const auto act = part(.6f + .02f * static_cast<float>(frame));
      auto x = dress(act, viscous ? &flow : nullptr);
      if (viscous) assert(muscle_outside(body, x, tri) == 0);
      std::vector<float> plain(x.size());
      joints.pose(whole_body_poses(real::stand(act)), plain);
      for (std::size_t i = 0; i < x.size(); ++i) x[i] -= plain[i];
      away.push_back(std::move(x));
      if (frame < 2) continue;
      const auto &a = away[away.size() - 3], &b = away[away.size() - 2], &c = away.back();
      for (std::size_t v = 0; v < a.size(); v += 3) {
        float sum = 0;
        for (std::size_t k = v; k < v + 3; ++k) { const float d = c[k] - 2 * b[k] + a[k]; sum += d * d; }
        count += sum > 16;
      }
    }
    jumps.push_back(count / 5);
  }
  std::printf("lunge in motion: %d points jump more than 4 mm in a frame, %d with viscous tissue\n", jumps[0], jumps[1]);
  assert(jumps[1] < 40 && 3 * jumps[1] <= jumps[0]);
  std::puts("real poses: cat, stretch, plank, pull-up and lunge hold");
}
