#include "rengine/lsg/living_body.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace rengine::lsg::living {
namespace {
constexpr float kPi = std::numbers::pi_v<float>, kFascia = .4f;  // half of the gap between muscles
constexpr int kAlong = 48, kAround = 32, kMaxRays = 24;

Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
constexpr float f(int i) { return static_cast<float>(i); }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float norm(Vec a) { return std::sqrt(dot(a, a)); }
Vec unit(Vec a) { const float n = norm(a); return n > 1e-6f ? a * (1 / n) : Vec{0, 1, 0}; }
Vec apply(const Pose& p, Vec v) { return Vec{dot(p.row[0], v), dot(p.row[1], v), dot(p.row[2], v)} + p.move; }
Vec undo(const Pose& p, Vec v) { v = v - p.move; return p.row[0] * v.x + p.row[1] * v.y + p.row[2] * v.z; }

// Clamped cubic B-spline weights with kKnots control values.
void spline(float t, int& first, float (&w)[4]) {
  static constexpr int spans = kKnots - 3;
  t = std::clamp(t, 0.f, .999999f) * spans;
  first = static_cast<int>(t);
  const auto knot = [](int i) { return static_cast<float>(std::clamp(i, 0, spans)); };
  float left[4]{}, right[4]{};
  w[0] = 1;
  for (int j = 1; j < 4; ++j) {
    left[j] = t - knot(first + 1 - j);
    right[j] = knot(first + j) - t;
    float saved = 0;
    for (int r = 0; r < j; ++r) {
      const float k = w[r] / (right[r + 1] + left[j - r]);
      w[r] = saved + right[r + 1] * k;
      saved = left[j - r] * k;
    }
    w[j] = saved;
  }
}
void harmonics(const Bone& b, float t, float (&out)[1 + 2 * kWaves]) {
  int first; float w[4];
  spline(t, first, w);
  for (int k = 0; k < 1 + 2 * kWaves; ++k) {
    out[k] = 0;
    for (int i = 0; i < 4; ++i) out[k] += w[i] * b.radius[first + i][k];
  }
}
// Belly of a muscle between its tendons: 1 in the middle, thin at both ends.
float belly(const Muscle& m, float s) {
  const float a = std::clamp(s / std::max(.02f, m.tendon_start + .17f), 0.f, 1.f);
  const float b = std::clamp((1 - s) / std::max(.02f, m.tendon_end + .17f), 0.f, 1.f);
  const auto ease = [](float x) { return x * x * (3 - 2 * x); };
  const float cut_a = std::clamp((a - m.tendon_start / (m.tendon_start + .17f)) / (.17f / (m.tendon_start + .17f)), 0.f, 1.f);
  const float cut_b = std::clamp((b - m.tendon_end / (m.tendon_end + .17f)) / (.17f / (m.tendon_end + .17f)), 0.f, 1.f);
  return .035f + .965f * ease(cut_a) * ease(cut_b);
}
constexpr int kRestSections = 24, kRestRays = 24;
float sample(const std::vector<float>& v, float x) {
  const int i = std::clamp(static_cast<int>(x), 0, static_cast<int>(v.size()) - 2);
  return std::lerp(v[i], v[i + 1], std::clamp(x - f(i), 0.f, 1.f));
}
struct Detail { int sections, rays, settle; };
Detail detail(Level level) {
  switch (level) {
    case Level::full: return {24, 24, 6};
    case Level::reduced: return {14, 14, 4};
    default: return {8, 8, 2};
  }
}
}  // namespace

