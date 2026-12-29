// The face as a map of space: nothing below the neck moves, both sides alike, no mixture of genes folds it, and it can be undone.
#include "rengine/lsg/living_genome.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>

using namespace rengine::lsg;
using namespace rengine::lsg::living;

int main() {
  const Places at;
  const living::Body empty;
  const auto face = [&](const dna::Genome& g) { return Face(dna::express(g, empty).limbs.face, at); };
  const auto with = [&](dna::GeneId id, float value) { dna::Genome g(dna::human()); assert(g.set(id, value)); return face(g); };
  const auto far = [](Vec a, Vec b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); };
  using enum dna::GeneId;
  assert(face(dna::Genome(dna::human())).usual() && far(Face().skin(at.nose), at.nose) == 0);

  // Every gene does what it says, at the place it is about.
  const auto way = [&](dna::GeneId id, float value, Vec p) { const Vec q = with(id, value).skin(p); return Vec{q.x - p.x, q.y - p.y, q.z - p.z}; };
  assert(way(chin_depth, 6, at.chin).z > 5 && way(nose_depth, 6, at.nose).z > 5.5f && way(nose_length, 5, at.nose).y < -4.5f && way(face_length, 10, at.chin).y < -8);
  assert(way(eye_gap, 4, at.eye).x > 3 && way(jaw_width, 8, {54, 1561, -32}).x > 7 && way(cheekbone_width, 6, {60, 1610, -6}).x > 5 && way(brow_depth, 5, {20, 1653, 32}).z > 4.5f);
  assert(way(lip_upper, 3, {0, 1574, 46}).z > 2.5f && way(lip_lower, 3, {0, 1563, 46}).z > 2.5f && way(mouth_width, 1.2f, {24, 1569, 41}).x > 2 && way(eye_tilt, 8, {46, 1634, 28}).y > .8f);
  assert(way(skull_width, 1.1f, {70, 1660, -60}).x > 6.5f && way(skull_height, 1.1f, {0, 1740, -60}).y > 10 && way(skull_depth, 1.1f, {0, 1650, -160}).z < -7 && way(ear_out, 8, {88, 1618, -75}).x > 4);
  // What has no bone under it leaves the bone alone.
  assert(far(with(lip_upper, 3).bone({0, 1574, 40}), {0, 1574, 40}) == 0 && far(with(ear_size, 1.2f).bone({70, 1616, -70}), {70, 1616, -70}) == 0);

  std::mt19937 random(5);
  const auto between = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(random); };
  float tightest = 9, off = 0;
  for (int turn = 0; turn < 300; ++turn) {
    dna::Genome g(dna::human());
    for (const auto& gene : dna::genes()) if (gene.region == dna::Region::face) {
      const auto& r = *dna::human().range(gene.id);
      g.set(gene.id, std::clamp(r.low + between(-.3f, 1.3f) * (r.high - r.low), r.low, r.high));   // many at their ends
    }
    const Face f = face(g);
    for (int k = 0; k < 600; ++k) {
      const Vec p{between(0, 92), between(1490, 1750), between(-160, 56)};
      const Vec c = f.skin(p), m = f.skin({-p.x, p.y, p.z});
      assert(far(m, {-c.x, c.y, c.z}) < 1e-3f);
      constexpr float h = .5f;
      const Vec x = f.skin({p.x + h, p.y, p.z}), y = f.skin({p.x, p.y + h, p.z}), w = f.skin({p.x, p.y, p.z + h});
      const Vec a{x.x - c.x, x.y - c.y, x.z - c.z}, b{y.x - c.x, y.y - c.y, y.z - c.z}, d{w.x - c.x, w.y - c.y, w.z - c.z};
      tightest = std::min(tightest, (a.x * (b.y * d.z - b.z * d.y) - a.y * (b.x * d.z - b.z * d.x) + a.z * (b.x * d.y - b.y * d.x)) / (h * h * h));
      off = std::max(off, far(f.undo(f.bone(p), false), p));
    }
    const Vec low{between(0, 200), between(900, 1460), between(-160, 60)};
    assert(far(f.skin(low), low) == 0);
  }
  std::printf("the tightest place keeps %.2f of its volume, undone to %.3f mm\n", static_cast<double>(tightest), static_cast<double>(off));
  assert(tightest > .02f && off < .1f);
  return 0;
}
