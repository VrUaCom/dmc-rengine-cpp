#include "rengine/lsg/living_body.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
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
// p turned with `above` and then by a share of the turn that takes it to `below`, about the centre.
Vec turn_part(const Pose& above, const Pose& below, Vec centre, Vec p, float share) {
  const auto column = [](const Pose& a, int c) { return c == 0 ? Vec{a.row[0].x, a.row[1].x, a.row[2].x} : c == 1 ? Vec{a.row[0].y, a.row[1].y, a.row[2].y} : Vec{a.row[0].z, a.row[1].z, a.row[2].z}; };
  // Relative turn in the frame of the joint above.
  float m[3][3];
  for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) m[i][j] = dot(column(above, i), column(below, j));
  const float angle = std::acos(std::clamp(.5f * (m[0][0] + m[1][1] + m[2][2] - 1), -1.f, 1.f));
  Vec v = p - centre;
  const Vec raw{m[2][1] - m[1][2], m[0][2] - m[2][0], m[1][0] - m[0][1]};
  if (angle > 1e-4f && norm(raw) > 1e-5f) {
    const Vec k = raw * (1 / norm(raw));
    const float a = angle * share, c = std::cos(a), s = std::sin(a);
    v = v * c + cross(k, v) * s + k * (dot(k, v) * (1 - c));
  }
  const Vec at = apply(above, centre), to = apply(below, centre);
  return at + (to - at) * share + Vec{dot(above.row[0], v), dot(above.row[1], v), dot(above.row[2], v)};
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

Level level_for(float pixels_per_mm) noexcept {
  return pixels_per_mm > .8f ? Level::full : pixels_per_mm > .3f ? Level::reduced
       : pixels_per_mm > .1f ? Level::coarse : Level::skinning;
}

Solver::Solver(Body body) : body_(std::move(body)) {
  for (const auto& m : body_.muscles) {
    if (m.path.size() < 2 || !(m.volume > 0)) throw std::invalid_argument(m.name);
    rest_.emplace_back();
  }
}

// At least this far, from the box alone: a cheap answer for bones that are not near.
float Solver::bone_clearance(int index, Vec p) const noexcept {
  const auto& b = body_.bones[index];
  const Vec v = undo(bone_poses_[index], p) - b.middle;
  float sum = 0;
  const float low[3]{b.corner.x, b.corner.y, b.corner.z};
  for (int a = 0; a < 3; ++a) {
    // Two cells around the bone are empty.
    const float x = dot(v, b.axes[a]), from = low[a] + 2 * b.cell, to = low[a] + f(b.size[a] - 3) * b.cell;
    const float away = std::max({from - x, x - to, 0.f});
    sum += away * away;
  }
  return std::sqrt(sum) - std::max(0.f, bone_grow_);
}

float Solver::bone_distance(int index, Vec p, Vec* outward) const noexcept {
  const auto& pose = bone_poses_[index];
  const float d = body_.bones[index].distance(undo(pose, p), outward) - bone_grow_;
  if (outward) *outward = {dot(pose.row[0], *outward), dot(pose.row[1], *outward), dot(pose.row[2], *outward)};
  return d;
}