float bone_radius(const Bone& b, float t, float angle) noexcept {
  float h[1 + 2 * kWaves];
  harmonics(b, t, h);
  float r = h[0];
  for (int k = 1; k <= kWaves; ++k) r += h[2 * k - 1] * std::cos(f(k) * angle) + h[2 * k] * std::sin(f(k) * angle);
  return std::max(0.f, r);
}
// Area of a section is pi * (a0^2 + sum(ak^2 + bk^2) / 2) by Parseval's theorem.
float bone_volume(const Bone& b) noexcept {
  constexpr int steps = 200;
  float sum = 0;
  for (int i = 0; i < steps; ++i) {
    float h[1 + 2 * kWaves];
    harmonics(b, (f(i) + .5f) / f(steps), h);
    float area = h[0] * h[0];
    for (int k = 1; k < 1 + 2 * kWaves; ++k) area += .5f * h[k] * h[k];
    sum += kPi * area;
  }
  return sum * b.length / steps;
}

Level level_for(float pixels_per_mm) noexcept {
  return pixels_per_mm > .8f ? Level::full : pixels_per_mm > .3f ? Level::reduced
       : pixels_per_mm > .1f ? Level::coarse : Level::skinning;
}

Solver::Solver(Body body) : body_(std::move(body)) {
  for (const auto& b : body_.bones) {
    auto& t = tables_.emplace_back((kAlong + 1) * kAround);
    for (int i = 0; i <= kAlong; ++i)
      for (int j = 0; j < kAround; ++j)
        t[i * kAround + j] = bone_radius(b, f(i) / f(kAlong), 2 * kPi * f(j) / f(kAround));
  }
  for (const auto& m : body_.muscles) {
    if (m.path.size() < 2 || !(m.volume > 0)) throw std::invalid_argument(m.name);
    rest_.emplace_back();
  }
}

float Solver::bone_distance(int index, Vec p) const noexcept {
  const auto& b = body_.bones[index];
  const Vec q = undo(bone_poses_[index], p) - Vec{b.middle[0], b.middle[1], b.middle[2]};
  const auto across = [&](int r) { return q.x * b.axes[3 * r] + q.y * b.axes[3 * r + 1] + q.z * b.axes[3 * r + 2]; };
  const float raw = (across(0) - b.start) / b.length, t = std::clamp(raw, 0.f, 1.f);
  const float c = t * (kCentres - 1);
  const int i = std::min(kCentres - 2, static_cast<int>(c));
  const float u = across(1) - std::lerp(b.centre[i][0], b.centre[i + 1][0], c - f(i));
  const float v = across(2) - std::lerp(b.centre[i][1], b.centre[i + 1][1], c - f(i));
  const float a = (std::atan2(v, u) / (2 * kPi) + 1) * kAround, s = t * kAlong;
  const int j = static_cast<int>(a), k = std::min(kAlong - 1, static_cast<int>(s));
  const auto at = [&](int y, int x) { return tables_[index][y * kAround + x % kAround]; };
  const float r = std::lerp(std::lerp(at(k, j), at(k, j + 1), a - f(j)), std::lerp(at(k + 1, j), at(k + 1, j + 1), a - f(j)), s - f(k));
  const float side = std::hypot(u, v) - r, end = std::abs(raw - t) * b.length;
  return end > 0 ? std::hypot(std::max(side, 0.f), end) : side;
}

