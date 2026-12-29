#include "rengine/lsg/garment.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <stdexcept>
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
// Independent of the garment: solid angle of the whole body seen from a point. 1 inside, 0 outside.
float inside(const std::vector<float>& x, const std::vector<int>& tri, const float* p) {
  double sum = 0;
  for (std::size_t t = 0; t < tri.size(); t += 3) {
    double v[3][3], l[3];
    for (int k = 0; k < 3; ++k) {
      for (int c = 0; c < 3; ++c) v[k][c] = x[3 * tri[t + k] + c] - p[c];
      l[k] = std::sqrt(v[k][0] * v[k][0] + v[k][1] * v[k][1] + v[k][2] * v[k][2]);
    }
    const auto dot = [&](int a, int b) { return v[a][0] * v[b][0] + v[a][1] * v[b][1] + v[a][2] * v[b][2]; };
    const double box = v[0][0] * (v[1][1] * v[2][2] - v[1][2] * v[2][1]) + v[0][1] * (v[1][2] * v[2][0] - v[1][0] * v[2][2]) + v[0][2] * (v[1][0] * v[2][1] - v[1][1] * v[2][0]);
    sum += std::atan2(box, l[0] * l[1] * l[2] + dot(0, 1) * l[2] + dot(1, 2) * l[0] + dot(2, 0) * l[1]);
  }
  return static_cast<float>(sum / 6.283185307179586);
}
int buried(const Garment& g, const std::vector<float>& x, const std::vector<int>& tri) {
  int bad = 0;
  for (std::size_t i = 0; i < g.vertices().size(); i += 3 * 3) bad += inside(x, tri, &g.vertices()[i]) > .5f;
  return bad;
}
float average(const Garment& g, int axis, float over = -1e9f) {
  double sum = 0; int n = 0;
  for (std::size_t i = 0; i < g.vertices().size(); i += 3) if (g.vertices()[i + 1] > over) { sum += g.vertices()[i + axis]; ++n; }
  return static_cast<float>(sum / n);
}
template <class F> bool throws(F f) { try { f(); } catch (const std::invalid_argument&) { return true; } return false; }
}  // namespace

