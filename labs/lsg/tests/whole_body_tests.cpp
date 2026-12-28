#include "rengine/lsg/joint_skin.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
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
  }
  return whole_body_poses(p);
}
// Both arms from the resting 42 degrees up to `angle`, sideways or straight forwards.
std::vector<Pose> arms_up(float angle, bool forwards) {
  std::vector<Pose> p(kBodyJoints);
  const auto about = [](Pose now, Vec axis, float a, Vec c) {
    const float k = std::cos(a), s = std::sin(a);
    const auto turn = [&](Vec v) {
      const float along = (axis.x * v.x + axis.y * v.y + axis.z * v.z) * (1 - k);
      return Vec{v.x * k + (axis.y * v.z - axis.z * v.y) * s + axis.x * along, v.y * k + (axis.z * v.x - axis.x * v.z) * s + axis.y * along,
                 v.z * k + (axis.x * v.y - axis.y * v.x) * s + axis.z * along};
    };
    const Vec x = turn({now.row[0].x, now.row[1].x, now.row[2].x}), y = turn({now.row[0].y, now.row[1].y, now.row[2].y}), w = turn({now.row[0].z, now.row[1].z, now.row[2].z});
    const Vec m = turn({now.move.x - c.x, now.move.y - c.y, now.move.z - c.z});
    now.row = {{{x.x, y.x, w.x}, {x.y, y.y, w.y}, {x.z, y.z, w.z}}};
    now.move = {m.x + c.x, m.y + c.y, m.z + c.z};
    return now;
  };
  for (const int side : {0, 1}) {
    const float d = side ? -1.f : 1.f;
    const Vec socket{164 * d, 1390, -88};
    std::vector<int> moved{4 + 5 * side, 5 + 5 * side};
    for (int i = 0; i < 16; ++i) moved.push_back(36 + 16 * side + i);
    for (const int j : moved) {
      p[j] = about(p[j], {0, 0, d}, (forwards ? -32 : angle - 42.4f) / 57.2958f, socket);
      if (forwards) p[j] = about(p[j], {-1, 0, 0}, angle / 57.2958f, socket);
    }
  }
  return whole_body_poses(p);
}
Vec put(const Pose& p, Vec v) {
  return {p.row[0].x * v.x + p.row[0].y * v.y + p.row[0].z * v.z + p.move.x, p.row[1].x * v.x + p.row[1].y * v.y + p.row[1].z * v.z + p.move.y, p.row[2].x * v.x + p.row[2].y * v.y + p.row[2].z * v.z + p.move.z};
}
// How often a closed skin goes around a point, counted along a line. Written apart from the solver on purpose.
class Around {
public:
  Around(const std::vector<float>& x, const std::vector<int>& t) : x_(x), t_(t) {
    for (std::size_t i = 0; i < t.size(); i += 3) {
      float low[2]{1e9f, 1e9f}, high[2]{-1e9f, -1e9f};
      for (std::size_t k = 0; k < 3; ++k) for (std::size_t c = 0; c < 2; ++c) {
        const float v = x[3 * static_cast<std::size_t>(t[i + k]) + c + 1];
        low[c] = std::min(low[c], v); high[c] = std::max(high[c], v);
      }
      for (int a = cell(low[0]); a <= cell(high[0]); ++a) for (int b = cell(low[1]); b <= cell(high[1]); ++b) column_[{a, b}].push_back(i);
    }
  }
  int count(Vec p) const {
    p.y += .0021f; p.z += .0013f;
    const auto found = column_.find({cell(p.y), cell(p.z)});
    int n = 0;
    if (found != column_.end()) for (const std::size_t i : found->second) {
      double y[3], q[3], x[3], area[3];
      for (std::size_t k = 0; k < 3; ++k) { const float* v = &x_[3 * static_cast<std::size_t>(t_[i + k])]; x[k] = v[0]; y[k] = v[1] - p.y; q[k] = v[2] - p.z; }
      for (std::size_t k = 0; k < 3; ++k) area[k] = y[(k + 1) % 3] * q[(k + 2) % 3] - q[(k + 1) % 3] * y[(k + 2) % 3];
      const bool up = area[0] > 0 && area[1] > 0 && area[2] > 0, down = area[0] < 0 && area[1] < 0 && area[2] < 0;
      if ((up || down) && (area[0] * x[0] + area[1] * x[1] + area[2] * x[2]) / (area[0] + area[1] + area[2]) > p.x) n += up ? 1 : -1;
    }
    return n;
  }
private:
  static int cell(float v) { return static_cast<int>(std::floor(v / 15)); }
  const std::vector<float>& x_; const std::vector<int>& t_;
  std::map<std::pair<int, int>, std::vector<std::size_t>> column_;
};
int muscle_outside(const Solver& body, const std::vector<float>& x, const std::vector<int>& tri) {
  const Around skin(x, tri);
  int out = 0;
  for (std::size_t m = 0; m < body.shapes().size(); ++m) for (std::size_t i = 0; i < body.shapes()[m].sections.size(); ++i) for (int j = 0; j < body.rays(); ++j) {
    if (body.in_hollow(m)) continue;                                    // the tongue in the mouth
    const auto& a = body.shapes()[m];
    const auto& s = a.sections[i];
    const float t = 6.2831853f * static_cast<float>(j) / static_cast<float>(body.rays()), r = std::max(0.f, a.radius[i * static_cast<std::size_t>(body.rays()) + static_cast<std::size_t>(j)] - .3f), u = r * std::cos(t), w = r * std::sin(t);
    out += skin.count({s.centre.x + s.side.x * u + s.up.x * w, s.centre.y + s.side.y * u + s.up.y * w, s.centre.z + s.side.z * u + s.up.z * w}) < 1;
  }
  return out;
}
float inside_volume(const std::vector<float>& x, const std::vector<int>& t) {
  double sum = 0;
  for (std::size_t i = 0; i < t.size(); i += 3) {
    const float *a = &x[3 * static_cast<std::size_t>(t[i])], *b = &x[3 * static_cast<std::size_t>(t[i + 1])], *c = &x[3 * static_cast<std::size_t>(t[i + 2])];
    sum += a[0] * (b[1] * c[2] - b[2] * c[1]) + a[1] * (b[2] * c[0] - b[0] * c[2]) + a[2] * (b[0] * c[1] - b[1] * c[0]);
  }
  return static_cast<float>(sum / 6);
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
      const float out = std::hypot(q.y, q.z);                     // what is squeezed comes out a little, never sinks in
      assert(out > 89 && out < 90 * 1.16f);
    }
  }

  Solver body(whole_body(read_bones(bytes)));
  const int muscles = static_cast<int>(body.body().muscles.size());
  assert(muscles == 732 && body.body().bones.size() > 170);
  body.pack(std::vector<Pose>(kBodyJoints), skin, tri, 12);
  // Left and right are alike; the smallest muscles of the face, 1 to 3 cm3, are as fine as the 24 rays and get 1 cm3.
  for (int m = 0; m < muscles / 2; ++m) {
    const float left = body.shapes()[m].target, right = body.shapes()[m + muscles / 2].target;
    if (std::abs(left / right - 1) >= .15f && std::abs(left - right) >= 1000) std::printf("uneven: %s %.0f and %.0f\n", body.body().muscles[m].name.c_str(), static_cast<double>(left), static_cast<double>(right));
    assert(std::abs(left / right - 1) < .15f || std::abs(left - right) < 1000);
  }
  for (int v = 0; v < n; ++v) for (int m = 0; m < muscles; ++m) assert(body.muscle_distance(m, {skin[3 * v], skin[3 * v + 1], skin[3 * v + 2]}) > 0);
  // The sheets of the scalp lie on the skull and not in the room for the brain, and the tongue stays behind the teeth.
  for (int m = 0; m < muscles; ++m) {
    const auto& name = body.body().muscles[m].name;
    const auto& a = body.shapes()[m];
    if (name.starts_with("frontalis") || name.starts_with("temporalis") || name.starts_with("occipitalis"))
      for (std::size_t i = 0; i < a.sections.size(); ++i) {
        const Vec p = a.sections[i].centre, middle{0, 1672, -70};
        if (p.y < 1640) continue;
        float outside = 0;                                          // bone further out on the same line
        for (float t = 1.03f; t < 1.25f; t += .01f)
          for (std::size_t b = 0; b < body.body().bones.size(); ++b)
            if (of_skull(body.body().bones[b].role.part) && body.bone_distance(static_cast<int>(b), {middle.x + (p.x - middle.x) * t, middle.y + (p.y - middle.y) * t, middle.z + (p.z - middle.z) * t}) < -1) ++outside;
        assert(outside == 0);
      }
    if (body.in_hollow(static_cast<std::size_t>(m))) {                  // only in the head, behind teeth and lids
      const std::string_view group = body.body().muscles[m].group;
      assert(group == "throat" || group == "eyes");
      for (const auto& s : a.sections) assert(std::abs(s.centre.x) < 50 && s.centre.z < 24 && s.centre.y > 1470);
    }
    if (name.starts_with("tongue")) for (const auto& s : a.sections) assert(std::abs(s.centre.x) < 20 && s.centre.z < 20);
  }
  // The written bones have their place: cartilage and ligament under the skin, and no deeper in a scanned bone than its cover.
  int written = 0, cords = 0;
  const Around rest_skin(skin, tri);
  const auto& bones = body.body().bones;
  for (std::size_t b = 0; b < bones.size(); ++b) {
    const auto& bone = bones[b];
    if (!bone.deep) continue;
    ++written;
    assert(bone.scanned_volume > 0);
    int inside = 0; float deepest = 0;
    for (int i = 0; i < bone.size[0]; ++i) for (int j = 0; j < bone.size[1]; ++j) for (int k = 0; k < bone.size[2]; ++k) {
      const Vec p{bone.middle.x + bone.corner.x + bone.cell * static_cast<float>(i), bone.middle.y + bone.corner.y + bone.cell * static_cast<float>(j), bone.middle.z + bone.corner.z + bone.cell * static_cast<float>(k)};
      if (bone.distance(p) > 0) continue;
      ++inside;
      if (bone.role.part == Part::eye || bone.role.part == Part::ear_bone) continue;     // the eye looks out, the ear bones lie in the temporal bone
      assert(rest_skin.count(p) >= 1);
      for (std::size_t o = 0; o < bones.size(); ++o) if (o != b && !bones[o].deep && bones[o].role.part != Part::chest_wall) deepest = std::max(deepest, -body.bone_distance(static_cast<int>(o), p));
    }
    std::printf("%s: %.2f cm3, %.1f mm in bone\n", bone.name.c_str(), static_cast<double>(bone.scanned_volume) / 1000, static_cast<double>(deepest));
    assert(inside > 0 && deepest < 2.5f);
  }
  for (int m = 0; m < muscles; ++m) if (const auto& muscle = body.body().muscles[m]; muscle.cord) {
    ++cords;
    const float ratio = body.shapes()[m].volume / muscle.volume;
    std::printf("%s: %.2f of its volume\n", muscle.name.c_str(), static_cast<double>(ratio));
    assert(ratio > .6f && ratio < 1.3f);
  }
  assert(written == 17 && cords == 8);
  const auto link = body.bind(skin, tri);

  const auto poses = seated(1.45f);
  const std::vector<float> loose(static_cast<std::size_t>(muscles), .1f), hard(static_cast<std::size_t>(muscles), 1);
  const auto dress = [&](const std::vector<Pose>& p, std::span<const float> tension, std::span<const Solid> solids, Genes genes = {}) {
    std::vector<float> now(skin.size());
    joints.pose(p, now);
    body.fold(link, now);
    const auto normals = skin_normals(now, tri);
    body.solve(p, Level::full, genes, tension, solids, {&link, now});
    body.cover(link, now, normals, genes);
    body.tighten(link, now, genes);
    body.contact(link, now);
    body.enclose(link, now);
    for (const float v : now) assert(std::isfinite(v) && std::abs(v) < 3000);
    return now;
  };
  // The wide muscles are sheets, not cords: closed bands join their bundles and keep out of bone.
  const auto bands = [&] {
    int inside = 0, points = 0;
    for (const auto& band : body.joins()) {
      assert(body.body().muscles[band.first].fan == body.body().muscles[band.second].fan);
      std::vector<std::pair<int, int>> edges;
      for (std::size_t t = 0; t < band.triangles.size(); t += 3)
        for (std::size_t k = 0; k < 3; ++k) edges.emplace_back(band.triangles[t + k], band.triangles[t + (k + 1) % 3]);
      std::sort(edges.begin(), edges.end());
      for (const auto& [a, b] : edges) assert(std::binary_search(edges.begin(), edges.end(), std::pair{b, a}));
      for (std::size_t i = 0; i < band.points.size(); i += 3) {
        const Vec p{band.points[i], band.points[i + 1], band.points[i + 2]};
        assert(std::isfinite(p.x + p.y + p.z)); ++points;
        for (int b = 0; b < static_cast<int>(body.body().bones.size()); ++b) {
          if (body.body().muscles[band.first].inner && body.body().bones[b].role.part == Part::chest_wall) continue;   // the diaphragm is inside the chest
          if (body.bone_distance(b, p) < -3) { ++inside; break; }
        }
      }
    }
    std::printf("wide muscles: %d of %d points of the bands inside bone\n", inside, points);
    assert(points > 1000 && inside < points / 100);
  };
  // The deep fascia lies between the muscles and the skin, wherever it is asked.
  const auto wrapped = [&](const std::vector<float>& now) {
    const auto film = body.envelope(link, now);
    assert(film.points.size() == now.size());
    int cut = 0, held = 0;
    float band = 0, thin = 9;
    for (int v = 0; v < n; ++v) {
      const Vec p{film.points[3 * v], film.points[3 * v + 1], film.points[3 * v + 2]};
      assert(std::isfinite(p.x + p.y + p.z));
      band = std::max(band, film.thickness[v]); thin = std::min(thin, film.thickness[v]);
      if (link.hold[v] < 1 || v % 4) continue;
      ++held;
      for (int m = 0; m < muscles; ++m) if (body.muscle_distance(m, p) < -1.5f) { ++cut; break; }
    }
    std::printf("fascia: %d of %d points cut into a muscle, %.1f to %.1f mm thick\n", cut, held, thin, band);
    assert(held > 500 && cut < held / 50);
    assert(thin > .2f && thin < .6f && band > 2);
  };
  bands();
  wrapped(skin);
  const auto free = dress(poses, loose, {});
  bands();
  wrapped(free);
  float held = 0, target = 0;
  for (const auto& a : body.shapes()) { held += a.volume; target += a.target; }
  std::printf("seated: muscle volume %.1f%%\n", 100 * held / target);
  assert(held > .93f * target && held < 1.03f * target);
  // Nothing leaves the skin, and the body does not shrink in the folds.
  const int out = muscle_outside(body, free, tri);
  std::printf("seated: %d points of muscle outside the skin, body volume %.1f%%\n", out, 100 * inside_volume(free, tri) / inside_volume(skin, tri));
  assert(out == 0);
  assert(std::abs(inside_volume(free, tri) / inside_volume(skin, tri) - 1) < .08f);
  // Skin stretches over the bent knee, more than anywhere on a standing body.
  {
    const auto strain = skin_strain(link, free);
    float knee = 0; int k = 0;
    for (int v = 0; v < n; ++v) if (skin[3 * v + 1] > 490 && skin[3 * v + 1] < 560 && skin[3 * v + 2] > -20) { knee += strain[v]; ++k; }
    std::printf("skin over the bent knee: %.0f%% longer\n", 100 * knee / static_cast<float>(k));
    assert(k > 20 && knee / static_cast<float>(k) > .05f);
  }
  // Fascia lets neighbours slide along each other in a bend.
  const auto furthest = [&] { float most = 0; for (const auto& s : body.slides()) most = std::max(most, std::abs(s.mm)); return most; };
  const float bent = furthest();
  body.solve(std::vector<Pose>(kBodyJoints), Level::full);
  std::printf("muscles slide along each other: %.0f mm seated, %.0f mm standing\n", bent, furthest());
  assert(bent > 25 && bent > 1.5f * furthest());

  // Raised arms. Up to the rest angle the girdle is still; then the blade turns, the collar bone lifts, the socket goes up.
  {
    const Vec socket{164, 1390, -88}, corner{105, 1262, -150};
    float last = -1;
    for (const float angle : {45.f, 90.f, 130.f, 175.f}) {
      const auto p = arms_up(angle, false);
      const float up = put(p[kBladeLeft], socket).y - socket.y;
      assert(up > last); last = up;
      const Vec q = put(p[kBladeLeft], socket), w = put(p[4], socket);
      assert(std::hypot(q.x - w.x, q.y - w.y, q.z - w.z) < 2);    // the arm stays in its socket
    }
    assert(last > 25 && last < 110);
    assert(put(arms_up(175, false)[kBladeLeft], corner).x > corner.x + 15);          // the lower corner swings out
    // Sideways the arm has to turn outwards above a right angle; a raise in front ends at the top much the same.
    const auto side = arms_up(175, false), front = arms_up(175, true);
    const Vec a = side[4].row[2], b = front[4].row[2];
    std::printf("arms up: socket %.0f mm higher, the two ways differ by %.0f degrees\n", last, 57.3f * std::acos(std::clamp(a.x * b.x + a.y * b.y + a.z * b.z, -1.f, 1.f)));
    assert(a.x * b.x + a.y * b.y + a.z * b.z > .7f);
  }
  // The wall of the chest is closed: no belly of a muscle lies behind it.
  {
    dress(std::vector<Pose>(kBodyJoints), loose, {});
    int walls = 0, behind = 0;
    for (const auto& w : body.body().bones) {
      if (w.role.part != Part::chest_wall) continue;
      ++walls;
      for (int m = 0; m < muscles; ++m) {
        if (body.body().muscles[m].inner) continue;                    // the diaphragm belongs there
        const auto& a = body.shapes()[m];
        for (std::size_t i = 3; i + 3 < a.sections.size(); ++i) behind += w.distance(a.sections[i].centre) < -3;
      }
    }
    std::printf("wall of the chest: %d pieces, %d sections behind it\n", walls, behind);
    assert(walls == 3 && behind == 0);
  }

  // Fat: the share of the body mass grows with the gene, and the gene can be found from the share.
  {
    float last = 0;
    for (const float fat : {.2f, .5f, 1.f, 2.f, 4.f}) {
      Genes g; g.fat = fat;
      const float share = body.fat_share(link, g);
      assert(share > last + .02f && share < .7f); last = share;
      assert(std::abs(body.fat_share(link, [&] { Genes same; same.fat = body.fat_for(link, share); return same; }()) - share) < .005f);
    }
    std::vector<float> size;
    for (const float share : {.12f, .25f, .40f}) {
      Genes g; g.fat = body.fat_for(link, share);
      const auto now = dress(std::vector<Pose>(kBodyJoints), loose, {}, g);
      size.push_back(inside_volume(now, tri));
      assert(muscle_outside(body, now, tri) == 0);
    }
    std::printf("body with 12, 25 and 40%% of fat: %.1f, %.1f, %.1f l\n", size[0] * 1e-6f, size[1] * 1e-6f, size[2] * 1e-6f);
    // The lean body stays the same, so its size follows from the share alone: fat weighs .9, the rest 1.1 kg/l.
    const auto litres = [&](float share) { return (1 - share) / 1.1f + share / .9f; };
    for (const std::size_t k : {0u, 2u}) {
      const float share = k ? .40f : .12f, expected = size[1] * litres(share) / litres(.25f) * .75f / (1 - share);
      assert(std::abs(size[k] / expected - 1) < .08f);
    }
  }

  // A seat: nothing goes into it, much lies flat on it, and the muscles keep their volume.
  float low = 1e9f;
  const auto seat_skin = [&](int v) { return link.hold[v] > .5f && skin[3 * v + 1] > 740 && skin[3 * v + 1] < 1000; };
  for (int v = 0; v < n; ++v) if (seat_skin(v)) low = std::min(low, free[3 * v + 1]);
  const std::vector<Solid> seat{{{0, low - 10, -60}, {300, 30, 200}}};
  const auto pressed = dress(poses, loose, seat);
  int flat = 0; held = 0;
  for (int v = 0; v < n; ++v) {
    const float d = seat[0].distance({pressed[3 * v], pressed[3 * v + 1], pressed[3 * v + 2]});
    if (link.hold[v] > .5f) { assert(d > -2); flat += std::abs(d) < .5f; }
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
  // A jerk sideways: the more fat, the easier it goes along the skin; and every gene of the tissue is felt.
  const auto jerk = [&](const Genes& genes, bool on_breast) {
    Inertia inertia;
    double sum = 0; int count = 0;
    std::vector<float> most(static_cast<std::size_t>(n));
    for (int k = 0; k <= 45; ++k) {
      const float t = static_cast<float>(k) / 60;
      auto now = skin;
      for (int v = 0; v < n; ++v) now[3 * v] += 25 * std::sin(std::min(t, .25f) * 4 * 6.2831853f);
      inertia.step(body, link, now, 1.f / 60, genes);
      for (int v = 0; v < n; ++v) { const auto o = inertia.offsets()[static_cast<std::size_t>(v)]; most[static_cast<std::size_t>(v)] = std::max(most[static_cast<std::size_t>(v)], std::hypot(o.x, o.y, o.z)); }
    }
    for (int v = 0; v < n; ++v) if (on_breast ? link.depth[v] > 25 : link.hold[v] > .9f && link.depth[v] <= 0) { sum += static_cast<double>(most[static_cast<std::size_t>(v)]); ++count; }
    return sum / count;
  };
  const auto with = [](auto change) { Genes g; change(g); return g; };
  const double usual_way = jerk({}, false), lean_way = jerk(with([](Genes& g) { g.fat = .5f; }), false), full_way = jerk(with([](Genes& g) { g.fat = 2.5f; }), false);
  std::printf("a jerk sideways moves the skin by %.2f mm, lean %.2f, full %.2f\n", usual_way, lean_way, full_way);
  assert(full_way > 1.8 * usual_way && usual_way > 1.15 * lean_way);
  const auto felt = [&](auto change, bool more, bool on_breast = false) {
    const double now = jerk(with(change), on_breast), was = on_breast ? jerk({}, true) : usual_way;
    if (more ? now <= 1.04 * was : now >= .96 * was) { std::printf("%.3f against %.3f\n", now, was); assert(false); }
  };
  felt([](Genes& g) { g.tissue.side = 2.2f; }, true); felt([](Genes& g) { g.tissue.fat = 2.2f; }, true); felt([](Genes& g) { g.tissue.muscle = 2.5f; }, false);
  felt([](Genes& g) { g.tissue.skin = 2.5f; }, false); felt([](Genes& g) { g.tight = 2; }, false); felt([](Genes& g) { g.tissue.damping = 2.5f; }, false);
  felt([](Genes& g) { g.tissue.breast = 2.5f; }, false, true); felt([](Genes& g) { g.tissue.breast = .4f; }, true, true);
  std::puts("whole body: joints, muscles, folds, seat, tension and shaking hold");
}