void Solver::solve(std::span<const Pose> poses, Level level, Genes genes, std::span<const float> tension) {
  const Detail d = detail(level);
  rays_ = level == Level::skinning ? 0 : d.rays;
  bone_poses_.clear();
  for (const auto& b : body_.bones) bone_poses_.push_back(poses[b.joint]);
  shapes_.resize(body_.muscles.size());
  if (level == Level::skinning) return;

  // Paths: a Catmull-Rom curve through points that move with the bones, resampled evenly.
  for (std::size_t m = 0; m < shapes_.size(); ++m) {
    const auto& muscle = body_.muscles[m];
    auto& shape = shapes_[m];
    std::array<Vec, 12> p;
    const int n = static_cast<int>(std::min(muscle.path.size(), p.size()));
    for (int i = 0; i < n; ++i) p[i] = apply(poses[muscle.path[i].joint], muscle.path[i].rest);
    std::array<Vec, 73> line;
    std::array<float, 73> run{};
    const int fine = static_cast<int>(line.size()) - 1;
    for (int i = 0; i <= fine; ++i) {
      const float x = f(i) / f(fine) * f(n - 1);
      const int k = std::min(n - 2, static_cast<int>(x));
      const float t = x - f(k);
      const Vec a = k ? p[k - 1] : p[0] * 2 - p[1], b = p[k], c = p[k + 1], e = k + 2 < n ? p[k + 2] : p[n - 1] * 2 - p[n - 2];
      line[i] = (b * 2 + (c - a) * t + (a * 2 - b * 5 + c * 4 - e) * (t * t) + (b * 3 - a - c * 3 + e) * (t * t * t)) * .5f;
      if (i) run[i] = run[i - 1] + norm(line[i] - line[i - 1]);
    }
    shape.length = run[fine];
    const auto& rest = rest_[m];
    if (rest.length == 0) rest_[m].length = shape.length;
    shape.rest_length = rest.length;
    shape.sections.resize(d.sections);
    for (int i = 0, k = 0; i < d.sections; ++i) {
      const float s = shape.length * f(i) / f(d.sections - 1);
      while (k < fine - 1 && run[k + 1] < s) ++k;
      const float step = run[k + 1] - run[k];
      shape.sections[i].centre = line[k] + (line[k + 1] - line[k]) * (step > 0 ? (s - run[k]) / step : 0);
    }
    // Constant volume: a shorter muscle is thicker. Tension gathers the belly towards its middle.
    const float pull = m < tension.size() ? std::clamp(tension[m], 0.f, 1.f) : 0.f, step = shape.length / f(d.sections - 1);
    float sum = 0, packed = 0;
    for (int i = 0; i < d.sections; ++i) {
      auto& s = shape.sections[i];
      const float at = f(i) / f(d.sections - 1), share = i && i < d.sections - 1 ? 1.f : .5f, full = belly(muscle, at);
      s.size = full;
      sum += full * share;
      // Tension moves volume from the ends into the middle.
      s.area = (rest.area.empty() ? full : sample(rest.area, at * (kRestSections - 1))) * (1 + pull * (.9f * full - .35f));
      packed += s.area * share;
    }
    shape.target = (rest.area.empty() ? muscle.volume : rest.volume) * genes.muscle;
    const float thick = std::sqrt(shape.rest_length / shape.length * genes.muscle);
    const float rest_step = shape.rest_length / f(d.sections - 1);
    for (auto& s : shape.sections) {
      s.size = std::sqrt(s.size * muscle.volume / (sum * rest_step) / kPi) * thick;
      s.area *= shape.target / (packed * step);
    }
  }

  // Bounds with room to grow, used to skip muscles that cannot meet.
  const auto bounds = [&] {
    for (auto& a : shapes_) {
      a.low = {1e9f, 1e9f, 1e9f}; a.high = {-1e9f, -1e9f, -1e9f};
      for (const auto& s : a.sections) {
        const float r = 2.f * std::max(s.size, std::sqrt(s.area / kPi));
        a.low = {std::min(a.low.x, s.centre.x - r), std::min(a.low.y, s.centre.y - r), std::min(a.low.z, s.centre.z - r)};
        a.high = {std::max(a.high.x, s.centre.x + r), std::max(a.high.y, s.centre.y + r), std::max(a.high.z, s.centre.z + r)};
      }
    }
  };
  const auto apart = [](const Shape& a, const Shape& b) {
    return a.high.x < b.low.x || b.high.x < a.low.x || a.high.y < b.low.y || b.high.y < a.low.y || a.high.z < b.low.z || b.high.z < a.low.z;
  };
  // Nearest place on a path. A hint limits the search to the sections around it.
  const auto closest = [](const Shape& b, Vec p, Vec& at, float& size, int* hint = nullptr, int reach = 1000) {
    float best = 1e18f; int k = 0;
    const int count = static_cast<int>(b.sections.size());
    const int from = hint ? std::max(0, *hint - reach) : 0, to = hint ? std::min(count, *hint + reach + 1) : count;
    for (int i = from; i < to; ++i) {
      const Vec v = b.sections[i].centre - p;
      if (const float q = dot(v, v); q < best) { best = q; k = i; }
    }
    if (hint) *hint = k;
    best = 1e18f;
    for (int i = std::max(0, k - 1); i <= std::min<int>(k, static_cast<int>(b.sections.size()) - 2); ++i) {
      const auto &u = b.sections[i], &w = b.sections[i + 1];
      const Vec e = w.centre - u.centre;
      const float t = std::clamp(dot(p - u.centre, e) / std::max(1e-6f, dot(e, e)), 0.f, 1.f);
      const Vec q = u.centre + e * t;
      if (const float g = dot(p - q, p - q); g < best) { best = g; at = q; size = std::lerp(u.size, w.size, t); }
    }
    return std::sqrt(best);
  };

  // Settle the paths: off the bones and off each other. Attachments stay where they are.
  for (int pass = 0; pass < d.settle; ++pass) {
    bounds();
    for (std::size_t m = 0; m < shapes_.size(); ++m) {
      auto& a = shapes_[m];
      std::array<Vec, 24> push{};
      for (int i = 1; i < d.sections - 1; ++i) {
        const auto& s = a.sections[i];
        for (int b = 0; b < static_cast<int>(body_.bones.size()); ++b) {
          const float want = .62f * s.size, gap = bone_distance(b, s.centre);
          if (gap >= want) continue;
          constexpr float h = .5f;
          const Vec g = unit({bone_distance(b, s.centre + Vec{h, 0, 0}) - gap, bone_distance(b, s.centre + Vec{0, h, 0}) - gap,
                              bone_distance(b, s.centre + Vec{0, 0, h}) - gap});
          push[i] = push[i] + g * std::min(want - gap, 12.f);
        }
        for (std::size_t o = 0; o < shapes_.size(); ++o) {
          if (o == m || apart(a, shapes_[o])) continue;
          Vec q; float size = 0;
          const float gap = closest(shapes_[o], s.centre, q, size), want = .72f * (s.size + size);
          if (gap < want && gap > 1e-3f) push[i] = push[i] + (s.centre - q) * (.45f * (want - gap) / gap * size / (size + s.size));
        }
      }
      for (int i = 1; i < d.sections - 1; ++i) {
        const Vec even = (push[i - 1] + push[i] * 2 + push[i + 1]) * .25f;
        a.sections[i].centre = a.sections[i].centre + even;
      }
    }
  }
  bounds();

  for (std::size_t m = 0; m < shapes_.size(); ++m) {
    auto& a = shapes_[m];
    // The frame turns with the bone the muscle starts from, so its packed shape turns with it.
    const auto& start = poses[body_.muscles[m].path[0].joint];
    Vec side{start.row[0].z, start.row[1].z, start.row[2].z};
    for (int i = 0; i < d.sections; ++i) {
      auto& s = a.sections[i];
      s.along = unit(a.sections[std::min(i + 1, d.sections - 1)].centre - a.sections[std::max(i - 1, 0)].centre);
      side = side - s.along * dot(side, s.along);
      if (norm(side) < .05f) side = cross(s.along, {1, 0, 0});
      side = s.side = unit(side);
      s.up = cross(s.along, side);
    }
  }

  std::array<float, kMaxRays> cosine, sine;
  for (int j = 0; j < d.rays; ++j) { cosine[j] = std::cos(2 * kPi * f(j) / f(d.rays)); sine[j] = std::sin(2 * kPi * f(j) / f(d.rays)); }
  for (std::size_t m = 0; m < shapes_.size(); ++m) {
    auto& a = shapes_[m];
    a.radius.resize(d.sections * d.rays);
    float previous = 0; a.volume = 0;
    std::array<const Shape*, 64> near; int count = 0;
    for (std::size_t o = 0; o < shapes_.size() && count < 64; ++o) if (o != m && !apart(a, shapes_[o])) near[count++] = &shapes_[o];
    for (int i = 0; i < d.sections; ++i) {
      const auto& s = a.sections[i];
      const float most = 2.f * std::max(s.size, std::sqrt(s.area / kPi));
      std::array<float, kMaxRays> limit;
      std::array<float, kMaxRays> grow;           // outline the section tries to keep
      const auto& rest = rest_[m];
      const float row = f(i) / f(d.sections - 1) * f(kRestSections - 1);
      for (int j = 0; j < d.rays; ++j) {
        limit[j] = wall_.empty() ? most : std::min(most, wall_[(m * d.sections + i) * d.rays + j]);
        grow[j] = 1;
        if (rest.radius.empty()) continue;
        const int y = std::min(kRestSections - 2, static_cast<int>(row));
        const float x = f(j) / f(d.rays) * f(kRestRays);
        const int k = static_cast<int>(x);
        const auto at = [&](int u, int v) { return rest.radius[u * kRestRays + v % kRestRays]; };
        grow[j] = std::lerp(std::lerp(at(y, k), at(y, k + 1), x - f(k)), std::lerp(at(y + 1, k), at(y + 1, k + 1), x - f(k)), row - f(y));
      }
      for (int o = 0; o < count; ++o) {
        Vec q; float size = 0; int there = 0;
        const float gap = closest(*near[o], s.centre, q, size, &there);
        if (gap > most + size) continue;
        // Both muscles are equally deep where |x-a|-ra = |x-b|-rb. Along a ray this has a closed form.
        const Vec v = q - s.centre;
        const float e = size - s.size;
        for (int j = 0; j < d.rays; ++j) {
          const Vec ray = s.side * cosine[j] + s.up * sine[j];
          const float down = 2 * (dot(ray, v) + e);
          float r = down > 1e-3f ? std::max(0.f, (gap * gap - e * e) / down) : limit[j];
          if (level == Level::full ? r > 2 * limit[j] : r >= limit[j]) continue;
          if (level != Level::coarse) {
            // Both paths are curves. Ask both for the depth at the same point, so that the two
            // muscles find the same surface whichever of them is being solved.
            const auto outside = [&](float x) {
              Vec w; float mine = 0, theirs = 0;
              const Vec p = s.centre + ray * x;
              int here = i, other = there;
              const float own = closest(a, p, w, mine, &here, 2) - mine;
              return own - closest(*near[o], p, w, theirs, &other, 4) + theirs;
            };
            float lo = 0, hi = std::min(limit[j], 1.25f * r + 2);
            if (outside(hi) <= 0) {
              if (hi >= limit[j]) continue;
              lo = hi; hi = limit[j];
              if (outside(hi) <= 0) continue;
            }
            const int steps = level == Level::full ? 7 : 4;
            for (int k = 0; k < steps; ++k) { const float mid = .5f * (lo + hi); (outside(mid) > 0 ? hi : lo) = mid; }
            r = lo;
          }
          limit[j] = std::min(limit[j], std::max(0.f, r - kFascia));
        }
      }
      for (int b = 0; b < static_cast<int>(body_.bones.size()); ++b) {
        if (bone_distance(b, s.centre) > most) continue;
        for (int j = 0; j < d.rays; ++j) {
          const Vec ray = s.side * cosine[j] + s.up * sine[j];
          float r = 0;
          for (int k = 0; k < 10 && r < limit[j]; ++k) {
            const float gap = bone_distance(b, s.centre + ray * r);
            if (gap < .15f) break;
            r += .85f * gap;
          }
          limit[j] = std::min(limit[j], r);
        }
      }
      // Fill what is left until the section has its area.
      const auto area = [&](float cap) {
        float sum = 0;
        for (int j = 0; j < d.rays; ++j) { const int n = (j + 1) % d.rays; sum += std::min(cap * grow[j], limit[j]) * std::min(cap * grow[n], limit[n]); }
        return sum * .5f * std::sin(2 * kPi / f(d.rays));
      };
      float lo = 0, hi = rest.radius.empty() ? most : 3.f;
      const bool packing = !wall_.empty();
      if (!packing)
      for (int k = 0; k < 9; ++k) { const float mid = .5f * (lo + hi); (area(mid) < s.area ? lo : hi) = mid; }
      for (int j = 0; j < d.rays; ++j) a.radius[i * d.rays + j] = std::min(hi * grow[j], limit[j]);
      const float now = area(hi);
      if (i) a.volume += .5f * (now + previous) * norm(s.centre - a.sections[i - 1].centre);
      previous = now;
    }
  }
  if (level != Level::full) return;
  // Paths that cross at an angle can still cut a corner. Pull those points back to the neighbour's
  // finished surface, one muscle after another, so that a pair never retreats twice.
  for (std::size_t m = 0; m < shapes_.size(); ++m) {
    auto& a = shapes_[m];
    for (std::size_t o = 0; o < shapes_.size(); ++o) {
      if (o == m || apart(a, shapes_[o])) continue;
      const auto& b = shapes_[o];
      for (int i = 1; i < d.sections - 1; ++i) {
        const auto& s = a.sections[i];
        Vec q; float size = 0;
        if (closest(b, s.centre, q, size) > 2.2f * (s.size + size) + 10) continue;
        for (int j = 0; j < d.rays; ++j) {
          float& r = a.radius[i * d.rays + j];
          const Vec ray = s.side * cosine[j] + s.up * sine[j];
          for (int k = 0; k < 4; ++k) {
            const float depth = muscle_distance(static_cast<int>(o), s.centre + ray * r);
            if (depth > -.3f || r <= .2f) break;
            r = std::max(.2f, r + 1.2f * depth);
          }
        }
      }
    }
    float previous = 0; a.volume = 0;
    for (int i = 0; i < d.sections; ++i) {
      float now = 0;
      for (int j = 0; j < d.rays; ++j) now += a.radius[i * d.rays + j] * a.radius[i * d.rays + (j + 1) % d.rays];
      now *= .5f * std::sin(2 * kPi / f(d.rays));
      if (i) a.volume += .5f * (now + previous) * norm(a.sections[i].centre - a.sections[i - 1].centre);
      previous = now;
    }
  }
}

