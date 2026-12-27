#include "rengine/lsg/joint_skin.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace rengine::lsg::living;
namespace {
template <class T> std::vector<T> numbers(const std::string& text, const std::string& key) {
  std::vector<T> out;
  const char* p = text.c_str() + text.find('"' + key + '"');
  while (*p != '[') ++p;
  while (*p != ']') { char* end; out.push_back(static_cast<T>(std::strtod(++p, &end))); p = end; while (*p == ' ') ++p; }
  return out;
}
Pose bend(float angle, Vec c) {                      // about the x axis; negative lifts the thigh forward
  const float k = std::cos(angle), s = std::sin(angle);
  Pose p; p.row = {{{1, 0, 0}, {0, k, -s}, {0, s, k}}};
  p.move = {0, c.y - (k * c.y - s * c.z), c.z - (s * c.y + k * c.z)};
  return p;
}
// Sitting: both thighs forward, shanks still upright.
std::vector<Pose> seated(float angle) {
  std::vector<Pose> p(kBodyJoints);
  const Vec hip{0, 907, -92}, knee{0, 511, -59};
  const Pose thigh = bend(-angle, hip);
  const Vec now{0, thigh.row[1].y * knee.y + thigh.row[1].z * knee.z + thigh.move.y, thigh.row[2].y * knee.y + thigh.row[2].z * knee.z + thigh.move.z};
  Pose shank; shank.move = {0, now.y - knee.y, now.z - knee.z};
  for (const int o : {0, 5}) {
    p[1 + o] = thigh; p[2 + o] = p[3 + o] = p[68 + o / 5] = shank;
    Pose cap = bend(-.45f * angle, knee); cap.move.y += now.y - knee.y; cap.move.z += now.z - knee.z;
    p[70 + o / 5] = cap;
  }
  return p;
}
}  // namespace

