#include "real_poses.hpp"
#include "rengine/lsg/joint_skin.hpp"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>

// The whole body in poses that people really take, with the real weights of its skin, and one of them in motion.
using namespace rengine::lsg::living;
namespace {
template <class T> std::vector<T> numbers(const std::string& text, const std::string& key) {
  std::vector<T> out;
  const char* p = text.c_str() + text.find('"' + key + '"');
  while (*p != '[') ++p;
  while (*p != ']') { char* end; out.push_back(static_cast<T>(std::strtod(++p, &end))); p = end; while (*p == ' ') ++p; }
  return out;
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
    const Vec p{s.centre.x + s.side.x * u + s.up.x * w, s.centre.y + s.side.y * u + s.up.y * w, s.centre.z + s.side.z * u + s.up.z * w};
    if (skin.count(p) >= 1) continue;
    ++out;
    std::printf("outside: %s, section %zu, at %.1f %.1f %.1f\n", body.body().muscles[m].name.c_str(), i, static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z));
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
std::vector<char> file(const char* name) {
  std::ifstream in(name, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 4) return 2;
  const auto text = file(argv[1]), bones = file(argv[2]), weights = file(argv[3]);
  const std::string json(text.begin(), text.end());
  const auto skin = numbers<float>(json, "v");
  const auto tri = numbers<int>(json, "tri");
  const std::size_t n = skin.size() / 3;
  assert(weights.size() == 4 + 8 * n);
  const auto* w = reinterpret_cast<const std::uint8_t*>(weights.data()) + 4;
  const std::vector<std::uint8_t> index(w, w + 4 * n);
  std::vector<float> share(4 * n);
  for (std::size_t i = 0; i < share.size(); ++i) share[i] = static_cast<float>(w[4 * n + i]) / 255;

  Solver body(whole_body(read_bones({reinterpret_cast<const std::uint8_t*>(bones.data()), bones.size()})));
  const auto joints = whole_body_skin(skin, tri, index, share);
  body.pack(std::vector<Pose>(kBodyJoints), skin, tri, 12);
  const auto link = body.bind(skin, tri);
  const double home = inside_volume(skin, tri);
  const auto dress = [&](const real::Act& act, Flow* flow) {
    const auto poses = whole_body_poses(real::stand(act));
    std::vector<float> x(skin.size());
    joints.pose(poses, x);
    if (flow) flow->start(x, 1 / 60.f);
    body.fold(link, x);
    const auto normals = skin_normals(x, tri);
    body.solve(poses, Level::full, {}, {}, {}, {&link, x});
    body.cover(link, x, normals);
    body.tighten(link, x);
    body.contact(link, x);
    body.enclose(link, x, flow);
    for (const float v : x) assert(std::isfinite(v) && std::abs(v) < 4000);
    return x;
  };
  for (const auto& act : real::acts()) {
    const auto x = dress(act, nullptr);
    const int out = muscle_outside(body, x, tri);
    float held = 0, target = 0;
    for (const auto& a : body.shapes()) { held += a.volume; target += a.target; }
    const double whole = inside_volume(x, tri) / home;
    std::printf("%-8s body %.0f%%, muscles %.0f%%, outside the skin %d\n", act.name.c_str(), 100 * whole, 100 * static_cast<double>(held / target), out);
    assert(out == 0);
    assert(whole > .88 && whole < 1.06);
    assert(held > .82f * target && held < 1.05f * target);
  }

  // A sit-up: the straight muscle of the belly shortens as one, and its four bellies take the same share of it.
  {
    const real::Act up{"sit-up", -30, 40, 30, 20, {50, 5, 90, 0, 0}, {50, 5, 90, 0, 0}, {{.25f, .25f, .93f}, {-.1f, .3f, .93f}}};
    const auto x = dress(up, nullptr);
    float least = 9, most = 0, sum = 0; int count = 0;
    for (std::size_t m = 0; m < body.shapes().size(); ++m) {
      if (!body.body().muscles[m].name.starts_with("rectus abdominis")) continue;
      const auto& a = body.shapes()[m]; const float part = a.length / a.rest_length;
      least = std::min(least, part); most = std::max(most, part); sum += part; ++count;
      assert(a.volume > .85f * a.target && a.volume < 1.2f * a.target);
    }
    std::printf("sit-up: %d bellies are %.2f to %.2f of their length, outside the skin %d\n", count, static_cast<double>(least), static_cast<double>(most), muscle_outside(body, x, tri));
    assert(count == 16 && sum < .9f * 16 && most - least < .2f && muscle_outside(body, x, tri) == 0);
  }

  // Stepping into the lunge, 60 frames a second: what the skin does beyond its joints must not flicker.
  const auto lunge = real::acts().back();
  const auto part = [&](float t) {
    auto a = lunge;
    for (float* v : {&a.pitch, &a.loin, &a.chest, &a.neck}) *v *= t;
    for (real::Leg* leg : {&a.left, &a.right}) for (float* v : {&leg->hip, &leg->open, &leg->knee, &leg->ankle, &leg->toes}) *v *= t;
    return a;
  };
  std::vector<int> jumps;
  for (const bool viscous : {false, true}) {
    Flow flow;
    std::vector<std::vector<float>> away;
    int count = 0;
    for (int frame = 0; frame < 7; ++frame) {
      const auto act = part(.6f + .02f * static_cast<float>(frame));
      auto x = dress(act, viscous ? &flow : nullptr);
      if (viscous) assert(muscle_outside(body, x, tri) == 0);
      std::vector<float> plain(x.size());
      joints.pose(whole_body_poses(real::stand(act)), plain);
      for (std::size_t i = 0; i < x.size(); ++i) x[i] -= plain[i];
      away.push_back(std::move(x));
      if (frame < 2) continue;
      const auto &a = away[away.size() - 3], &b = away[away.size() - 2], &c = away.back();
      for (std::size_t v = 0; v < a.size(); v += 3) {
        float sum = 0;
        for (std::size_t k = v; k < v + 3; ++k) { const float d = c[k] - 2 * b[k] + a[k]; sum += d * d; }
        count += sum > 16;
      }
    }
    jumps.push_back(count / 5);
  }
  std::printf("lunge in motion: %d points jump more than 4 mm in a frame, %d with viscous tissue\n", jumps[0], jumps[1]);
  assert(jumps[1] < 40 && 3 * jumps[1] <= jumps[0]);
  std::puts("real poses: cat, stretch, plank, pull-up and lunge hold");
}
