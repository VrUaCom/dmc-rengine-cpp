#include "rengine/lsg/living_body.hpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

// Roles instead of names: every bone of a scan has its own, and a body with a bone missing is refused by its role.
using namespace rengine::lsg::living;
namespace {
std::vector<Bone> scan(const char* name) {
  std::ifstream in(name, std::ios::binary);
  const std::vector<char> raw{std::istreambuf_iterator<char>(in), {}};
  return read_bones({reinterpret_cast<const std::uint8_t*>(raw.data()), raw.size()});
}
template <class Work> std::string refused(Work work) { try { work(); } catch (const std::invalid_argument& e) { return e.what(); } return {}; }
void all_different(const std::vector<Bone>& bones) {
  for (std::size_t a = 0; a < bones.size(); ++a) for (std::size_t b = 0; b < a; ++b)
    if (bones[a].role == bones[b].role) { std::printf("%s and %s are both %s\n", bones[a].name.c_str(), bones[b].name.c_str(), words(bones[a].role).c_str()); assert(false); }
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  assert(role_of("rib2L") == left(Part::rib, 2) && role_of("sp23") == middle(Part::vertebra, 23) && role_of("sphen").part == Part::skull && role_of("scaphL").part == Part::carpal);
  assert(role_of("scR") == other_side(left(Part::blade)) && role_of("f01L") == left(Part::finger, 0, 1) && role_of("toe52L") == left(Part::toe, 4, 2) && role_of("mt1L") == left(Part::metatarsal));
  assert(words(left(Part::rib, 8)) == "rib 9, left");
  for (const char* odd : {"", "L", "rib", "ribL", "rib-1L", "f0L", "tail1", "sp1x"}) assert(!refused([&] { (void)role_of(odd); }).empty());

  const auto ada = scan(argv[1]), male = scan(argv[2]);
  for (const auto* bones : {&ada, &male}) { all_different(*bones); check_plan(kHumanPlan, *bones); }
  const Body body = whole_body(ada);
  for (const auto& b : body.bones) assert(b.role.part != Part::none && (b.role.flank == Flank::middle || find_bone(body.bones, other_side(b.role))));
  all_different(body.bones);

  // Names mean nothing: with others the same body grows.
  auto nameless = ada;
  for (std::size_t i = 0; i < nameless.size(); ++i) nameless[i].name = "bone " + std::to_string(i);
  const Body same = whole_body(nameless);
  assert(same.bones.size() == body.bones.size() && same.muscles.size() == body.muscles.size());
  for (std::size_t i = 0; i < body.bones.size(); ++i) assert(same.bones[i].role == body.bones[i].role && same.bones[i].joint == body.bones[i].joint && same.bones[i].numbers == body.bones[i].numbers);
  for (std::size_t m = 0; m < body.muscles.size(); ++m) for (std::size_t p = 0; p < body.muscles[m].path.size(); ++p) {
    const auto &a = body.muscles[m].path[p], &b = same.muscles[m].path[p];
    assert(a.joint == b.joint && a.rest.x == b.rest.x && a.rest.y == b.rest.y && a.rest.z == b.rest.z);
  }

  // A bone less or a bone more than the plan is said aloud.
  for (const Role gone : {left(Part::rib, 8), middle(Part::vertebra, 3), left(Part::femur), middle(Part::breastbone), left(Part::toe, 1, 1)}) {
    auto fewer = ada;
    std::erase_if(fewer, [&](const Bone& b) { return b.role == gone; });
    assert(refused([&] { (void)whole_body(fewer); }) == "the body has no " + words(gone));
  }
  auto more = ada;
  more.push_back(need_bone(ada, left(Part::rib, 11))); more.back().role.number = 12;
  assert(refused([&] { (void)whole_body(more); }) == "this kind of body has no rib 13, left");
  std::printf("%zu bones of the scan, %zu of the body, each with a role of its own\n", ada.size(), body.bones.size());
}