void Solver::solve(std::span<const Pose> poses, Level level, Genes genes, std::span<const float> tension) {
  const Detail d = detail(level);
  rays_ = level == Level::skinning ? 0 : d.rays;
  bone_grow_ = genes.bone;
  bone_poses_.clear();
  for (const auto& b : body_.bones) bone_poses_.push_back(poses[b.joint]);
  shapes_.resize(body_.muscles.size());
  if (level == Level::skinning) return;

  // Where a point of a path stands now.
  const auto stand = [&](const Muscle& muscle, int i) {
    const auto& point = muscle.path[i];
    const Vec there = apply(poses[point.joint], point.rest);
    if (i == 0 || i + 1 == static_cast<int>(muscle.path.size())) return there;
    for (const auto& h : body_.hinges) {
      if (point.joint != h.above && point.joint != h.below) continue;
      const float x = .5f + .5f * dot(point.rest - h.centre, h.along) / h.reach;
      if (x <= 0 || x >= 1) continue;
      return turn_part(poses[h.above], poses[h.below], h.centre, point.rest, x * x * (3 - 2 * x));
    }
    return there;
  };

  // Paths: a Catmull-Rom curve through points that move with the bones, resampled evenly.
  for (std::size_t m = 0; m < shapes_.size(); ++m) {
    const auto& muscle = body_.muscles[m];
    auto& shape = shapes_[m];
    std::array<Vec, 12> p;
    const int n = static_cast<int>(std::min(muscle.path.size(), p.size()));
    for (int i = 0; i < n; ++i) p[i] = stand(muscle, i);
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
    const float grown = genes.muscle * (m < genes.muscles.size() ? genes.muscles[m] : 1.f);
    shape.target = (rest.area.empty() ? muscle.volume : rest.volume) * grown;
    const float thick = std::sqrt(shape.rest_length / shape.length * grown);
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
          const float want = .62f * s.size;
          if (bone_clearance(b, s.centre) >= want) continue;
          const float gap = bone_distance(b, s.centre);
          if (gap >= want) continue;
          Vec g;
          bone_distance(b, s.centre, &g);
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

  const float corner = 1 + 3.f / f(d.rays);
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
        if (bone_clearance(b, s.centre) > most) continue;
        const float open = bone_distance(b, s.centre);              // free space every ray starts with
        if (open > most) continue;
        for (int j = 0; j < d.rays; ++j) {
          const Vec ray = s.side * cosine[j] + s.up * sine[j];
          float r = std::max(0.f, .85f * open);
          for (int k = 1; k < 10 && open >= .15f && r < limit[j]; ++k) {
            const float gap = bone_distance(b, s.centre + ray * r);
            if (gap < .15f) break;
            r += .85f * gap;
          }
          limit[j] = std::min(limit[j], r);
        }
      }
      // Fill what is left until the section has its area.
      // Muscle is soft: it does not end in a thin spike where neighbours leave a corner free.
      for (int turn = 0; turn < 2; ++turn) {
        for (int j = 0; j < 2 * d.rays; ++j) limit[(j + 1) % d.rays] = std::min(limit[(j + 1) % d.rays], corner * limit[j % d.rays] + 1);
        for (int j = 2 * d.rays; j > 0; --j) limit[(j - 1) % d.rays] = std::min(limit[(j - 1) % d.rays], corner * limit[j % d.rays] + 1);
      }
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
  // The fascia pushes: a tendon whose middle ended up inside a larger muscle slides to its surface.
  for (std::size_t m = 0; m < shapes_.size(); ++m) {
    auto& a = shapes_[m];
    std::array<Vec, 24> push{};
    for (int i = 1; i < d.sections - 1; ++i) {
      const auto& s = a.sections[i];
      for (std::size_t o = 0; o < shapes_.size(); ++o) {
        if (o == m || apart(a, shapes_[o])) continue;
        Vec q; float size = 0;
        const float gap = closest(shapes_[o], s.centre, q, size);
        if (size < s.size || gap > 3 * size + 5 || gap < 1e-3f) continue;
        const float depth = muscle_distance(static_cast<int>(o), s.centre);
        if (depth < 1) push[i] = push[i] + (s.centre - q) * ((1 - depth) / gap);
      }
    }
    for (int i = 1; i < d.sections - 1; ++i) {
      const Vec side = (push[i - 1] + push[i + 1]) * .5f;           // the path stays smooth
      a.sections[i].centre = a.sections[i].centre + (norm(side) > norm(push[i]) ? (side + push[i]) * .5f : push[i]);
    }
  }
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
  // A path drawn too close to the skin would leave no room for its muscle: move it deeper.
  std::vector<Vec> outward(skin.size() / 3);
  for (std::size_t t = 0; t + 2 < tri.size(); t += 3) {
    const Vec a = point(tri[t]), n = cross(point(tri[t + 1]) - a, point(tri[t + 2]) - a);
    for (int k = 0; k < 3; ++k) outward[tri[t + k]] = outward[tri[t + k]] + n;
  }
  for (auto& n : outward) n = n * (1 / std::max(norm(n), 1e-6f));
  for (int pass = 0; pass < 6; ++pass) {
    bool moved = false;
    for (std::size_t m = 0; m < shapes_.size(); ++m) {
      auto& path = body_.muscles[m].path;
      std::vector<Vec> push(path.size());
      std::vector<Vec> place(path.size());
      for (std::size_t k = 0; k < path.size(); ++k) {
        const auto& pose = poses[path[k].joint];
        const Vec q = path[k].rest;
        place[k] = Vec{dot(pose.row[0], q), dot(pose.row[1], q), dot(pose.row[2], q)} + pose.move;
      }
      for (const auto& s : shapes_[m].sections) {
        float best = 1e18f; int v = 0;
        for (std::size_t i = 0; i < outward.size(); ++i) {
          const Vec d = point(static_cast<int>(i)) - s.centre;
          if (const float q = dot(d, d); q < best) { best = q; v = static_cast<int>(i); }
        }
        const float inside = dot(point(v) - s.centre, outward[v]), need = .6f * fat + .6f * std::min(s.size, 20.f);
        if (inside >= need) continue;
        std::size_t k = 0;
        for (std::size_t i = 1; i < path.size(); ++i) if (norm(place[i] - s.centre) < norm(place[k] - s.centre)) k = i;
        const Vec deeper = outward[v] * (inside - need);
        if (norm(deeper) > norm(push[k])) push[k] = deeper;
      }
      for (std::size_t k = 0; k < path.size(); ++k) {
        if (norm(push[k]) < .2f) continue;
        const auto& row = poses[path[k].joint].row;
        const Vec d = push[k] * .7f;
        path[k].rest = path[k].rest + row[0] * d.x + row[1] * d.y + row[2] * d.z;
        moved = true;
      }
      rest_[m] = {};
    }
    if (!moved) break;
    solve(poses, Level::full);
  }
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

float Solver::muscle_distance(int index, Vec p, Vec* middle) const noexcept {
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
  if (middle) *middle = c;
  return norm(p - c) - std::lerp(r, q, t);
}

float Solver::distance(Vec p) const noexcept {
  float best = 1e9f;
  for (int i = 0; i < static_cast<int>(shapes_.size()); ++i) best = std::min(best, muscle_distance(i, p));
  for (int i = 0; i < static_cast<int>(body_.bones.size()); ++i) best = std::min(best, bone_distance(i, p));
  return best;
}

float Solver::under(const Skin& skin, int v, Vec p, float fill) const noexcept {
  const int muscles = static_cast<int>(shapes_.size());
  std::array<float, Skin::kNear> d{};
  std::array<Vec, Skin::kNear> middle{};
  std::array<int, Skin::kNear> id{};
  int count = 0;
  for (int k = 0; k < Skin::kNear; ++k) {
    const int i = skin.near[static_cast<std::size_t>(v * Skin::kNear + k)];
    if (i < 0) break;
    id[count] = i;
    d[count] = i < muscles ? muscle_distance(i, p, &middle[count]) : bone_distance(i - muscles, p);
    ++count;
  }
  if (!count) return 1e9f;
  // Bundles of a wide muscle are joined by a sheet: a rounded cone between their nearest sections.
  const auto single = d;
  for (int i = 0; i < count; ++i)
    for (int j = 0; j < count; ++j) {
      if (id[j] != id[i] + 1 || id[j] >= muscles || !body_.muscles[id[i]].fan || body_.muscles[id[i]].fan != body_.muscles[id[j]].fan) continue;
      const Vec e = middle[j] - middle[i];
      const float t = std::clamp(dot(p - middle[i], e) / std::max(1e-6f, dot(e, e)), 0.f, 1.f);
      const float a = norm(p - middle[i]) - single[i], b = norm(p - middle[j]) - single[j];
      const float sheet = norm(p - middle[i] - e * t) - std::lerp(a, b, t);
      d[i] = std::min(d[i], sheet); d[j] = std::min(d[j], sheet);
    }
  float best = d[0];
  for (int k = 1; k < count; ++k) best = std::min(best, d[k]);
  float sum = 0;
  for (int k = 0; k < count; ++k) sum += std::exp((best - d[k]) / fill);
  return best - fill * std::log(sum);
}

Skin Solver::bind(std::span<const float> skin, std::span<const int> tri, float reach) const {
  Skin out;
  const int n = static_cast<int>(skin.size() / 3), muscles = static_cast<int>(shapes_.size());
  out.near.assign(static_cast<std::size_t>(n * Skin::kNear), -1);
  out.fat.resize(n); out.fill.resize(n); out.hold.resize(n); out.first.assign(n + 1, 0);
  for (int v = 0; v < n; ++v) {
    const Vec p{skin[3 * v], skin[3 * v + 1], skin[3 * v + 2]};
    std::vector<std::pair<float, int>> d;
    for (int m = 0; m < muscles; ++m) d.emplace_back(muscle_distance(m, p), m);
    for (int b = 0; b < static_cast<int>(body_.bones.size()); ++b) d.emplace_back(bone_distance(b, p), muscles + b);
    std::sort(d.begin(), d.end());
    const float best = d.empty() ? 1e9f : d[0].first;
    for (int k = 0; k < Skin::kNear && k < static_cast<int>(d.size()); ++k)
      if (d[k].first < best + 25 && d[k].first < reach + 25) out.near[v * Skin::kNear + k] = static_cast<std::int16_t>(d[k].second);
    out.fill[v] = std::clamp(.4f * best, 2.f, 12.f);
    out.fat[v] = under(out, v, p, out.fill[v]);
    out.hold[v] = std::clamp((reach - best) / (.4f * reach), 0.f, 1.f);
  }
  std::vector<std::pair<int, int>> links;
  for (std::size_t t = 0; t + 2 < tri.size(); t += 3)
    for (int k = 0; k < 3; ++k) { const int a = tri[t + k], b = tri[t + (k + 1) % 3]; links.emplace_back(a, b); links.emplace_back(b, a); }
  std::sort(links.begin(), links.end());
  links.erase(std::unique(links.begin(), links.end()), links.end());
  for (const auto& [a, b] : links) { ++out.first[a + 1]; out.edges.push_back(b); }
  for (int v = 0; v < n; ++v) out.first[v + 1] += out.first[v];
  // The edge of the region fades out over about 40 mm, whatever the size of the triangles.
  const std::vector<float> hard = out.hold;
  for (int sweep = 0; sweep < 40; ++sweep)
    for (int v = 0; v < n; ++v) {
      if (out.near[v * Skin::kNear] < 0) { out.hold[v] = 0; continue; }
      const int from = out.first[v], to = out.first[v + 1];
      float sum = hard[v], weight = 1;
      for (int e = from; e < to; ++e) {
        const int o = out.edges[e];
        const float x = skin[3 * v] - skin[3 * o], y = skin[3 * v + 1] - skin[3 * o + 1], z = skin[3 * v + 2] - skin[3 * o + 2];
        const float w = std::min(40.f, 625.f / std::max(4.f, x * x + y * y + z * z)) / f(to - from);
        sum += w * out.hold[o]; weight += w;
      }
      out.hold[v] = sum / weight;
    }
  for (auto& h : out.hold) h = h > .97f ? 1.f : std::clamp(1.25f * h - .2125f, 0.f, 1.f);
  out.even = out.fat;
  std::vector<float> next = out.even;
  for (int pass = 0; pass < 12; ++pass) {
    for (int v = 0; v < n; ++v) {
      if (out.hold[v] <= 0) continue;
      float sum = out.even[v]; int count = 1;
      for (int e = out.first[v]; e < out.first[v + 1]; ++e)
        if (const int o = out.edges[e]; out.hold[o] > 0) { sum += out.even[o]; ++count; }
      next[v] = sum / f(count);
    }
    out.even.swap(next);
  }
  return out;
}

void Solver::cover(const Skin& skin, std::span<float> x, std::span<const float> normals, Genes genes) const {
  if (rays_ == 0) return;
  const int n = static_cast<int>(skin.fat.size()), muscles = static_cast<int>(shapes_.size());
  const auto at = [](std::span<const float> a, int v) { return Vec{a[3 * v], a[3 * v + 1], a[3 * v + 2]}; };
  // How thick the fat should be over every vertex.
  std::vector<int> held;
  std::vector<float> layer(n), fill(n), move(n), next(n);
  for (int v = 0; v < n; ++v) {
    if (skin.hold[v] <= 0 || skin.near[v * Skin::kNear] < 0) continue;
    held.push_back(v);
    float sum = 0, weight = 0;
    for (int k = 0; k < Skin::kNear; ++k) {
      const int m = skin.near[v * Skin::kNear + k];
      if (m < 0) break;
      const float w = 1.f / f(1 + k);
      sum += w * (m < static_cast<int>(genes.fats.size()) && m < muscles ? genes.fats[m] : 1.f);
      weight += w;
    }
    const float fat = genes.fat * sum / weight;
    const float show = genes.definition * skin.hold[v] * skin.hold[v];    // no ridge where the region ends
    layer[v] = std::max(1.f, std::lerp(skin.fat[v], skin.even[v], show) * fat);
    fill[v] = skin.fill[v] * std::lerp(1.f, .5f, show) * std::clamp(fat, .25f, 3.f);
  }
  // Directions evened out over the neighbours, so that skin in a crease does not cross itself.
  std::vector<Vec> way(n), base(n);
  std::vector<float> room(skin.edges.size()), pull(skin.edges.size());
  for (const int v : held) {
    base[v] = at(x, v);
    Vec sum = at(normals, v);
    for (int e = skin.first[v]; e < skin.first[v + 1]; ++e) {
      sum = sum + at(normals, skin.edges[e]);
      const float length = norm(at(x, skin.edges[e]) - base[v]);
      room[e] = .6f * length;
      const float spread = 5 + 1.2f * std::min(layer[v], 24.f) * (1 - .7f * genes.definition);
      pull[e] = std::min(30.f, spread * spread / std::max(length * length, 4.f)) / f(skin.first[v + 1] - skin.first[v]);
    }
    way[v] = sum * (1 / std::max(norm(sum), 1e-6f));
  }
  constexpr float sink = -20, rise = 40;
  const int rounds = rays_ >= kMaxRays ? 5 : 3;
  for (int round = 0; round < rounds; ++round) {
    for (const int v : held) {
      const float miss = layer[v] - under(skin, v, base[v] + way[v] * move[v], fill[v]);
      move[v] = std::clamp((move[v] + miss) * skin.hold[v], sink, rise);
    }
    // Skin and fat are one elastic sheet: it minimises the miss plus its own bending over a length that
    // grows with the fat. The length is in mm, so finer triangles give the same shape, only smoother.
    next = move;
    for (int sweep = 0; sweep < 8; ++sweep)
      for (const int v : held) {
        float sum = next[v], weight = 1;
        for (int e = skin.first[v]; e < skin.first[v + 1]; ++e) { sum += pull[e] * move[skin.edges[e]]; weight += pull[e]; }
        move[v] = sum / weight;
      }
    // It stretches only so far between neighbours. This is what keeps it from tearing into folds.
    for (int pass = 0; pass < 4; ++pass)
      for (const int v : held) {
        float low = -1e9f, high = 1e9f;
        for (int e = skin.first[v]; e < skin.first[v + 1]; ++e) {
          low = std::max(low, move[skin.edges[e]] - room[e]);
          high = std::min(high, move[skin.edges[e]] + room[e]);
        }
        move[v] = low > high ? .5f * (low + high) : std::clamp(move[v], low, high);
      }
  }
  const std::vector<float> before(x.begin(), x.end());
  std::vector<float> dip(n), reach(n);              // reach: length of the edges around a vertex
  const auto hollow = [&](std::span<const float> a, int v) {   // how far a vertex lies under its neighbours
    Vec sum{};
    const int from = skin.first[v], to = skin.first[v + 1];
    for (int e = from; e < to; ++e) sum = sum + at(a, skin.edges[e]);
    return to > from ? dot(sum * (1 / f(to - from)) - at(a, v), way[v]) : 0.f;
  };
  const auto place = [&] {
    for (const int v : held) {
      const Vec p = base[v] + way[v] * move[v];
      x[3 * v] = p.x; x[3 * v + 1] = p.y; x[3 * v + 2] = p.z;
    }
  };
  for (const int v : held) {
    dip[v] = hollow(before, v);
    for (int e = skin.first[v]; e < skin.first[v + 1]; ++e) reach[v] += room[e] / .6f / f(skin.first[v + 1] - skin.first[v]);
  }
  place();
  // Fat bridges the pits and rounds the peaks that the resting surface did not have.
  for (int pass = 0; pass < rounds; ++pass) {
    for (const int v : held) {
      float extra = hollow(x, v) - dip[v];
      const float relief = (.03f + .13f * genes.definition) * reach[v];     // what may stay visible
      extra = extra > 0 ? std::max(0.f, extra - relief) : std::min(0.f, extra + 1.5f * relief);
      next[v] = move[v] + extra * .6f * skin.hold[v];
    }
    for (const int v : held) move[v] = next[v];
    place();
  }
}

Dna::Dna(const Body& body) {
  genes_ = {{"muscle", "body", .5f, 1.8f, 1}, {"fat", "body", .2f, 3, 1}, {"definition", "body", 0, 1, 0}, {"bone", "body", -2, 4, 0}};
  std::vector<const char*> groups;
  for (const auto& m : body.muscles) {
    std::size_t g = 0;
    while (g < groups.size() && std::strcmp(groups[g], m.group) != 0) ++g;
    if (g == groups.size()) groups.push_back(m.group);
    group_.push_back(static_cast<int>(g));
  }
  groups_ = static_cast<int>(groups.size());
  for (const char* g : groups) genes_.push_back({g, "muscle group", .5f, 1.8f, 1});
  for (const char* g : groups) genes_.push_back({g, "fat over group", .3f, 3, 1});
  for (const auto& m : body.muscles) genes_.push_back({m.name, m.group, .5f, 1.8f, 1});
  for (const auto& g : genes_) values_.push_back(g.normal);
  muscles_.resize(group_.size()); fats_.resize(group_.size());
}

void Dna::set(int gene, float value) {
  const auto& g = genes_.at(static_cast<std::size_t>(gene));
  values_[static_cast<std::size_t>(gene)] = std::isfinite(value) ? std::clamp(value, g.low, g.high) : g.normal;
}

int Dna::find(const char* name) const noexcept {
  for (std::size_t i = 0; i < genes_.size(); ++i) if (std::strcmp(genes_[i].name, name) == 0) return static_cast<int>(i);
  return -1;
}

Genes Dna::read() noexcept {
  for (std::size_t m = 0; m < group_.size(); ++m) {
    const auto g = static_cast<std::size_t>(group_[m]), n = static_cast<std::size_t>(groups_);
    muscles_[m] = values_[4 + g] * values_[4 + 2 * n + m];
    fats_[m] = values_[4 + n + g];
  }
  return {values_[0], values_[1], values_[2], muscles_, fats_, values_[3]};
}
}  // namespace rengine::lsg::living
