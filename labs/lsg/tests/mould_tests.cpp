#include "body_checks.hpp"
#include <cassert>
#include <stdexcept>
#include <string_view>

// The other body of the same plan: the table is written once, for the woman, and the man comes out of it by a mould.
using namespace rengine::lsg::living;
using namespace checks;
namespace dna = rengine::lsg::dna;

namespace {
template <class F> bool refused(F f) { try { f(); } catch (const std::invalid_argument&) { return true; } return false; }
std::span<const std::uint8_t> bytes(const std::vector<char>& f) { return {reinterpret_cast<const std::uint8_t*>(f.data()), f.size()}; }
// Both arms turned outwards about the shoulders.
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

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IOLBF, 1024);
  if (argc < 7) return 2;                                            // ada.json ada.bones ada.weights male.mould male.json male.bones
  const auto woman = stock(argv);
  const auto file_of_mould = file(argv[4]), skin = file(argv[5]), measured = file(argv[6]);
  const Mould mould(bytes(file_of_mould));
  auto broken = file_of_mould; broken[500] ^= 1;
  assert(refused([&] { (void)Mould(bytes(broken)); }) && refused([&] { (void)Mould(bytes(file_of_mould).first(900)); }) && refused([&] { (void)Mould({}); }));
  const std::string_view text(skin.data(), skin.size());
  assert(refused([&] { (void)Stock(*woman, mould, "{\"v\":[1,2,3]}", 6); }) && refused([&] { (void)Stock(*woman, mould, text, 0); }));
  const auto man = std::make_shared<const Stock>(*woman, mould, text, 6.f);
  assert(refused([&] { (void)Stock(*man, mould, text, 6); }));
  const Body& body = man->usual();
  assert(body.muscles.size() == woman->usual().muscles.size() && body.bones.size() == woman->usual().bones.size() && body.soft.empty());

  // The bones that come out of the mould are those that were measured on the man.
  float sum = 0, worst = 0; int bones = 0;
  for (const auto& real : read_bones(bytes(measured))) {
    const Bone* made = find_bone(body.bones, real.role);
    if (!made) continue;
    float off = 0; int n = 0;
    for (int i = 2; i < real.size[0] - 2; ++i) for (int j = 2; j < real.size[1] - 2; ++j) for (int k = 2; k < real.size[2] - 2; ++k) {
      const float x = real.corner.x + real.cell * static_cast<float>(i), y = real.corner.y + real.cell * static_cast<float>(j), w = real.corner.z + real.cell * static_cast<float>(k);
      Vec p{real.middle.x + real.axes[0].x * x + real.axes[1].x * y + real.axes[2].x * w, real.middle.y + real.axes[0].y * x + real.axes[1].y * y + real.axes[2].y * w,
            real.middle.z + real.axes[0].z * x + real.axes[1].z * y + real.axes[2].z * w};
      const float d = real.distance(p);
      if (std::abs(d) > .3f * real.cell) continue;
      p.z += mould.away();
      off += std::abs(made->distance(p) - d); ++n;
    }
    off /= static_cast<float>(std::max(1, n)); sum += off; worst = std::max(worst, off); ++bones;
  }
  std::printf("%d bones of the man, %.3f mm off on average, the worst %.3f mm\n", bones, static_cast<double>(sum / static_cast<float>(bones)), static_cast<double>(worst));
  assert(bones > 150 && sum < .15f * static_cast<float>(bones) && worst < .6f);
  // A pair of muscles is a pair here too.
  for (std::size_t i = 0; i < body.muscles.size(); ++i) for (const auto& m : body.muscles)
    if (m.name == body.muscles[i].name + " R") assert(std::abs(m.path.front().rest.x + body.muscles[i].path.front().rest.x) < .5f && std::abs(m.volume / body.muscles[i].volume - 1) < .02f);

  auto living = grow(man, dna::Genome(dna::human()));
  const auto& tri = man->scan().triangles;
  const auto look = [&](std::span<const Pose> rig, Level level, const char* what, float least, float deltoid) {
    const auto f = living.frame({.joints = rig, .level = level});
    const std::vector<float> x(f.skin.begin(), f.skin.end());
    float got = 0, target = 0;
    for (std::size_t m = 0; m < f.muscles.size(); ++m) {
      got += std::min(f.muscles[m].volume, f.muscles[m].target); target += f.muscles[m].target;
      if (body.muscles[m].name.starts_with("deltoid middle")) {
        std::printf("%s: %s %.0f %%\n", what, body.muscles[m].name.c_str(), 100 * static_cast<double>(f.muscles[m].volume / f.muscles[m].target));
        assert(f.muscles[m].volume > deltoid * f.muscles[m].target);
      }
    }
    std::printf("%s: %.0f of %.0f cm3 of muscle\n", what, static_cast<double>(got / 1000), static_cast<double>(target / 1000));
    assert(got > least * target && muscle_outside(living.solver(), x, tri) == 0);
  };
  look({}, Level::full, "man, standing", .99f, .97f);
  const auto up = arms_out(body.at, 90);
  look(up, Level::full, "man, arms overhead", .97f, .78f);           // the woman keeps all of it: living_tests, part 5
  look(up, Level::reduced, "man, arms overhead, reduced", .94f, .65f);

  // The skin over a raised shoulder does not come down on the bone.
  const auto f = living.frame({.joints = up, .level = Level::skinning});
  const auto& shoulder = need_bone(body.bones, left(Part::humerus));
  const Pose& arm = f.joints[static_cast<std::size_t>(shoulder.joint)];
  float close = 1e9f;
  for (std::size_t v = 0; v < f.skin.size(); v += 3) {
    const auto& rest = man->scan().skin;                             // at the elbow it lies on the bone anyway
    if (std::hypot(rest[v] - body.at.shoulder.x, rest[v + 1] - body.at.shoulder.y, rest[v + 2] - body.at.shoulder.z) > 100) continue;
    const Vec d{f.skin[v] - arm.move.x, f.skin[v + 1] - arm.move.y, f.skin[v + 2] - arm.move.z};
    close = std::min(close, shoulder.distance({arm.row[0].x * d.x + arm.row[1].x * d.y + arm.row[2].x * d.z, arm.row[0].y * d.x + arm.row[1].y * d.y + arm.row[2].y * d.z, arm.row[0].z * d.x + arm.row[1].z * d.y + arm.row[2].z * d.z}));
  }
  std::printf("skin over the raised arm: %.1f mm from the bone at the nearest\n", static_cast<double>(close));
  assert(close > 4);

  // Much larger muscles find their volume, and the body grows by it: the skin makes room for them.
  {
    const auto body_volume = [&](Living& one) { const auto g = one.frame({.level = Level::reduced}); return inside_volume(std::vector<float>(g.skin.begin(), g.skin.end()), tri) / 1000; };
    const auto before = body_volume(living);
    dna::Genome strong(dna::human());
    strong.set(dna::GeneId::muscle_size, 1.6f);
    living.change(strong);
    const auto after = body_volume(living);
    const auto g = living.frame({.level = Level::reduced});
    float got = 0, target = 0;
    for (const auto& m : g.muscles) { got += std::min(m.volume, m.target); target += m.target; }
    const auto flesh = static_cast<double>(target / 1.6f * .6f / 1000);
    std::printf("muscles of 1.6: %.0f %% of their volume, the body larger by %.0f of %.0f cm3\n", 100 * static_cast<double>(got / target), static_cast<double>(after - before), flesh);
    assert(got > .88f * target && static_cast<double>(after - before) > .7 * flesh);
    assert(muscle_outside(living.solver(), std::vector<float>(g.skin.begin(), g.skin.end()), tri) == 0);
    living.change(dna::Genome(dna::human()));
  }

  // A saved body wakes as it was, and only on its own stock.
  const auto saved = living.save();
  assert(refused([&] { (void)wake(woman, saved); }));
  auto again = wake(man, saved);
  const auto a = living.frame({.level = Level::coarse}), b = again.frame({.level = Level::coarse});
  float most = 0;
  for (std::size_t i = 0; i < a.skin.size(); ++i) most = std::max(most, std::abs(a.skin[i] - b.skin[i]));
  assert(most < .5f);
  std::puts("mould: the man grows out of the table of the woman");
}