void Solver::pack(std::span<const Pose> poses, std::span<const float> skin, std::span<const int> tri, float fat) {
  for (auto& r : rest_) r = {};
  wall_.clear();
  solve(poses, Level::full);
  const auto point = [&](int i) { return Vec{skin[3 * i], skin[3 * i + 1], skin[3 * i + 2]}; };
  std::vector<float> wall(shapes_.size() * kRestSections * kRestRays, 1e9f);
  for (std::size_t m = 0; m < shapes_.size(); ++m)
    for (int i = 0; i < kRestSections; ++i) {
      const auto& s = shapes_[m].sections[i];
      float* out = &wall[(m * kRestSections + i) * kRestRays];
      for (std::size_t t3 = 0; t3 + 2 < tri.size(); t3 += 3) {
        const Vec a = point(tri[t3]) - s.centre, b = point(tri[t3 + 1]) - s.centre, c = point(tri[t3 + 2]) - s.centre;
        // Only triangles that cross the plane of the section can stop a ray in it.
        const float x = dot(a, s.along), y = dot(b, s.along), z = dot(c, s.along);
        if ((x > 0 && y > 0 && z > 0) || (x < 0 && y < 0 && z < 0)) continue;
        const Vec n = cross(b - a, c - a);
        for (int j = 0; j < kRestRays; ++j) {
          const float angle = 2 * kPi * f(j) / f(kRestRays);
          const Vec ray = s.side * std::cos(angle) + s.up * std::sin(angle);
          const float facing = dot(n, ray);
          if (facing <= 1e-6f) continue;                      // skin seen from the inside
          const float t = dot(n, a) / facing;
          if (t <= 0) continue;
          const Vec q = ray * t;
          if (dot(cross(b - a, q - a), n) < 0 || dot(cross(c - b, q - b), n) < 0 || dot(cross(a - c, q - c), n) < 0) continue;
          // The layer is measured across the skin, the ray may leave at an angle.
          out[j] = std::min(out[j], std::max(.35f * t, t - fat * norm(n) / facing));
        }
      }
    }
  wall_ = std::move(wall);
  solve(poses, Level::full);
  wall_.clear();
  for (std::size_t m = 0; m < shapes_.size(); ++m) {
    auto& r = rest_[m];
    const auto& a = shapes_[m];
    r.radius = a.radius;
    // Even out neighbouring sections; the solver closes any overlap this leaves.
    for (int i = 1; i < kRestSections - 1; ++i)
      for (int j = 0; j < kRestRays; ++j)
        r.radius[i * kRestRays + j] = .25f * a.radius[(i - 1) * kRestRays + j] + .5f * a.radius[i * kRestRays + j] + .25f * a.radius[(i + 1) * kRestRays + j];
    r.area.resize(kRestSections);
    for (int i = 0; i < kRestSections; ++i)
      for (int j = 0; j < kRestRays; ++j)
        r.area[i] += .5f * std::sin(2 * kPi / kRestRays) * r.radius[i * kRestRays + j] * r.radius[i * kRestRays + (j + 1) % kRestRays];
    const float step = r.length / (kRestSections - 1);
    for (int i = 0; i < kRestSections; ++i) r.volume += r.area[i] * step * (i && i < kRestSections - 1 ? 1.f : .5f);
  }
  solve(poses, Level::full);
}

