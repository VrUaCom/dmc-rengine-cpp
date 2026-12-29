#include "body_checks.hpp"
#include "real_poses.hpp"
#include <cassert>
#include "rengine/lsg/bone_shape.hpp"
#include <chrono>
#include <map>
#include <utility>
#include <cstdint>
#include <stdexcept>

// One way in: a body grows from a genome, and every picture of it comes from frame().
using namespace rengine::lsg::living;
using namespace checks;
namespace dna = rengine::lsg::dna;
using dna::GeneId;

namespace {
template <class F> bool refused(F f) { try { f(); } catch (const std::invalid_argument&) { return true; } return false; }
std::vector<float> skin(const Frame& f) { return {f.skin.begin(), f.skin.end()}; }
float furthest(const std::vector<float>& a, const std::vector<float>& b) {
  float most = 0;
  for (std::size_t i = 0; i < a.size(); ++i) most = std::max(most, std::abs(a[i] - b[i]));
  return most;
}
}  // namespace

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IOLBF, 1024);                        // what was measured is seen even when a check fails
  if (argc < 4) return 2;
  // A number after the three files runs one of the six parts alone.
  const int only = argc > 4 ? std::atoi(argv[4]) : -1;
  const auto part = [&](int k) { return only < 0 || only == k; };
  const Scan good = scan(argv[1], argv[2], argv[3]);
  if (part(0)) {                                                     // a scan that does not fit together is refused, whatever part is wrong
    const auto wrong = [&](auto change) { Scan s = good; change(s); return refused([&] { (void)Stock(s); }); };
    assert(wrong([](Scan& s) { s.skin.pop_back(); }) && wrong([](Scan& s) { s.triangles[5] = static_cast<int>(s.skin.size() / 3); }) && wrong([](Scan& s) { s.triangles[5] = -1; }));
    assert(wrong([](Scan& s) { s.index[7] = 70; }) && wrong([](Scan& s) { s.weight[8] += .5f; }) && wrong([](Scan& s) { s.weight.pop_back(); }) && wrong([](Scan& s) { s.fat = 0; }));
    for (const char* text : {"", "{}", "{\"v\":[1,2", "{\"v\":[1,x,3],\"tri\":[0,0,0]}", "{\"v\":3,\"tri\":[0]}", "{\"v\":[],\"tri\":[]}"}) {
      const auto bones = file(argv[2]);
      assert(refused([&] { (void)read_scan(text, {reinterpret_cast<const std::uint8_t*>(bones.data()), bones.size()}, {}); }));
    }
  }

  const auto stock = std::make_shared<const Stock>(good);
  const Scan& full = stock->scan();                                 // with the finer triangles
  const auto& tri = full.triangles;
  const dna::Genome usual(dna::human());
  auto body = grow(stock, usual);
  assert(refused([&] { (void)grow(nullptr, usual); }) && body.change(usual) == Change::none);
  const auto rig = real::stand(real::acts().back());

  // frame() is the layers in their order: the same numbers as by hand.
  if (part(0)) {
    Solver solver(stock->usual());
    solver.pack(std::vector<Pose>(kBodyJoints), full.skin, tri, full.fat);
    const auto link = solver.bind(full.skin, tri);
    auto joints = whole_body_skin(full.skin, tri, full.index, full.weight);
    whole_body_flesh(joints, solver.body());
    const Breath breath(solver.body());
    const auto poses = whole_body_poses(rig);
    std::vector<float> x(full.skin.size());
    joints.pose(poses, x, breath.reach(full.skin, full.index, full.weight), .6f);
    solver.move(breath.at(.6f));
    solver.span(link, x, poses);
    solver.fold(link, x);
    solver.solve(poses, Level::full, {}, breath.tension(.6f, 1), {}, {.path = true});
    solver.string(link, x, poses);
    const auto normals = skin_normals(x, tri);
    solver.solve(poses, Level::full, {}, breath.tension(.6f, 1), {}, {&link, x});
    solver.cover(link, x, normals); solver.tighten(link, x); solver.string(link, x, poses); solver.contact(link, x); solver.span(link, x, poses); solver.string(link, x, poses); solver.enclose(link, x);
    const auto now = body.frame({.joints = rig, .breath = Breathing{.6f, 1}});
    assert(skin(now) == x);
    assert(now.muscles.size() == body.body().muscles.size() && now.joints.size() == static_cast<std::size_t>(kBodyJoints) && now.bones.size() == body.body().bones.size());
    assert(now.muscles[10].radius == solver.shapes()[10].radius);
  }
  // A still picture remembers nothing.
  const auto still = skin(body.frame());
  if (part(0)) { (void)body.frame({.joints = rig}); assert(skin(body.frame()) == still); }

  // Level by level the picture stays near; the last one has no muscles, and its bones still stand where they should.
  const auto lunge = skin(body.frame({.joints = rig}));
  if (part(0)) for (const auto level : {Level::reduced, Level::coarse, Level::skinning}) {
    const auto now = body.frame({.joints = rig, .level = level});
    double sum = 0;
    for (std::size_t i = 0; i < lunge.size(); ++i) { assert(std::isfinite(now.skin[i])); sum += std::abs(static_cast<double>(now.skin[i] - lunge[i])); }
    std::printf("level %d: %.2f mm from the full one\n", static_cast<int>(level), sum / static_cast<double>(lunge.size()));
    assert(sum / static_cast<double>(lunge.size()) < 6 && now.muscles.empty() == (level == Level::skinning) && now.bones.size() == body.body().bones.size());
  }

  // Much fat under the skin and a breast that keeps its form: the belly stays round up to the crease between them, and the crease is not torn.
  if (part(0)) {
    const auto look = [&](float fat) {
      auto genome = body.genome();
      genome.set(GeneId::fat_size, fat);
      (void)body.change(genome);
      const auto now = body.frame();
      const auto at = [&](int v) { const std::size_t i = 3 * static_cast<std::size_t>(v); return Vec{now.skin[i], now.skin[i + 1], now.skin[i + 2]}; };
      std::map<std::pair<int, int>, Vec> sides;                      // the way each face looks, by its edges
      int torn = 0;
      for (std::size_t t = 0; t + 2 < now.triangles.size(); t += 3) {
        const Vec a = at(now.triangles[t]), b = at(now.triangles[t + 1]), c = at(now.triangles[t + 2]);
        const Vec u{b.x - a.x, b.y - a.y, b.z - a.z}, w{c.x - a.x, c.y - a.y, c.z - a.z};
        Vec n{u.y * w.z - u.z * w.y, u.z * w.x - u.x * w.z, u.x * w.y - u.y * w.x};
        const float l = std::max(1e-6f, std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z)); n = {n.x / l, n.y / l, n.z / l};
        for (std::size_t k = 0; k < 3; ++k) {
          const int p = now.triangles[t + k], q = now.triangles[t + (k + 1) % 3];
          const auto [other, first] = sides.try_emplace({std::min(p, q), std::max(p, q)}, n);
          const Vec m = at(p);
          if (!first && other->second.x * n.x + other->second.y * n.y + other->second.z * n.z < .2f && m.y > 1050 && m.y < 1250 && m.z > 0 && std::abs(m.x) < 200) ++torn;
        }
      }
      float high = -1e9f, low = 1e9f;                                // how far the belly stands out, from 20 to 60 mm under the crease
      for (std::size_t i = 0; i < now.skin.size(); i += 3)
        if (std::abs(now.skin[i] - 80) < 12 && now.skin[i + 1] > 1090 && now.skin[i + 1] < 1135 && now.skin[i + 2] > 0) { high = std::max(high, now.skin[i + 2]); low = std::min(low, now.skin[i + 2]); }
      return std::pair{torn, high - low};
    };
    const auto usual = look(1), heavy = look(3);
    std::fprintf(stderr, "crease under the breast: %d edges torn, %d with much fat; the belly under it within %.0f and %.0f mm\n", usual.first, heavy.first, usual.second, heavy.second);
    assert(usual.first < 10 && heavy.first < 35);
    assert(heavy.second < usual.second + 8);
    (void)look(1);
  }

  // Motion: what is soft comes later and comes to rest; a cut leaves nothing behind.
  if (part(1)) {
    body.rest();
    const auto jump = [&](float t) { auto p = std::vector<Pose>(kRigJoints); for (auto& j : p) j.move.y = 60 * std::sin(std::min(t, .25f) * 4 * 6.2831853f); return p; };
    float most = 0, last = 0;
    for (int k = 0; k <= 45; ++k) {
      const float t = static_cast<float>(k) / 30;
      const auto p = jump(t);
      const auto now = body.frame({.joints = p, .level = Level::coarse, .dt = 1 / 30.f});
      const auto moved = skin(now);
      last = 0;
      for (std::size_t v = 0; v < moved.size(); v += 3) last = std::max(last, std::abs(moved[v + 1] - p[0].move.y - still[v + 1]));
      if (k == 0) last = 0; else most = std::max(most, last);
    }
    std::printf("a jump leaves the skin up to %.1f mm behind, %.1f in the end\n", static_cast<double>(most), static_cast<double>(last));
    const auto coarse = skin(body.frame({.level = Level::coarse}));
    (void)body.frame({.level = Level::coarse, .dt = 1 / 30.f});
    const auto shaken = skin(body.frame({.level = Level::coarse, .dt = 1 / 30.f}));
    int off = 0;                                                     // weight draws some points of the lips and of the deep folds, and nothing else
    for (std::size_t i = 0; i < shaken.size(); ++i) off += std::abs(shaken[i] - coarse[i]) > .5f;
    std::printf("standing in motion: %.1f mm at most, %d numbers over half a mm\n", static_cast<double>(furthest(shaken, coarse)), off);
    assert(off < 60 && furthest(shaken, coarse) < 2);            // more points than before the finer triangles, and none of them far
    assert(most > last + 3);

    // Another face is packed in a moment: the muscles of the head go with it, the body below stays, and the old face comes back.
    const auto before = skin(body.frame());
    dna::Genome face = usual;
    face.set(GeneId::jaw_width, 9); face.set(GeneId::nose_depth, 5); face.set(GeneId::face_length, 8); face.set(GeneId::skull_width, 1.06f); face.set(GeneId::lip_upper, 3);
    assert(body.swift(face) && body.change(face) == Change::pack);
    const auto f = body.frame();
    float head = 0, below = 0;
    for (std::size_t i = 0; i < before.size(); ++i) { const float d = std::abs(f.skin[i] - before[i]); (before[i / 3 * 3 + 1] > 1480 ? head : below) = std::max(before[i / 3 * 3 + 1] > 1480 ? head : below, d); }
    float got = 0, target = 0;
    for (const auto& m : f.muscles) { got += std::min(m.volume, m.target); target += m.target; }
    std::printf("another face: the head moves %.1f mm, the body %.2f, %.1f %% of the muscle\n", static_cast<double>(head), static_cast<double>(below), 100 * static_cast<double>(got / target));
    assert(head > 6 && below < 1.5f && got > .98f * target && muscle_outside(body.solver(), skin(f), tri) == 0);
    face.set(GeneId::neck_length, 1.05f);
    assert(!body.swift(face));
    assert(body.change(usual) == Change::pack);
    // It is packed from where it is, so the deep muscles of the nape may settle a little otherwise. No eye sees that.
    const auto again = skin(body.frame());
    int other = 0;
    for (std::size_t i = 0; i < again.size(); ++i) other += std::abs(again[i] - before[i]) > .1f;
    std::printf("the usual face again: %.2f mm off at most, %d numbers over a tenth\n", static_cast<double>(furthest(again, before)), other);
    assert(other < 80 && furthest(again, before) < .8f);
  }

  // Another motion than of this body is refused.
  const std::vector<Pose> few(3);
  const std::vector<float> tight(5, 1);
  auto nowhere = rig; nowhere[4].move.x = NAN;
  assert(refused([&] { (void)body.frame({.joints = few}); }) && refused([&] { (void)body.frame({.tension = tight}); }) && refused([&] { (void)body.frame({.joints = nowhere}); }) && refused([&] { (void)body.frame({.dt = NAN}); }));

  // Change: what is seen at once is quick, what moves bones packs again, and both end where a newly grown body does.
  const auto seconds = [](auto f) { const auto from = std::chrono::steady_clock::now(); f(); return std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count(); };
  dna::Genome soft = usual;
  soft.set(GeneId::fat_size, 1.8f); soft.set(GeneId::skin_tension, .5f); soft.set(GeneId::breath_chest, .4f);
  if (part(2)) {
    const double quick = seconds([&] { assert(body.change(soft) == Change::frame); });
    const auto fuller = skin(body.frame({.breath = Breathing{.5f, 0}}));
    std::printf("changed at once in %.3f s\n", quick);
    assert(inside_volume(fuller, tri) > 1.02f * inside_volume(still, tri) && muscle_outside(body.solver(), fuller, tri) == 0);
    assert(skin(grow(stock, soft).frame({.breath = Breathing{.5f, 0}})) == fuller);
  }
  dna::Genome tall = soft;
  tall.set(GeneId::thigh_length, 1.1f); tall.set(GeneId::shank_length, 1.1f); tall.set(GeneId::chest_width, 1.1f); tall.set(GeneId::fat_inner, .4f);
  if (part(3)) {
    (void)body.change(soft);
    const double slow = seconds([&] { assert(body.change(tall) == Change::pack); });
    const auto higher = skin(body.frame());
    const auto height = [](const std::vector<float>& x) {
      float low = x[1], high = x[1];
      for (std::size_t v = 1; v < x.size(); v += 3) { low = std::min(low, x[v]); high = std::max(high, x[v]); }
      return high - low;
    };
    const float taller = height(higher) - height(still);
    std::printf("packed again in %.1f s; %.0f mm taller\n", slow, static_cast<double>(taller));
    assert(taller > 60 && taller < 110 && muscle_outside(body.solver(), higher, tri) == 0 && body.genome() == tall);
    assert(skin(grow(stock, tall).frame()) == higher);
  }
  if (part(4)) {
    // And back: nothing of the other body is left. A moved body is the same body.
    assert(body.change(tall) == Change::pack);
    (void)body.frame({.joints = rig});
    assert(body.change(usual) == Change::pack);
    Living moved = std::move(body);
    assert(skin(moved.frame()) == still);
    // An engine may run the work in any order, also while it packs.
    const Solver::Each backwards = [](int jobs, const std::function<void(int)>& work) { for (int i = jobs; i-- > 0;) work(i); };
    assert(skin(grow(stock, usual, backwards).frame({.joints = rig})) == lunge);
  }
  if (part(5)) {
    // The same body after it was saved, to the last bit, also when it changes.
    const auto bytes = body.save();
    Living woken = wake(stock, bytes);
    std::printf("saved in %zu bytes\n", bytes.size());
    assert(bytes.size() < 900000 && woken.save() == bytes && woken.genome() == usual);
    assert(skin(woken.frame()) == still && skin(woken.frame({.joints = rig})) == lunge);
    // Without the skin the bones are the same. The muscles are those that the skin has not yet pressed in, and no less of them.
    const auto flesh = [&](bool dressed) {
      double sum = 0; std::vector<float> bones;
      const auto f = woken.frame({.joints = rig, .skin = dressed});
      for (const auto& m : f.muscles) sum += static_cast<double>(m.volume);
      for (const auto& p : f.bones) bones.insert(bones.end(), {p.row[0].x, p.row[1].y, p.row[2].z, p.move.x, p.move.y, p.move.z});
      return std::pair(sum, bones);
    };
    // Arms lifted almost overhead: a muscle pressed on its bone and its neighbours gets thicker, never smaller.
    {
      std::vector<Pose> lifted(kRigJoints);
      for (const int joint : {4, 5, 9, 10}) {
        const float side = joint < 8 ? 1.f : -1.f, x = side * 164, y = 1390;
        lifted[static_cast<std::size_t>(joint)] = {{Vec{0, -side, 0}, Vec{side, 0, 0}, Vec{0, 0, 1}}, Vec{x + side * y, y - side * x, 0}};
      }
      for (const auto level : {Level::full, Level::reduced}) {
        const auto f = woken.frame({.joints = lifted, .level = level, .skin = false});
        for (std::size_t m = 0; m < f.muscles.size(); ++m) {
          if (!woken.body().muscles[m].name.starts_with("deltoid")) continue;
          const float share = f.muscles[m].volume / f.muscles[m].target;
          std::printf("%s, arm up: %.0f %%\n", woken.body().muscles[m].name.c_str(), static_cast<double>(100 * share));
          assert(share > (level == Level::full ? .93f : .65f) && share < 1.1f);
          if (woken.body().muscles[m].name.starts_with("deltoid middle")) assert(share > .93f);
        }
      }
    }
    const auto bare = flesh(false), dressed = flesh(true);
    std::printf("muscles: %.0f cm3 bare, %.0f under the skin\n", bare.first / 1000, dressed.first / 1000);
    assert(bare.second == dressed.second && bare.first > .999 * dressed.first && bare.first < 1.03 * dressed.first && flesh(false) == bare);
    assert(woken.change(soft) == Change::frame && body.change(soft) == Change::frame && skin(woken.frame()) == skin(body.frame()));
    const auto softer = woken.save();
    assert(wake(stock, softer).genome() == soft);
    for (const std::size_t at : {std::size_t{0}, std::size_t{9}, bytes.size() / 2, bytes.size() - 1}) {
      auto bad = bytes; bad[at] ^= 4;
      assert(refused([&] { (void)wake(stock, bad); }));
    }
    for (const std::size_t left : {std::size_t{0}, std::size_t{20}, bytes.size() - 5}) assert(refused([&] { (void)wake(stock, std::span(bytes).first(left)); }));
    // Every bone as a closed surface with the volume of its formula; flat faces cut a little off the thin ones.
    double all = 0, meant = 0;
    for (const auto& b : stock->usual().bones) {
      const auto s = bone_surface(b, std::min(3.5f, .6f * b.cell));
      std::map<std::pair<int, int>, int> edges;
      for (std::size_t t = 0; t < s.triangles.size(); t += 3) for (std::size_t k = 0; k < 3; ++k) {
        const int a = s.triangles[t + k], c = s.triangles[t + (k + 1) % 3];
        ++edges[{a, c}]; --edges[{c, a}];
      }
      for (const auto& e : edges) assert(e.second == 0);
      const double v = static_cast<double>(inside_volume(s.points, s.triangles)), q = static_cast<double>(bone_volume(b));
      if (q > 3000) assert(std::abs(v / q - 1) < .08);
      all += v; meant += q;
    }
    std::printf("bones as surfaces: %.0f of %.0f cm3\n", all / 1000, meant / 1000);
    assert(std::abs(all / meant - 1) < .02);
  }
  std::puts("living: one body, one way in, one picture");
}
