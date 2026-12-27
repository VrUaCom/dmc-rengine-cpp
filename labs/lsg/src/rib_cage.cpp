#include "living_places.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <numbers>

// The wall of the chest. Ribs alone are a grid with holes, and a muscle that finds a hole sinks into the chest.
// The muscles between the ribs close it: here they are one more field of distance, laid through the outer side of the ribs.
namespace rengine::lsg::living {
namespace {
constexpr int kAngles = 72;                                        // around the chest
constexpr float kStep = 4, kBack = -62, kFar = 200, kSunk = 1.5f;  // mm: rows, axis of the chest, longest ray, under the rib
std::size_t z(int i) { return static_cast<std::size_t>(i); }
}  // namespace

std::vector<Bone> rib_cage(std::span<const Bone> skeleton) {
  std::vector<const Bone*> ribs;
  float low = 1e9f, high = -1e9f;
  for (const auto& b : skeleton) {
    if (!b.name.starts_with("rib") && !b.name.starts_with("cost") && !b.name.starts_with("stern")) continue;
    ribs.push_back(&b);
    low = std::min(low, b.middle.y - 110); high = std::max(high, b.middle.y + 110);
  }
  if (ribs.empty()) return {};
  // How far the ribs reach on every ray from the axis; 0 where there are none.
  const int rows = static_cast<int>((high - low) / kStep) + 1;
  std::vector<float> reach(z(rows * kAngles));
  const auto row_of = [&](int r, int a) -> float& { return reach[z(r * kAngles + (a % kAngles + kAngles) % kAngles)]; };
  for (int r = 0; r < rows; ++r)
    for (int a = 0; a <= kAngles / 2; ++a) {                       // 0 is the front; the other side is the mirror
      const float turn = 2 * std::numbers::pi_v<float> * static_cast<float>(a) / kAngles, y = low + kStep * static_cast<float>(r);
      for (float t = kFar; t > 20 && row_of(r, a) == 0;) {
        const Vec p{t * std::sin(turn), y, kBack + t * std::cos(turn)};
        float d = 1e9f;
        for (const Bone* b : ribs) d = std::min(d, b->distance(p));
        if (d < 0) row_of(r, a) = row_of(r, -a) = t - kSunk;
        t -= std::max(1.f, .8f * d);
      }
    }
  // Close the gaps between the ribs, and along the spine where no rib is, but not the arch under the breastbone.
  std::vector<float> wall = reach;
  const auto wall_at = [&](int r, int a) -> float& { return wall[z(r * kAngles + (a % kAngles + kAngles) % kAngles)]; };
  for (int a = 0; a < kAngles; ++a)
    for (int r = 0, last = -1; r < rows; ++r) {
      if (row_of(r, a) == 0) continue;
      if (last >= 0 && r - last <= 10)
        for (int k = last + 1; k < r; ++k) wall_at(k, a) = std::lerp(row_of(last, a), row_of(r, a), static_cast<float>(k - last) / static_cast<float>(r - last));
      last = r;
    }
  for (int r = 0; r < rows; ++r)
    for (int a = kAngles / 2 - 6; a <= kAngles / 2 + 6; ++a)
      if (wall_at(r, a) == 0) for (int k = 1; k < 4; ++k) {
        const float x = wall_at(r, a - k), q = wall_at(r, a + k);
        if (x > 0 || q > 0) { wall_at(r, a) = x > 0 && q > 0 ? std::min(x, q) : std::max(x, q); break; }
      }
  // Smooth over the ribs.
  for (int pass = 0; pass < 3; ++pass) {
    const auto before = wall;
    for (int r = 0; r < rows; ++r)
      for (int a = 0; a < kAngles; ++a) {
        if (wall_at(r, a) == 0) continue;
        float sum = 0; int n = 0;
        for (int i = std::max(0, r - 1); i <= std::min(rows - 1, r + 1); ++i)
          for (int j = a - 1; j <= a + 1; ++j) if (const float w = before[z(i * kAngles + (j + kAngles) % kAngles)]; w > 0) { sum += w; ++n; }
        wall_at(r, a) = sum / static_cast<float>(n);
      }
  }

  // Three pieces, so that the wall bends with the spine. They overlap by one rib.
  struct Piece { const char* name; int first, last; };
  std::vector<Bone> out;
  for (const Piece& piece : {Piece{"intercostals upper", 0, 4}, Piece{"intercostals middle", 4, 7}, Piece{"intercostals lower", 7, 11}}) {
    float from = 1e9f, to = -1e9f;
    for (const Bone* b : ribs) if (b->name.starts_with("rib")) {
      const int i = std::atoi(b->name.c_str() + 3);
      if (i == piece.first) to = std::max(to, b->middle.y + 14);
      if (i == piece.last) from = std::min(from, b->middle.y - 14);
    }
    if (piece.first == 0) to = high;
    if (piece.last == 11) from = low;
    if (from >= to) continue;
    Bone b;
    b.name = piece.name; b.segment = "wall"; b.joint = (piece.first + piece.last + 1) / 2;   // the rib it goes with
    b.axes = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    b.cell = 6; b.band = 24; b.step = b.band / 126;
    b.size = {61, static_cast<int>((to - from) / b.cell) + 7, 53};
    b.middle = {0, .5f * (from + to), kBack};
    b.corner = {-30 * b.cell, from - b.middle.y - 3 * b.cell, -26 * b.cell};
    b.numbers.resize(z(b.size[0] * b.size[1] * b.size[2]));
    for (int i = 0; i < b.size[0]; ++i) for (int j = 0; j < b.size[1]; ++j) for (int k = 0; k < b.size[2]; ++k) {
      const Vec p{b.corner.x + b.cell * static_cast<float>(i), b.corner.y + b.cell * static_cast<float>(j), b.corner.z + b.cell * static_cast<float>(k)};
      const float away = std::hypot(p.x, p.z), y = p.y + b.middle.y;
      const int a = static_cast<int>(std::lround(std::atan2(p.x, p.z) * kAngles / (2 * std::numbers::pi_v<float>)));
      const int r = std::clamp(static_cast<int>(std::lround((y - low) / kStep)), 0, rows - 1);
      const float here = wall_at(r, a);
      // The nearest edge of the wall in its own surface, and how far the wall is there.
      float edge = 24, there = here;
      const float arc = 2 * std::numbers::pi_v<float> * std::max(40.f, here > 0 ? here : away) / kAngles;
      for (int u = -6; u <= 6; ++u) for (int v = -3; v <= 3; ++v) {
        const bool some = r + u >= 0 && r + u < rows && wall_at(r + u, a + v) > 0;
        const float d = std::hypot(kStep * static_cast<float>(u), arc * static_cast<float>(v));
        if (some != (here > 0) && d < edge) { edge = d; if (some) there = wall_at(r + u, a + v); }
      }
      float d = here > 0 ? std::max(.93f * (away - here), -edge) : std::hypot(std::max(0.f, away - there), edge);
      d = std::max({d, from - y, y - to});
      b.numbers[z((i * b.size[1] + j) * b.size[2] + k)] = static_cast<std::int8_t>(std::lround(126 * std::clamp(d / std::hypot(d, b.band), -1.f, 1.f)));
    }
    out.push_back(std::move(b));
  }
  return out;
}

// Two layers close every gap between two ribs of the left side: the outer one from the spine to where the rib turns into
// cartilage, the inner one from the bend of the rib to the breastbone. Each lies along its gap, half way between the ribs.
std::vector<Muscle> between_ribs(std::span<const Bone> skeleton) {
  constexpr int bins = 18;                                         // ten degrees each, from the front to the spine
  struct Middle { float angle{}, height{}, far{}; int n{}; };
  std::array<std::array<Middle, bins>, 12> line{};
  for (const auto& b : skeleton) {
    const bool rib = b.name.starts_with("rib"), cost = b.name.starts_with("cost");
    if ((!rib && !cost) || b.name.back() != 'L') continue;
    const int which = std::atoi(b.name.c_str() + (rib ? 3 : 4));
    if (which < 0 || which > 11) continue;
    for (int i = 0; i < 2 * b.size[0]; ++i) for (int j = 0; j < 2 * b.size[1]; ++j) for (int k = 0; k < 2 * b.size[2]; ++k) {
      const float u = b.corner.x + .5f * b.cell * static_cast<float>(i), v = b.corner.y + .5f * b.cell * static_cast<float>(j), w = b.corner.z + .5f * b.cell * static_cast<float>(k);
      const Vec p{b.middle.x + b.axes[0].x * u + b.axes[1].x * v + b.axes[2].x * w, b.middle.y + b.axes[0].y * u + b.axes[1].y * v + b.axes[2].y * w,
                  b.middle.z + b.axes[0].z * u + b.axes[1].z * v + b.axes[2].z * w};
      if (b.distance(p) > 0) continue;
      const float angle = std::atan2(p.x, p.z - kBack) * 180 / std::numbers::pi_v<float>;
      if (angle < 0 || angle >= 180) continue;
      auto& m = line[z(which)][z(static_cast<int>(angle / 10))];
      m.angle += angle; m.height += p.y; m.far += std::hypot(p.x, p.z - kBack); ++m.n;
    }
  }
  std::vector<Muscle> out;
  for (int rib = 0; rib < 11; ++rib) for (const bool inside : {false, true}) {
    Muscle m;
    m.name = std::string(inside ? "intercostal inner " : "intercostal outer ") + std::to_string(rib + 1);
    m.group = "breath"; m.inner = true; m.tendon_start = m.tendon_end = .02f;
    float size = 0; Vec last{};
    for (int a = inside ? 13 : 15; a >= (inside ? 1 : 4); --a) {   // from the back to the front
      const auto &up = line[z(rib)][z(a)], &low = line[z(rib + 1)][z(a)];
      if (up.n < 4 || low.n < 4) continue;
      const auto n = static_cast<float>(up.n), k = static_cast<float>(low.n);
      const float gap = up.height / n - low.height / k, turn = .5f * (up.angle / n + low.angle / k) * std::numbers::pi_v<float> / 180;
      if (gap < 12) continue;                                      // here the ribs already touch
      const float far = .5f * (up.far / n + low.far / k) + (inside ? -3.f : 2.f);
      const Vec p{far * std::sin(turn), .5f * (up.height / n + low.height / k), kBack + far * std::cos(turn)};
      if (!m.path.empty()) size += .55f * gap * 6 * std::hypot(p.x - last.x, p.y - last.y, p.z - last.z);
      m.path.push_back({kSpine + 16 - rib, p}); last = p;
    }
    m.volume = size;
    if (m.path.size() > 2) out.push_back(std::move(m));
  }
  return out;
}
}  // namespace rengine::lsg::living