float Solver::radius_at(const Shape& a, int i, Vec p, float& along) const noexcept {
  const auto& s = a.sections[i];
  const Vec v = p - s.centre;
  along = dot(v, s.along);
  const float angle = (std::atan2(dot(v, s.up), dot(v, s.side)) / (2 * kPi) + 1) * f(rays_);
  const int j = static_cast<int>(angle);
  return std::lerp(a.radius[i * rays_ + j % rays_], a.radius[i * rays_ + (j + 1) % rays_], angle - f(j));
}

float Solver::muscle_distance(int index, Vec p) const noexcept {
  const auto& a = shapes_[index];
  const int n = static_cast<int>(a.sections.size());
  float best = 1e18f; int k = 0;
  for (int i = 0; i < n; ++i) {
    const Vec v = a.sections[i].centre - p;
    if (const float q = dot(v, v); q < best) { best = q; k = i; }
  }
  const float ahead = dot(p - a.sections[k].centre, a.sections[k].along);
  const int o = std::clamp(ahead > 0 ? k + 1 : k - 1, 0, n - 1);
  float x, y;
  const float r = radius_at(a, k, p, x), q = radius_at(a, o, p, y);
  const float t = std::abs(x) + std::abs(y) > 1e-5f && x * y < 0 ? std::abs(x) / (std::abs(x) + std::abs(y)) : 0;
  const Vec c = a.sections[k].centre + (a.sections[o].centre - a.sections[k].centre) * t;
  return norm(p - c) - std::lerp(r, q, t);
}

