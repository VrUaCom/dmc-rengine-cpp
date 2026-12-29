// lsg_muscle_root_tests ada.json ada.bones ada.weights   No muscle ends in the air: its last fibres reach a bone or another muscle, and stay there when the body moves.
#include "body_checks.hpp"
#include "rengine/lsg/muscle_root.hpp"
#include "rengine/lsg/sinew.hpp"

#include <cassert>
#include <numbers>

using namespace checks;
namespace dna = rengine::lsg::dna;
namespace {
std::vector<Pose> arms_out(const Places& at, float degrees) {
  std::vector<Pose> rig(kRigJoints);
  for (const int side : {0, 1}) {
    const float a = degrees * 3.14159265f / 180 * (side ? -1.f : 1.f), c = std::cos(a), s = std::sin(a), x = at.shoulder.x * (side ? -1.f : 1.f), y = at.shoulder.y;
    Pose p;
    p.row = {{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}};
    p.move = {x - c * x + s * y, y - s * x - c * y, 0};
    rig[static_cast<std::size_t>(4 + 5 * side)] = rig[static_cast<std::size_t>(5 + 5 * side)] = p;
    for (int k = 0; k < 16; ++k) rig[static_cast<std::size_t>(36 + 16 * side + k)] = p;
  }
  return rig;
}
}  // namespace

int main(int count, char** given) {
  std::setvbuf(stdout, nullptr, _IOLBF, 1024);
  assert(count >= 4);
  const auto stock = std::make_shared<const Stock>(scan(given[1], given[2], given[3]));
  Living body = count > 4 ? [&] { const auto saved = file(given[4]); return wake(stock, {reinterpret_cast<const std::uint8_t*>(saved.data()), saved.size()}); }() : grow(stock, dna::Genome(dna::human()));
  const Body& of = body.body();
  const auto far = [](Vec a, Vec b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); };
  for (const Level level : {Level::coarse, Level::reduced}) {
    const Frame still = body.frame({.level = level, .skin = false});
    const int rays = body.solver().rays();
    const auto hold = fibres(of, still.muscles, rays);
    assert(hold.size() == of.muscles.size() * 2 * static_cast<std::size_t>(rays));
    const auto length = [&](const Frame& f) {
      const auto ends = fibre_ends(hold, f.muscles, f.bones, rays);
      std::vector<float> out(ends.size());
      for (std::size_t i = 0; i < ends.size(); ++i) {
        const std::size_t end = i / static_cast<std::size_t>(rays);
        const Shape& m = f.muscles[end / 2];
        out[i] = far(ends[i], surface_point(m, end % 2 ? static_cast<int>(m.sections.size()) - 1 : 0, static_cast<int>(i % static_cast<std::size_t>(rays)), rays));
      }
      return out;
    };
    const auto rest = length(still);
    std::size_t loose = 0, onBone = 0; float longest = 0, off = 0;
    for (std::size_t i = 0; i < hold.size(); ++i) {
      longest = std::max(longest, rest[i]);
      if (hold[i].bone >= 0) { ++onBone; off = std::max(off, std::abs(of.bones[static_cast<std::size_t>(hold[i].bone)].distance(hold[i].rest))); }
      else if (hold[i].muscle < 0) ++loose;
      if (count > 5 && i % static_cast<std::size_t>(rays) == 0 && hold[i].bone < 0 && !of.muscles[i / static_cast<std::size_t>(rays) / 2].name.ends_with(" R"))
        std::printf("%s %s -> %s %.0f mm\n", of.muscles[i / static_cast<std::size_t>(rays) / 2].name.c_str(), i / static_cast<std::size_t>(rays) % 2 ? "end" : "start", hold[i].muscle < 0 ? "nothing" : of.muscles[static_cast<std::size_t>(hold[i].muscle)].name.c_str(), rest[i]);
    }
    std::printf("%d rays: %.1f %% of the fibres on bone, %zu without a hold, the longest %.0f mm, up to %.2f mm off the bone\n", rays, 100. * static_cast<double>(onBone) / static_cast<double>(hold.size()), loose, longest, off);
    assert(loose == 0 && off < 1 && longest < 110 && onBone * 10 > hold.size() * 8);
    // Both arms go out to the side: where a fibre holds a bone, muscle and bone move as one.
    const auto joints = arms_out(of.at, 55);
    const auto posed = length(body.frame({.joints = joints, .level = level, .skin = false}));
    float stretch = 0; std::size_t worst = 0;
    for (std::size_t i = 0; i < hold.size(); ++i) if (hold[i].bone >= 0 && posed[i] - rest[i] > stretch) { stretch = posed[i] - rest[i]; worst = i / static_cast<std::size_t>(rays) / 2; }
    std::printf("  with the arms out a fibre on bone gets up to %.0f mm longer: %s\n", stretch, of.muscles[worst].name.c_str());
    assert(stretch < 40);
  }

  // The sinews: every end of a muscle has one, the muscles of the calf share theirs, and the rings hold the tendons in every pose.
  const Frame still = body.frame({.level = Level::reduced, .skin = false});
  const int rays = body.solver().rays();
  const auto all = sinews(of, still.muscles, fibres(of, still.muscles, rays), rays);
  std::array<int, 6> kinds{}; std::vector<int> held(2 * of.muscles.size());
  bool heel = false;
  for (const Sinew& s : all.list) {
    ++kinds[static_cast<std::size_t>(s.kind)];
    if (s.kind == SinewKind::tendon || s.kind == SinewKind::shared || s.kind == SinewKind::sheet) for (const int e : s.ends) ++held[static_cast<std::size_t>(e)];
    if (s.kind != SinewKind::shared) continue;
    assert(s.ends.size() > 1);
    const auto has = [&](const char* name) { return std::ranges::any_of(s.ends, [&](int e) { return e % 2 && of.muscles[static_cast<std::size_t>(e / 2)].name.starts_with(name); }); };
    heel |= has("soleus") && has("gastrocnemius");
  }
  std::printf("sinews: %d tendons, %d shared, %d sheets, %d ligaments, %d rings, %d webs\n", kinds[0], kinds[1], kinds[2], kinds[3], kinds[4], kinds[5]);
  assert(heel && kinds[3] == 8 && kinds[4] == 6 && all.rings.size() == 6 && kinds[5] > 50);
  for (std::size_t m = 0; m < of.muscles.size(); ++m) for (std::size_t end = 0; end < 2; ++end) assert(held[2 * m + end] == (of.muscles[m].cord ? 0 : 1));
  const auto there = [](const Pose& p, Vec v) {
    const auto along = [&](std::size_t r) { return p.row[r].x * v.x + p.row[r].y * v.y + p.row[r].z * v.z; };
    return Vec{along(0) + p.move.x, along(1) + p.move.y, along(2) + p.move.z};
  };
  const auto joints = arms_out(of.at, 55);
  const Frame raised = body.frame({.joints = joints, .level = Level::reduced, .skin = false});
  for (const Ring& r : all.rings) for (const Vec p : ring_places(r, raised.muscles, joints, raised.bones, rays)) assert(std::isfinite(p.x + p.y + p.z) && far(p, there(joints[static_cast<std::size_t>(r.joint)], r.middle)) < 90);
}
