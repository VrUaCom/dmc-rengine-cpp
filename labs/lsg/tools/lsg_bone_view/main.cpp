// Writes the skeleton for bone_view/index.html: the formulas of the bones as they are, and a few poses of their joints.
//   lsg_bone_view asg/ada.json body/ada.bones asg/skeleton.json > bone_view/bones.js
#include "../../tests/real_poses.hpp"
#include "rengine/lsg/bone_shape.hpp"
#include "rengine/lsg/breath.hpp"

#include <array>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

using namespace rengine::lsg::living;
namespace {
std::string file(const char* name) {
  std::ifstream in(name, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
template <class T> std::vector<T> numbers(const std::string& s, const char* key) {
  std::vector<T> out;
  const auto at = s.find("\"" + std::string(key) + "\"");
  if (at == std::string::npos) return out;
  for (const char* p = s.c_str() + s.find('[', at) + 1; *p && *p != ']';) {
    if (*p == ',' || *p == ' ' || *p == '[') { ++p; continue; }
    char* end{}; const double v = std::strtod(p, &end);
    if (end == p) break;
    out.push_back(static_cast<T>(v)); p = end;
  }
  return out;
}
std::string base64(const std::uint8_t* p, std::size_t n) {
  static const char* a = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  for (std::size_t i = 0; i < n; i += 3) {
    const unsigned v = static_cast<unsigned>(p[i]) << 16 | (i + 1 < n ? static_cast<unsigned>(p[i + 1]) << 8 : 0u) | (i + 2 < n ? p[i + 2] : 0u);
    out += a[v >> 18]; out += a[v >> 12 & 63]; out += i + 1 < n ? a[v >> 6 & 63] : '='; out += i + 2 < n ? a[v & 63] : '=';
  }
  return out;
}
// "id":"x","name":"y" in skeleton.json
std::string title(const std::string& json, std::string name) {
  static const std::map<std::string, std::string> soft{
      {"eyeL", "Очне яблуко · Л"}, {"thyroid", "Щитоподібний хрящ"}, {"cricoid", "Перснеподібний хрящ"}, {"windpipe 1", "Трахея, верх"}, {"windpipe 2", "Трахея, середина"},
      {"windpipe 3", "Трахея, низ"}, {"meniscus1L", "Присередній меніск · Л"}, {"meniscus2L", "Бічний меніск · Л"}, {"sesam1L", "Сесамоподібна кістка 1 · Л"},
      {"sesam2L", "Сесамоподібна кістка 2 · Л"}, {"malleusL", "Молоточок · Л"}, {"incusL", "Коваделко · Л"}, {"stapesL", "Стремінце · Л"}};
  const auto left = [&](const std::string& n) {
    if (const auto f = soft.find(n); f != soft.end()) return f->second;
    const std::string key = "\"id\":\"" + n + "\",\"name\":\"";
    const auto at = json.find(key);
    return at == std::string::npos ? std::string{} : json.substr(at + key.size(), json.find('"', at + key.size()) - at - key.size());
  };
  if (auto t = left(name); !t.empty()) return t;
  if (name.empty() || name.back() != 'R') return name;
  name.back() = 'L';
  auto t = left(name);
  const std::string l = "Л";
  if (t.size() > l.size() && t.ends_with(l)) t.replace(t.size() - l.size(), l.size(), "П");
  return t;
}
// How the page groups and colours the bones.
const char* kind(Part part) {
  if (of_skull(part)) return "skull";
  switch (part) { case Part::eye: return "eye"; case Part::ear_bone: return "ear"; case Part::throat: return "throat"; case Part::meniscus: return "knee"; default: return "bone"; }
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 4) { std::fprintf(stderr, "lsg_bone_view body.json body.bones skeleton.json\n"); return 2; }
  const auto json = file(argv[1]), raw = file(argv[2]), names = file(argv[3]);
  Solver body(whole_body(read_bones({reinterpret_cast<const std::uint8_t*>(raw.data()), raw.size()})));
  body.pack(std::vector<Pose>(kBodyJoints), numbers<float>(json, "v"), numbers<int>(json, "tri"), 12);   // moves bones into the skin

  // The right side uses the numbers of the left one, so every formula is stored once.
  std::map<std::vector<std::int8_t>, int> known;
  std::vector<std::uint8_t> bytes;
  std::string bones, grids;
  char line[1024];
  for (const auto& b : body.body().bones) {
    if (b.role.part == Part::chest_wall) continue;
    const auto [at, fresh] = known.emplace(b.numbers, static_cast<int>(known.size()));
    if (fresh) {
      std::snprintf(line, sizeof line, "%s[%d,%d,%d,%zu]", grids.empty() ? "" : ",", b.size[0], b.size[1], b.size[2], bytes.size());
      grids += line;
      for (const std::int8_t v : b.numbers) bytes.push_back(static_cast<std::uint8_t>(v));
    }
    const auto f = [](float v) { return static_cast<double>(v); };
    std::snprintf(line, sizeof line, "%s{\"id\":\"%s\",\"name\":\"%s\",\"seg\":\"%s\",\"grid\":%d,\"joint\":%d,\"middle\":[%.4f,%.4f,%.4f],\"axes\":[%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f],\"corner\":[%.4f,%.4f,%.4f],\"cell\":%.5f,\"band\":%.5f,\"step\":%.7f,\"volume\":%.0f}",
                  bones.empty() ? "" : ",\n", b.name.c_str(), title(names, b.name).c_str(), kind(b.role.part), at->second, b.joint, f(b.middle.x), f(b.middle.y), f(b.middle.z),
                  f(b.axes[0].x), f(b.axes[0].y), f(b.axes[0].z), f(b.axes[1].x), f(b.axes[1].y), f(b.axes[1].z), f(b.axes[2].x), f(b.axes[2].y), f(b.axes[2].z),
                  f(b.corner.x), f(b.corner.y), f(b.corner.z), f(b.cell), f(b.band), f(b.step), f(bone_volume(b)));
    bones += line;
  }

  // A full breath: every bone that moves turns about its middle (axis times angle) and goes on by so many mm.
  std::string breath;
  const Give full = Breath(body.body()).at(1);
  for (std::size_t i = 0; i < full.bones.size(); ++i) {
    const auto& b = body.body().bones[i]; const auto& p = full.bones[i];
    if (b.role.part == Part::chest_wall) continue;
    const Vec away = real::minus(real::sum(real::turned(p, b.middle), p.move), b.middle);
    Vec turn{p.row[2].y - p.row[1].z, p.row[0].z - p.row[2].x, p.row[1].x - p.row[0].y};
    const float s = .5f * std::sqrt(real::dot(turn, turn));
    if (s < 1e-5f && real::dot(away, away) < 1e-6f) continue;
    turn = real::scaled(turn, s > 1e-5f ? .5f * std::asin(std::min(1.f, s)) / s : 0.f);
    std::snprintf(line, sizeof line, "%s\"%s\":[%.5f,%.5f,%.5f,%.3f,%.3f,%.3f]", breath.empty() ? "" : ",", b.name.c_str(), static_cast<double>(turn.x), static_cast<double>(turn.y), static_cast<double>(turn.z),
                  static_cast<double>(away.x), static_cast<double>(away.y), static_cast<double>(away.z));
    breath += line;
  }

  // The axes of the long bones, for the page to change their length and thickness as LongBone does.
  std::string limbs;
  for (const auto& b : body.body().bones) {
    if (b.name != "femL" && b.name != "tibL" && b.name != "fibL" && b.name != "hL" && b.name != "ulL" && b.name != "radL") continue;
    const LongBone shape(b);
    limbs += (limbs.empty() ? "\"" : ",\n\"") + b.name + "\":{\"axis\":[";
    for (const Vec v : shape.axis()) { std::snprintf(line, sizeof line, "%s%.6f,%.6f,%.6f", limbs.back() == '[' ? "" : ",", static_cast<double>(v.x), static_cast<double>(v.y), static_cast<double>(v.z)); limbs += line; }
    std::snprintf(line, sizeof line, "],\"length\":%.4f,\"rings\":[", static_cast<double>(shape.length())); limbs += line;
    for (const auto& r : shape.rings()) { std::snprintf(line, sizeof line, "%s%.4f,%.4f,%.4f", limbs.back() == '[' ? "" : ",", static_cast<double>(r.x), static_cast<double>(r.y), static_cast<double>(r.wave[0])); limbs += line; }
    limbs += "]}";
  }

  // Every pose as a way from standing: kFrames steps, 12 numbers for each joint.
  constexpr int kFrames = 21;
  std::vector<float> frames;
  std::string poses;
  const Vec upper = real::unit({168, -184, 3}), lower = real::unit({118, -129, 147});
  const auto mix = [](Vec a, Vec b, float t) { return real::unit(real::sum(real::scaled(a, 1 - t), real::scaled(real::unit(b), t))); };
  for (const auto& act : real::acts()) {
    poses += (poses.empty() ? "\"" : ",\"") + act.name + "\"";
    for (int k = 0; k < kFrames; ++k) {
      const float t = static_cast<float>(k) / (kFrames - 1);
      auto a = act;
      for (float* v : {&a.pitch, &a.loin, &a.chest, &a.neck}) *v *= t;
      for (real::Leg* leg : {&a.left, &a.right}) for (float* v : {&leg->hip, &leg->open, &leg->knee, &leg->ankle, &leg->toes}) *v *= t;
      a.arms = {mix(upper, act.arms.upper, t), mix(lower, act.arms.lower, t), real::scaled(act.arms.wrist, t)};
      for (const auto& p : whole_body_poses(real::stand(a)))
        for (const float v : {p.row[0].x, p.row[0].y, p.row[0].z, p.move.x, p.row[1].x, p.row[1].y, p.row[1].z, p.move.y, p.row[2].x, p.row[2].y, p.row[2].z, p.move.z}) frames.push_back(v);
    }
  }
  std::printf("// Made by tools/lsg_bone_view. Bones adapted from BodyParts3D, (c) The Database Center for Life Science, CC BY 4.0\n");
  std::printf("window.SKELETON={\"joints\":%d,\"frames\":%d,\"poses\":[%s],\n\"grids\":[%s],\n\"bones\":[%s],\n\"limbs\":{%s},\n\"breath\":{%s},\n\"motion\":\"%s\",\n\"numbers\":\"%s\"};\n", kBodyJoints, kFrames, poses.c_str(), grids.c_str(), bones.c_str(), limbs.c_str(), breath.c_str(),
              base64(reinterpret_cast<const std::uint8_t*>(frames.data()), frames.size() * 4).c_str(), base64(bytes.data(), bytes.size()).c_str());
  std::fprintf(stderr, "%zu formulas, %zu numbers\n", known.size(), bytes.size());
}
