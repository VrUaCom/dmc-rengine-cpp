#include "body_checks.hpp"
#include "real_poses.hpp"
#include <cassert>
#include <cstdint>

// The whole body in poses that people really take, with the real weights of its skin, and one of them in motion.
using namespace rengine::lsg::living;
using namespace checks;
namespace dna = rengine::lsg::dna;

int main(int argc, char** argv) {
  if (argc < 4) return 2;
  const auto usual = stock(argv);
  const auto& tri = usual->scan().triangles;
  auto living = grow(usual, dna::Genome(dna::human()));
  const Solver& body = living.solver();
  const double home = inside_volume(usual->scan().skin, tri);
  const auto dress = [&](const real::Act& act, float dt = 0) {
    const auto rig = real::stand(act);
    const auto now = living.frame({.joints = rig, .dt = dt, .shake = false});
    for (const float v : now.skin) assert(std::isfinite(v) && std::abs(v) < 4000);
    return std::vector<float>(now.skin.begin(), now.skin.end());
  };
  for (const auto& act : real::acts()) {
    const auto x = dress(act);
    const int out = muscle_outside(body, x, tri);
    float held = 0, target = 0;
    for (const auto& a : body.shapes()) { held += a.volume; target += a.target; }
    const double whole = inside_volume(x, tri) / home;
    std::printf("%-8s body %.0f%%, muscles %.0f%%, outside the skin %d\n", act.name.c_str(), 100 * whole, 100 * static_cast<double>(held / target), out);
    assert(out == 0);
    assert(whole > .88 && whole < 1.06);
    assert(held > .82f * target && held < 1.05f * target);
  }

  // Parts of one body meet: the thighs press on the belly, the calves on the thighs, a hand on the hip. The joints alone put
  // one inside the other; the flesh gives way, and what it holds stays under the skin.
  for (const auto& [act, meet] : {std::pair<real::Act, int>{{"squat", 30, 10, 8, -25, {112, 10, 105, 22, 0}, {112, 10, 105, 22, 0}, {{.15f, -.35f, .92f}, {.05f, -.1f, 1}}}, 100},
                                  std::pair<real::Act, int>{{"hands", 0, 0, 0, 0, {0, 2, 2, 0, 0}, {0, 2, 2, 0, 0}, {{.10f, -1, .02f}, {.02f, -1, .12f}}}, 100}}) {
    const auto inside = [&](const std::vector<float>& x) {           // points of the skin 3 mm or more in another part
      const Around skin(x, tri);
      const auto normal = skin_normals(x, tri);
      int count = 0;
      for (std::size_t v = 0; v < x.size(); v += 3) {
        const Vec n{normal[v], normal[v + 1], normal[v + 2]};
        const auto at = [&](float d) { return skin.count({x[v] + d * n.x, x[v + 1] + d * n.y, x[v + 2] + d * n.z}); };
        if (living.link().hold[v / 3] > 0 && at(1) >= 1 && at(-3) >= 2) ++count;
      }
      return count;
    };
    const auto rig = real::stand(act);
    const auto joints = living.frame({.joints = rig, .level = Level::skinning});
    const int before = inside({joints.skin.begin(), joints.skin.end()});
    const auto x = dress(act);
    const int after = inside(x), out = muscle_outside(body, x, tri);
    std::printf("%s: %d points in another part, %d after they met, outside the skin %d\n", act.name.c_str(), before, after, out);
    assert(before > meet && after * 20 < before && out == 0);
    // And no muscle lies in another one: the points of all muscles, and those 3 mm or more inside a neighbour.
    for (const Level level : {Level::reduced, Level::full}) {
      living.frame({.joints = rig, .level = level, .shake = false});
      int points = 0, deep = 0;
      for (std::size_t m = 0; m < body.shapes().size(); ++m) {
        const auto& a = body.shapes()[m];
        const int rays = body.rays();
        if (body.body().muscles[m].thin) continue;
        for (int i = 1; i + 1 < static_cast<int>(a.sections.size()); ++i) for (int j = 0; j < rays; ++j) {
          const auto& s = a.sections[static_cast<std::size_t>(i)];
          const float turn = 6.2831853f * static_cast<float>(j) / static_cast<float>(rays), r = a.radius[static_cast<std::size_t>(i * rays + j)];
          const float x = r * std::cos(turn), y = r * std::sin(turn);
          const Vec p{s.centre.x + x * s.side.x + y * s.up.x, s.centre.y + x * s.side.y + y * s.up.y, s.centre.z + x * s.side.z + y * s.up.z};
          ++points;
          for (std::size_t o = 0; o < body.shapes().size(); ++o) {
            const auto& b = body.shapes()[o];
            if (o == m || p.x < b.low.x || p.y < b.low.y || p.z < b.low.z || p.x > b.high.x || p.y > b.high.y || p.z > b.high.z) continue;
            if (body.muscle_distance(static_cast<int>(o), p) < -3) { ++deep; break; }
          }
        }
      }
      std::printf("  %d of %d points of the muscles lie in another muscle\n", deep, points);
      assert(deep * 200 < points);                                     // it was 1 in 30
    }
    if (act.name != "squat") continue;
    // Under the bent knee the tendons are strings between thigh and shin: whole, under the skin all of the way, and the skin close over them.
    const Around skin(x, tri);
    for (std::size_t m = 0; m < body.shapes().size(); ++m) {
      const auto& name = body.body().muscles[m].name;
      if (!name.starts_with("biceps femoris long") && !name.starts_with("semitendinosus") && !name.starts_with("semimembranosus") && !name.starts_with("gracilis")) continue;
      const auto& a = body.shapes()[m];
      const auto rays = static_cast<std::size_t>(body.rays());
      float thin = 99; int air = 0;
      for (std::size_t i = a.sections.size() / 2; i + 1 < a.sections.size(); ++i) {
        const Vec p = a.sections[i].centre, q = a.sections[i + 1].centre;
        for (const float t : {.25f, .5f, .75f}) air += skin.count({std::lerp(p.x, q.x, t), std::lerp(p.y, q.y, t), std::lerp(p.z, q.z, t)}) < 1;
        float mean = 0; for (std::size_t j = 0; j < rays; ++j) mean += a.radius[i * rays + j] / static_cast<float>(rays);
        thin = std::min(thin, mean);
      }
      std::printf("  %s: %d places in the air, %.1f mm where it is thinnest\n", name.c_str(), air, static_cast<double>(thin));
      assert(air == 0 && thin > .5f);
    }
  }

  // A sit-up: the straight muscle of the belly shortens as one, and its four bellies take the same share of it.
  {
    const real::Act up{"sit-up", -30, 40, 30, 20, {50, 5, 90, 0, 0}, {50, 5, 90, 0, 0}, {{.25f, .25f, .93f}, {-.1f, .3f, .93f}}};
    const auto x = dress(up);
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
  auto alone = grow(usual, dna::Genome(dna::human()));               // so that asking for the joints does not cut the movement
  const auto bare = [&](const real::Act& act) {
    const auto rig = real::stand(act);
    const auto now = alone.frame({.joints = rig, .level = Level::skinning});
    return std::vector<float>(now.skin.begin(), now.skin.end());
  };
  std::vector<int> jumps;
  for (const bool viscous : {false, true}) {
    std::vector<std::vector<float>> away;
    int count = 0;
    for (int frame = 0; frame < 7; ++frame) {
      const auto act = part(.6f + .02f * static_cast<float>(frame));
      auto x = dress(act, viscous ? 1 / 60.f : 0);
      if (viscous) assert(muscle_outside(body, x, tri) == 0);
      const auto plain = bare(act);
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
