#pragma once
#include "crash_report.hpp"
#include "rengine/lsg/living.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <vector>

// What several tests of the whole body ask of it: its files, its volume, and that no muscle leaves the skin.
namespace checks {
using namespace rengine::lsg::living;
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
inline int muscle_outside(const Solver& body, const std::vector<float>& x, const std::vector<int>& tri) {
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
inline float inside_volume(const std::vector<float>& x, const std::vector<int>& t) {
  double sum = 0;
  for (std::size_t i = 0; i < t.size(); i += 3) {
    const float *a = &x[3 * static_cast<std::size_t>(t[i])], *b = &x[3 * static_cast<std::size_t>(t[i + 1])], *c = &x[3 * static_cast<std::size_t>(t[i + 2])];
    sum += a[0] * (b[1] * c[2] - b[2] * c[1]) + a[1] * (b[2] * c[0] - b[0] * c[2]) + a[2] * (b[0] * c[1] - b[1] * c[0]);
  }
  return static_cast<float>(sum / 6);
}
inline std::vector<char> file(const char* name) {
  std::ifstream in(name, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
inline Scan scan(const char* body, const char* bones, const char* weights) {
  const auto text = file(body), shape = file(bones), hang = file(weights);
  const auto bytes = [](const std::vector<char>& f) { return std::span(reinterpret_cast<const std::uint8_t*>(f.data()), f.size()); };
  return read_scan({text.data(), text.size()}, bytes(shape), bytes(hang));
}
inline std::shared_ptr<const Stock> stock(char** files) { return std::make_shared<const Stock>(scan(files[1], files[2], files[3])); }
}  // namespace checks