float Solver::distance(Vec p) const noexcept {
  float best = 1e9f;
  for (int i = 0; i < static_cast<int>(shapes_.size()); ++i) best = std::min(best, muscle_distance(i, p));
  for (int i = 0; i < static_cast<int>(body_.bones.size()); ++i) best = std::min(best, bone_distance(i, p));
  return best;
}

Skin Solver::bind(std::span<const float> skin, std::span<const int> tri, float reach) const {
  Skin out;
  const int n = static_cast<int>(skin.size() / 3);
  out.muscle.assign(n * Skin::kNear, -1); out.fat.resize(n); out.hold.resize(n); out.first.assign(n + 1, 0);
  for (int v = 0; v < n; ++v) {
    const Vec p{skin[3 * v], skin[3 * v + 1], skin[3 * v + 2]};
    std::vector<std::pair<float, int>> d;
    for (int m = 0; m < static_cast<int>(shapes_.size()); ++m) d.emplace_back(muscle_distance(m, p), m);
    std::sort(d.begin(), d.end());
    float best = d.empty() ? 1e9f : d[0].first;
    for (int k = 0; k < Skin::kNear && k < static_cast<int>(d.size()); ++k)
      if (d[k].first < reach + 25) out.muscle[v * Skin::kNear + k] = static_cast<std::int16_t>(d[k].second);
    for (int b = 0; b < static_cast<int>(body_.bones.size()); ++b) best = std::min(best, bone_distance(b, p));
    out.fat[v] = best;
    out.hold[v] = std::clamp((reach - best) / (.4f * reach), 0.f, 1.f);
  }
  std::vector<std::pair<int, int>> links;
  for (std::size_t f = 0; f + 2 < tri.size(); f += 3)
    for (int k = 0; k < 3; ++k) { const int a = tri[f + k], b = tri[f + (k + 1) % 3]; links.emplace_back(a, b); links.emplace_back(b, a); }
  std::sort(links.begin(), links.end());
  links.erase(std::unique(links.begin(), links.end()), links.end());
  for (const auto& [a, b] : links) { ++out.first[a + 1]; out.edges.push_back(b); }
  for (int v = 0; v < n; ++v) out.first[v + 1] += out.first[v];
  return out;
}