int main(int count, char** arguments) {
  assert(count == 2);
  std::setvbuf(stdout, nullptr, _IOLBF, 1024);
  std::ifstream file(arguments[1]);
  const std::string text{std::istreambuf_iterator<char>(file), {}};
  const auto skin = numbers<float>(text, "v");
  const auto tri = numbers<int>(text, "tri");
  for (const bool tight : {false, true}) {
    const auto cut = tight ? leggings_cut() : shorts_cut();
    auto g = Garment::legwear(skin, tri, cut);
    assert(g.openings() == 3 && g.hidden().size() == tri.size() / 3);
    // Standing still: the band stays up, nothing goes through the skin and the cloth comes to rest.
    g.step(skin, 1 / 60.f);
    for (int k = 0; k < 60; ++k) g.step(skin, 1 / 60.f);
    const std::vector<float> rest(g.vertices().begin(), g.vertices().end());
    float top = -1e9f, low = 1e9f, away = 0;
    for (std::size_t i = 0; i < rest.size(); i += 3) { assert(std::isfinite(rest[i])); top = std::max(top, rest[i + 1]); low = std::min(low, rest[i + 1]); }
    g.step(skin, 1 / 60.f);
    for (std::size_t i = 0; i < rest.size(); ++i) away = std::max(away, std::abs(rest[i] - g.vertices()[i]));
    const int bad = buried(g, skin, tri);
    std::printf("%s: %zu points, top %.0f, hem %.0f, inside the body %d of %zu, still moving %.2f mm per frame\n", tight ? "leggings" : "shorts",
                rest.size() / 3, top, low, bad, rest.size() / 9, away);
    assert(std::abs(top - cut.waist) < 15 && std::abs(low - cut.hem) < 25 && bad == 0 && away < 1);
    // A jolt to the side: loose cloth lags at the hem and comes back; the tight one stays with the skin.
    auto moved = skin;
    float lag = 0;
    const float home = average(g, 0);
    auto twin = g;
    for (int k = 1; k <= 60; ++k) {
      const float at = 100 * std::min(1.f, static_cast<float>(k) / 6);
      for (std::size_t i = 0; i < skin.size(); i += 3) moved[i] = skin[i] + at;
      g.step(moved, 1 / 60.f); twin.step(moved, 1 / 60.f);
      lag = std::max(lag, home + at - average(g, 0));
    }
    std::printf("  jolt: lags %.1f mm, returns to %.1f mm, inside %d\n", lag, average(g, 0) - home - 100, buried(g, moved, tri));
    assert(std::abs(average(g, 0) - home - 100) < 5 && buried(g, moved, tri) == 0);
    assert(tight ? lag < 3 : lag > .3f);
    assert(std::equal(g.vertices().begin(), g.vertices().end(), twin.vertices().begin()));
    auto drawn = moved;
    g.tuck(drawn);
    for (std::size_t i = 0; i < drawn.size(); i += 3) {
      const float by = std::hypot(drawn[i] - moved[i], drawn[i + 1] - moved[i + 1], drawn[i + 2] - moved[i + 2]);
      assert(by < 5.01f && (by == 0 || (skin[i + 1] > cut.hem - 10 && skin[i + 1] < cut.waist)));
    }
    // A pause of a second or a frame without time breaks nothing.
    g.step(moved, 0); g.step(skin, 1); g.step(skin, 1 / 240.f);
    for (const float v : g.vertices()) assert(std::isfinite(v) && std::abs(v) < 3000);
  }
  auto wrong = shorts_cut(); wrong.hem = 2000;
  assert(throws([&] { (void)Garment::legwear(skin, tri, wrong); }));
  wrong = shorts_cut(); wrong.hem = 900;                       // above the crotch: no legs
  assert(throws([&] { (void)Garment::legwear(skin, tri, wrong); }));
  auto g = Garment::legwear(skin, tri, shorts_cut());
  assert(throws([&] { g.step(std::span(skin).first(30), .01f); }));
  {  // Cloth along an edge that is given: the shorts again, here by how far each point lies within them.
    const auto cut = shorts_cut();
    std::vector<float> within(skin.size() / 3, -1);
    const auto under = g.hidden();
    for (std::size_t t = 0; t < under.size(); ++t) if (under[t]) for (int k = 0; k < 3; ++k) {
      const auto v = static_cast<std::size_t>(tri[3 * t + k]);
      within[v] = std::min(cut.waist - skin[3 * v + 1], skin[3 * v + 1] - cut.hem);
    }
    SuitCut how; how.hangs = 850;
    auto suit = Garment::suit(skin, tri, within, {}, 3, how);
    const auto deep = suit.taken(within);
    assert(deep.size() == suit.vertices().size() / 3 && *std::min_element(deep.begin(), deep.end()) > -.5f);
    for (int k = 0; k < 60; ++k) suit.step(skin, 1 / 60.f);
    std::printf("suit: %zu points, stands off %.0f mm, drawn out %.0f%%, inside %d\n", deep.size(), suit.away(), 100 * suit.drawn(), buried(suit, skin, tri));
    assert(buried(suit, skin, tri) == 0 && suit.away() > 3 && suit.drawn() < .2f);
    const float home = average(suit, 0);
    auto moved = skin;
    for (std::size_t i = 0; i < skin.size(); i += 3) moved[i] += 20;
    suit.step(moved, 1 / 60.f);
    assert(home + 20 - average(suit, 0) > .3f);
    for (int k = 0; k < 60; ++k) suit.step(moved, 1 / 60.f);
    assert(std::abs(average(suit, 0) - home - 20) < 5);
    assert(throws([&] { (void)Garment::suit(skin, tri, within, {}, 5, how); }));
    assert(throws([&] { (void)Garment::suit(skin, tri, std::span(within).first(9), {}, 3, how); }));
    assert(throws([&] { (void)suit.taken(std::span(within).first(9)); }));
  }
  std::puts("garment: shorts and leggings hold");
}
