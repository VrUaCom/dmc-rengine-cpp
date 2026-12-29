#include "rengine/lsg/living_body.hpp"
#include "rengine/lsg/living_genome.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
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
  assert(count == 3);
  std::ifstream file(arguments[1]);
  const std::string text{std::istreambuf_iterator<char>(file), {}};
  const auto body_skin = numbers<float>(text, "v");
  const auto body_faces = numbers<int>(text, "tri");
  assert(body_skin.size() == 3 * 13380);
  // Bones: one formula per bone, for the whole skeleton, holds the volume of the scan.
  std::ifstream stored(arguments[2], std::ios::binary);
  const std::string raw{std::istreambuf_iterator<char>(stored), {}};
  std::vector<std::uint8_t> bytes(raw.begin(), raw.end());
  const auto skeleton = read_bones(bytes);
  assert(skeleton.size() == 182);
  double formula = 0, scan = 0;
  for (const auto& b : skeleton) {
    const float v = bone_volume(b);
    formula += v; scan += b.scanned_volume;
    if (b.scanned_volume > 5000 && std::abs(v / b.scanned_volume - 1) > .08f) { std::fprintf(stderr, "%s %.0f %.0f\n", b.name.c_str(), v, b.scanned_volume); assert(false); }
  }
  std::fprintf(stderr, "skeleton: %.0f cm3, scan %.0f cm3\n", formula / 1000, scan / 1000);
  assert(std::abs(formula / scan - 1) < .02);
  // Distance and direction agree: walking against the direction by the distance reaches the surface.
  for (const auto& b : skeleton) {
    Vec out;
    const Vec p{b.middle.x + 3, b.middle.y + 2, b.middle.z + 40};
    const float d = b.distance(p, &out);
    assert(std::isfinite(d) && std::abs(std::hypot(out.x, out.y, out.z) - 1) < .01f);
    const float h = .05f, ahead = b.distance({p.x + h * out.x, p.y + h * out.y, p.z + h * out.z});
    assert(ahead > d);
  }
  // A damaged or cut file is refused, never read past its end.
  const auto refused = [](std::vector<std::uint8_t> file) { try { read_bones(file); } catch (const std::invalid_argument&) { return true; } return false; };
  auto damaged = bytes; damaged[5000] ^= 1;
  assert(refused(damaged) && refused({}) && refused({bytes.begin(), bytes.begin() + 5000}));

  Solver leg(left_leg(skeleton));

  // Finer triangles only where the table asks, without cracks, and on the same surface.
  const auto finer = refine(body_skin, body_faces, leg.body().fine);
  assert(!finer.parents.empty() && finer.triangles.size() < body_faces.size() * 13 / 10);
  std::map<std::pair<int, int>, int> uses;
  const auto borders = [&](const std::vector<int>& t) {
    uses.clear();
    for (std::size_t i = 0; i < t.size(); i += 3) for (std::size_t k = 0; k < 3; ++k) { const auto e = std::minmax(t[i + k], t[i + (k + 1) % 3]); ++uses[{e.first, e.second}]; }
    int open = 0;
    for (const auto& [e, n] : uses) open += n == 1;
    return open;
  };
  assert(borders(finer.triangles) == borders(body_faces));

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

  // Genes: each number changes its own part of the body, and the skin follows.
  {
    leg.solve(knee(0), Level::full);
    const auto link = leg.bind(body_skin, body_faces);
    std::vector<float> out(body_skin.size());                   // normals of the resting skin
    for (std::size_t t = 0; t < body_faces.size(); t += 3) {
      const auto at = [&](int k, int c) { return body_skin[static_cast<std::size_t>(3 * body_faces[t + static_cast<std::size_t>(k)] + c)]; };
      const Vec a{at(1, 0) - at(0, 0), at(1, 1) - at(0, 1), at(1, 2) - at(0, 2)}, b{at(2, 0) - at(0, 0), at(2, 1) - at(0, 1), at(2, 2) - at(0, 2)};
      const float n[3]{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
      for (int k = 0; k < 3; ++k) for (int c = 0; c < 3; ++c) out[static_cast<std::size_t>(3 * body_faces[t + static_cast<std::size_t>(k)] + c)] += n[c];
    }
    for (std::size_t v = 0; v < out.size(); v += 3) {
      const float l = std::max(1e-6f, std::hypot(out[v], out[v + 1], out[v + 2]));
      for (std::size_t c = 0; c < 3; ++c) out[v + c] /= l;
    }
    namespace dna = rengine::lsg::dna;
    dna::Genome genome(dna::human());
    const auto fat_over_skin = [&] {                             // mean fat with the present genes
      const auto grown = dna::express(genome, leg.body());
      const auto genes = grown.genes();
      leg.solve(knee(0), Level::full, genes);
      auto now = body_skin;
      leg.cover(link, now, out, genes);
      double sum = 0; int n = 0;
      for (std::size_t v = 0; v < link.hold.size(); ++v)
        if (link.hold[v] > .9f) { sum += leg.distance({now[3 * v], now[3 * v + 1], now[3 * v + 2]}); ++n; }
      assert(n > 300);
      return sum / n;
    };
    const auto cut = [&](const char* name) {
      for (std::size_t m = 0; m < leg.body().muscles.size(); ++m) if (std::string(name) == leg.body().muscles[m].name) return leg.shapes()[m].volume;
      return 0.f;
    };
    const double normal = fat_over_skin();
    const float front = cut("rectus femoris"), calf = cut("soleus");
    genome.set(dna::GeneId::fat_size, .5f);
    const double lean = fat_over_skin();
    genome.set(dna::GeneId::fat_size, 2);
    const double thick = fat_over_skin();
    std::fprintf(stderr, "fat: %.1f mm lean, %.1f normal, %.1f thick\n", lean, normal, thick);
    // The layer under the skin halves and doubles; the fat in the grooves between the muscles stays.
    assert(std::abs((thick - normal) / (normal - lean) - 2) < .15);
    assert(lean < .7 * normal && thick > 1.6 * normal);
    genome.set(dna::GeneId::fat_size, 1);
    // Skin: the tauter it is drawn, the less of it there is over the same body.
    const auto area = [&](float tension) {
      genome.set(dna::GeneId::skin_tension, tension);
      const auto grown = dna::express(genome, leg.body());
      leg.solve(knee(0), Level::full, grown.genes());
      auto now = body_skin;
      leg.cover(link, now, out, grown.genes()); leg.tighten(link, now, grown.genes());
      double sum = 0;
      for (std::size_t t = 0; t < body_faces.size(); t += 3) {
        bool held = true;
        for (std::size_t k = 0; k < 3; ++k) held = held && link.hold[static_cast<std::size_t>(body_faces[t + k])] > .9f;
        if (!held) continue;
        const auto at = [&](std::size_t k, std::size_t c) { return static_cast<double>(now[static_cast<std::size_t>(3 * body_faces[t + k]) + c]); };
        double u[3], w[3]; for (std::size_t c = 0; c < 3; ++c) { u[c] = at(1, c) - at(0, c); w[c] = at(2, c) - at(0, c); }
        sum += .5 * std::hypot(u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]);
      }
      return sum / 100;
    };
    const double loose = area(0), usual_area = area(1), taut = area(2);
    std::fprintf(stderr, "skin: %.0f cm2 loose, %.0f usual, %.0f taut\n", loose, usual_area, taut);
    assert(taut < .995 * usual_area && usual_area < 1.002 * loose);
    genome.set(dna::GeneId::skin_tension, 1);
    genome.set(dna::muscles_of(dna::Region::quadriceps), 1.4f);
    fat_over_skin();
    assert(cut("rectus femoris") > 1.25f * front && std::abs(cut("soleus") / calf - 1) < .03f);
    genome.set(dna::muscles_of(dna::Region::quadriceps), 99);                          // held inside its range
    assert(std::abs(genome.get(dna::muscles_of(dna::Region::quadriceps)) - 1.8f) < 1e-5f);
  }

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
