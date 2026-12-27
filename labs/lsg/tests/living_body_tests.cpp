#include "rengine/lsg/living_body.hpp"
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
Pose bend(float angle, Vec pivot) {                 // about the x axis
  const float c = std::cos(angle), s = std::sin(angle);
  Pose p; p.row = {{{1, 0, 0}, {0, c, -s}, {0, s, c}}};
  p.move = {0, pivot.y - (c * pivot.y - s * pivot.z), pivot.z - (s * pivot.y + c * pivot.z)};
  return p;
}
std::vector<Pose> knee(float angle) {
  const Vec k{145, 511, -59};
  return {{}, {}, bend(angle, k), bend(angle, k), bend(.55f * angle, k)};
}
float deepest(const Solver& s) {
  float worst = 0;
  for (std::size_t m = 0; m < s.shapes().size(); ++m) {
    const auto& a = s.shapes()[m];
    for (std::size_t i = 1; i + 1 < a.sections.size(); ++i)
      for (int j = 0; j < s.rays(); ++j) {
        const auto& c = a.sections[i];
        const float t = 6.2831853f * j / s.rays(), r = a.radius[i * s.rays() + j], x = r * std::cos(t), y = r * std::sin(t);
        assert(std::isfinite(r) && r >= 0);
        const Vec p{c.centre.x + c.side.x * x + c.up.x * y, c.centre.y + c.side.y * x + c.up.y * y, c.centre.z + c.side.z * x + c.up.z * y};
        for (std::size_t o = 0; o < s.shapes().size(); ++o)
          if (o != m) worst = std::max(worst, -s.muscle_distance(static_cast<int>(o), p));
      }
  }
  return worst;
}
// One flat number array of the carrier file asg/ada.json.
template <class T> std::vector<T> numbers(const std::string& text, const std::string& key) {
  std::vector<T> out;
  const char* p = text.c_str() + text.find('"' + key + '"');
  while (*p != '[') ++p;
  while (*p != ']') { char* end; out.push_back(static_cast<T>(std::strtod(++p, &end))); p = end; while (*p == ' ') ++p; }
  return out;
}
}  // namespace

int main(int count, char** arguments) {
  assert(count == 2);
  std::ifstream file(arguments[1]);
  const std::string text{std::istreambuf_iterator<char>(file), {}};
  const auto body_skin = numbers<float>(text, "v");
  const auto body_faces = numbers<int>(text, "tri");
  assert(body_skin.size() == 3 * 13380);
  // Bones: the formula holds the volume of the scan.
  Solver leg(left_leg());
  float thigh = 0;
  for (const auto& b : leg.body().bones) {
    const float v = bone_volume(b);
    if (b.joint == 1) thigh += v; else assert(std::abs(v / b.scanned_volume - 1) < .03f);
  }
  assert(std::abs(thigh / leg.body().bones[0].scanned_volume - 1) < .12f);  // two parts that overlap

  // Muscles: bent or straight they keep their volume and stay out of each other.
  leg.pack(knee(0), body_skin, body_faces, 12);
  for (const float angle : {0.f, .6f, 1.2f, 1.9f}) {
    leg.solve(knee(angle), Level::full);
    float held = 0, target = 0;
    for (const auto& a : leg.shapes()) { held += a.volume; target += a.target; assert(a.volume > .85f * a.target); }
    const float depth = deepest(leg);
    std::fprintf(stderr, "knee %.1f: volume %.1f%%, deepest overlap %.2f mm\n", angle, 100 * held / target, depth);
    assert(std::abs(held / target - 1) < .03f && depth < 3);
  }
  // Bending the knee stretches the front of the thigh and shortens the back.
  leg.solve(knee(0), Level::full);
  const float front = leg.shapes()[2].length, back = leg.shapes()[11].length;
  leg.solve(knee(1.5f), Level::full);
  assert(leg.shapes()[2].length > front + 15 && leg.shapes()[11].length < back - 15);

  // The same input gives the same result: nothing is remembered between frames.
  const auto once = leg.shapes()[0].radius;
  leg.solve(knee(.3f), Level::full); leg.solve(knee(1.5f), Level::full);
  assert(once == leg.shapes()[0].radius);

  // Levels: farther away means fewer sections, and at last none.
  assert(level_for(2) == Level::full && level_for(.5f) == Level::reduced && level_for(.2f) == Level::coarse && level_for(.02f) == Level::skinning);
  for (const auto level : {Level::reduced, Level::coarse}) {
    leg.solve(knee(1.2f), level);
    for (const auto& a : leg.shapes()) assert(a.volume > .75f * a.target && a.volume < 1.2f * a.target);
  }

  // Another creature is another table: two muscles that want the same place, inside a round skin.
  Body worm;
  worm.muscles = {{"left", 90000, {{0, {-8, 0, 0}}, {0, {-6, 100, 0}}, {0, {-8, 200, 0}}}, .02f, .02f},
                  {"right", 45000, {{0, {8, 0, 0}}, {0, {6, 100, 0}}, {0, {8, 200, 0}}}, .02f, .02f}};
  std::vector<float> skin, normals; std::vector<int> tri;
  constexpr int rows = 25, around = 32;
  for (int i = 0; i < rows; ++i)
    for (int j = 0; j < around; ++j) {
      const float t = 6.2831853f * j / around;
      for (const float x : {30 * std::cos(t), 200.f * i / (rows - 1), 30 * std::sin(t)}) skin.push_back(x);
      for (const float x : {std::cos(t), 0.f, std::sin(t)}) normals.push_back(x);
      if (i + 1 < rows) {
        const int a = i * around + j, b = i * around + (j + 1) % around;
        for (const int k : {a, a + around, b, b, a + around, b + around}) tri.push_back(k);
      }
    }
  Solver solver(worm);
  const std::vector<Pose> still(1);
  solver.pack(still, skin, tri, 4);
  assert(deepest(solver) < .5f && solver.shapes()[0].target > solver.shapes()[1].target);
  const auto link = solver.bind(skin, tri);
  auto moved = skin;
  solver.cover(link, moved, normals);
  for (std::size_t i = 0; i < skin.size(); ++i) assert(std::abs(moved[i] - skin[i]) < .01f);  // rest stays rest
  solver.solve(still, Level::full, {1.3f, 1});
  solver.cover(link, moved = skin, normals);
  const int middle = (rows / 2) * around;                       // the skin follows larger muscles
  assert(std::hypot(moved[3 * middle], moved[3 * middle + 2]) > 30.5f);
  std::puts("living body: bones, muscles, fascia and skin hold");
}