int main(int count, char** arguments) {
  assert(count == 3);
  std::setvbuf(stdout, nullptr, _IOLBF, 1024);
  std::ifstream file(arguments[1]), stored(arguments[2], std::ios::binary);
  const std::string text{std::istreambuf_iterator<char>(file), {}};
  const std::vector<char> raw{std::istreambuf_iterator<char>(stored), {}};
  const auto skin = numbers<float>(text, "v");
  const auto tri = numbers<int>(text, "tri");
  const std::vector<std::uint8_t> bytes(raw.begin(), raw.end());
  const int n = static_cast<int>(skin.size() / 3);
  // Simple weights by height; around the hinges JointSkin replaces them.
  std::vector<std::uint8_t> index(4 * skin.size() / 3); std::vector<float> weight(index.size());
  for (int v = 0; v < n; ++v) {
    const float x = skin[3 * v], y = skin[3 * v + 1];
    const int o = x < 0 ? 5 : 0;
    const bool arm = std::abs(x) > 200 || y > 960;
    index[4 * v] = static_cast<std::uint8_t>(arm ? std::abs(x) > 200 ? 4 + o : 23 : y > 850 ? 0 : y > 511 ? 1 + o : 2 + o);
    weight[4 * v] = 1;
  }
  const auto joints = whole_body_skin(skin, tri, index, weight);
  std::vector<float> x(skin.size());
  joints.pose(std::vector<Pose>(kBodyJoints), x);
  for (std::size_t i = 0; i < x.size(); ++i) assert(std::abs(x[i] - skin[i]) < .01f);

  // The turn keeps the order around the joint: nothing in the bend passes its neighbour.
  {
    const Hinge hinge{0, 1, {0, 0, 0}, {0, -1, 0}, 160};
    const Pose lifted = bend(-1.4f, {0, 0, 0});
    const Turn turn(hinge, {}, lifted);
    float before = 9;
    for (float a = -1.5f; a < 1.5f; a += .05f) {                  // along the front, from the thigh to the belly
      const Vec p{0, 90 * std::sin(a), 90 * std::cos(a)}, q = turn.place({}, p, turn.share(p));
      const float now = std::atan2(q.z, q.y);
      assert(now < before + .02f); before = now;
      assert(std::abs(std::hypot(q.y, q.z) - 90) < 1);
    }
  }

  Solver body(whole_body(read_bones(bytes)));
  const int muscles = static_cast<int>(body.body().muscles.size());
  assert(muscles == 138 && body.body().bones.size() == 84);
  body.pack(std::vector<Pose>(kBodyJoints), skin, tri, 12);
  for (int m = 0; m < muscles / 2; ++m) assert(std::abs(body.shapes()[m].target / body.shapes()[m + muscles / 2].target - 1) < .15f);
  for (int v = 0; v < n; ++v) for (int m = 0; m < muscles; ++m) assert(body.muscle_distance(m, {skin[3 * v], skin[3 * v + 1], skin[3 * v + 2]}) > 0);
  const auto link = body.bind(skin, tri);

  const auto poses = seated(1.45f);
  const std::vector<float> loose(static_cast<std::size_t>(muscles), .1f), hard(static_cast<std::size_t>(muscles), 1);
  const auto dress = [&](const std::vector<Pose>& p, std::span<const float> tension, std::span<const Solid> solids, Genes genes = {}) {
    body.solve(p, Level::full, genes, tension, solids);
    std::vector<float> now(skin.size());
    joints.pose(p, now);
    const auto normals = skin_normals(now, tri);
    body.cover(link, now, normals, genes);
    body.contact(link, now);
    for (const float v : now) assert(std::isfinite(v) && std::abs(v) < 3000);
    return now;
  };
  const auto free = dress(poses, loose, {});
  float held = 0, target = 0;
  for (const auto& a : body.shapes()) { held += a.volume; target += a.target; }
  std::printf("seated: muscle volume %.1f%%\n", 100 * held / target);
  assert(held > .93f * target && held < 1.03f * target);

  // A seat: nothing goes into it, much lies flat on it, and the muscles keep their volume.
  float low = 1e9f;
  const auto seat_skin = [&](int v) { return link.hold[v] > .5f && skin[3 * v + 1] > 740 && skin[3 * v + 1] < 1000; };
  for (int v = 0; v < n; ++v) if (seat_skin(v)) low = std::min(low, free[3 * v + 1]);
  const std::vector<Solid> seat{{{0, low - 10, -60}, {300, 30, 200}}};
  const auto pressed = dress(poses, loose, seat);
  int flat = 0; held = 0;
  for (int v = 0; v < n; ++v) {
    const float d = seat[0].distance({pressed[3 * v], pressed[3 * v + 1], pressed[3 * v + 2]});
    if (link.hold[v] > .5f) { assert(d > -.5f); flat += std::abs(d) < .5f; }
  }
  for (const auto& a : body.shapes()) held += a.volume;
  std::printf("seat: %d vertices lie on it, muscle volume %.1f%%\n", flat, 100 * held / target);
  assert(flat > 60 && held > .92f * target);

  // Tension: relief shows on a hard body and is gone on a loose one.
  Genes lean; lean.definition = .6f; lean.fat = .7f;
  const std::vector<Pose> stand(kBodyJoints);
  const auto relief = [&](const std::vector<float>& tension) {
    const auto now = dress(stand, tension, {}, lean);
    const auto normals = skin_normals(skin, tri);
    double sum = 0; int k = 0;
    for (int v = 0; v < n; ++v) {
      if (link.hold[v] < .9f) continue;
      double bump = 0;
      for (int e = link.first[v]; e < link.first[v + 1]; ++e)
        for (int c = 0; c < 3; ++c) { const int o = link.edges[e]; bump += ((now[3 * o + c] - now[3 * v + c]) - (skin[3 * o + c] - skin[3 * v + c])) * normals[3 * v + c]; }
      sum += std::abs(bump) / (link.first[v + 1] - link.first[v]); ++k;
    }
    return sum / k;
  };
  const double soft = relief(loose), firm = relief(hard);
  std::printf("relief: %.2f mm loose, %.2f mm hard\n", soft, firm);
  assert(firm > 2 * soft);

  // The order in which an engine runs the jobs does not matter.
  const auto once = dress(poses, hard, {});
  body.run_on([](int jobs, const std::function<void(int)>& work) { for (int i = jobs; i-- > 0;) work(i); });
  assert(once == dress(poses, hard, {}));
  body.run_on({});

  // Inertia: a stop makes the breast swing and come to rest, equally at 30 and 120 frames a second.
  int breast = 0;
  for (int v = 0; v < n; ++v) if (link.depth[v] > link.depth[breast]) breast = v;
  assert(link.depth[breast] > 30);
  body.solve(stand, Level::coarse, {}, loose);
  float peak[2]{};
  for (const int rate : {30, 120}) {
    Inertia inertia;
    float most = 0, last = 0;
    for (int k = 0; k <= 3 * rate; ++k) {
      const float t = static_cast<float>(k) / static_cast<float>(rate), fall = 40 * std::sin(std::min(t, .5f) * 6.2831853f);
      auto now = skin;
      for (int v = 0; v < n; ++v) now[3 * v + 1] += fall;
      inertia.step(body, link, now, 1.f / static_cast<float>(rate));
      const auto o = inertia.offsets()[breast];
      last = std::hypot(o.x, o.y, o.z);
      assert(std::isfinite(last)); most = std::max(most, last);
    }
    peak[rate == 120] = most;
    std::printf("shake at %d fps: %.1f mm, at rest %.2f mm\n", rate, most, last);
    assert(most > 1.5f && most < 40 && last < .3f);
  }
  assert(std::abs(peak[0] / peak[1] - 1) < .35f);
  std::puts("whole body: joints, muscles, folds, seat, tension and shaking hold");
}