void Solver::cover(const Skin& skin, std::span<float> x, std::span<const float> normals, Genes genes) const {
  if (rays_ == 0) return;
  const int n = static_cast<int>(skin.fat.size());
  const std::vector<float> base(x.begin(), x.end());
  std::vector<float> move(n), next(n);
  // Fat bridges the gaps between muscles, so skin is pushed out freely but sinks only a little.
  constexpr float sink = -5, rise = 26;
  const int rounds = rays_ >= kMaxRays ? 4 : 2, wide = 6 + static_cast<int>(6 * genes.fat);
  const auto smooth = [&](int passes) {
    for (int pass = 0; pass < passes; ++pass) {
      for (int v = 0; v < n; ++v) {
        float sum = move[v]; int count = 1;
        for (int e = skin.first[v]; e < skin.first[v + 1]; ++e) { sum += move[skin.edges[e]]; ++count; }
        next[v] = sum / f(count);
      }
      move.swap(next);
    }
  };
  for (int round = 0; round < rounds; ++round) {
    const bool last = round == rounds - 1;
    for (int v = 0; v < n; ++v) {
      if (skin.hold[v] <= 0) continue;
      const Vec p{x[3 * v], x[3 * v + 1], x[3 * v + 2]};
      float best = 1e9f;
      for (int k = 0; k < Skin::kNear; ++k)
        if (const int m = skin.muscle[v * Skin::kNear + k]; m >= 0) best = std::min(best, muscle_distance(m, p));
      for (int b = 0; b < static_cast<int>(body_.bones.size()); ++b) best = std::min(best, bone_distance(b, p));
      if (best > 1e8f) continue;
      const float fat = skin.fat[v] * genes.fat;
      // The last round only lifts skin that a muscle still touches.
      const float miss = last ? std::clamp(std::min(fat, 2.f) - best, 0.f, 6.f) : fat - best;
      move[v] = std::clamp(move[v] + miss * skin.hold[v], sink, rise);
    }
    smooth(last ? 2 : std::max(3, wide >> round));
    for (int v = 0; v < n; ++v)
      for (int k = 0; k < 3; ++k) x[3 * v + k] = base[3 * v + k] + normals[3 * v + k] * move[v];
  }
}
}  // namespace rengine::lsg::living
