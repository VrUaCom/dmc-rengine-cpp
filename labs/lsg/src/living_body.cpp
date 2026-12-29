#include "rengine/lsg/living_body.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <numbers>
#include <queue>
#include <stdexcept>

namespace rengine::lsg::living {
namespace {
constexpr float kPi = std::numbers::pi_v<float>, kFascia = .4f;  // half of the gap between muscles at rest: fascia and the fat between them
constexpr int kAlong = 48, kAround = 32, kMaxRays = 24;

Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
constexpr float f(int i) { return static_cast<float>(i); }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float norm(Vec a) { return std::sqrt(dot(a, a)); }
Vec unit(Vec a) { const float n = norm(a); return n > 1e-6f ? a * (1 / n) : Vec{0, 1, 0}; }
Vec column(const Pose& p, int i) { return i == 0 ? Vec{p.row[0].x, p.row[1].x, p.row[2].x} : i == 1 ? Vec{p.row[0].y, p.row[1].y, p.row[2].y} : Vec{p.row[0].z, p.row[1].z, p.row[2].z}; }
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
struct Detail { int sections, rays, settle; };
Detail detail(Level level) {
  switch (level) {
    case Level::full: return {24, 24, 9};
    case Level::reduced: return {14, 14, 4};
    default: return {8, 8, 2};
  }
}
}  // namespace

Level level_for(float pixels_per_mm) noexcept {
  return pixels_per_mm > .8f ? Level::full : pixels_per_mm > .3f ? Level::reduced
       : pixels_per_mm > .1f ? Level::coarse : Level::skinning;
}

// What never changes its shape, or is too small to be worth it, rides on its two bones: from the one it starts on over
// to the one it ends on.
void Solver::ride(std::size_t m, std::span<const Pose> poses, int sections, int rays, Shape& out) const {
  const Shape& from = still_[m];
  const auto& path = body_.muscles[m].path;
  const Pose &a = poses[path.front().joint], &b = poses[path.back().joint];
  const bool two = path.front().joint != path.back().joint;
  const auto turn = [](const Pose& p, Vec v) { return Vec{dot(p.row[0], v), dot(p.row[1], v), dot(p.row[2], v)}; };
  const int whole = static_cast<int>(from.sections.size()), round = static_cast<int>(from.radius.size()) / whole;
  out.length = from.length; out.rest_length = from.rest_length; out.target = from.target; out.volume = from.volume;
  out.sections.resize(static_cast<std::size_t>(sections));
  out.radius.resize(static_cast<std::size_t>(sections * rays));
  // Breathing moves it on as well: every place along it goes as the points of its path do.
  const auto* give = give_.points.empty() ? nullptr : &give_.points[m];
  std::vector<float> run;
  if (give) { run.push_back(0); for (std::size_t i = 1; i < path.size(); ++i) run.push_back(run.back() + norm(path[i].rest - path[i - 1].rest)); }
  const auto given = [&](float t) {
    if (!give) return Vec{};
    std::size_t k = 0;
    while (k + 2 < run.size() && run[k + 1] < t * run.back()) ++k;
    return (*give)[k] + ((*give)[k + 1] - (*give)[k]) * std::clamp((t * run.back() - run[k]) / std::max(1e-3f, run[k + 1] - run[k]), 0.f, 1.f);
  };
  for (int i = 0; i < sections; ++i) {
    const float t = f(i) / f(sections - 1), row = t * f(whole - 1);
    const int k = std::min(whole - 2, static_cast<int>(row));
    const auto &u = from.sections[k], &w = from.sections[k + 1];
    const float q = row - f(k);
    const auto carried = [&](Vec p) { const Vec x = apply(a, p); return two ? x + (apply(b, p) - x) * t : x; };
    const auto turned = [&](Vec v) { const Vec x = turn(a, v); return two ? x + (turn(b, v) - x) * t : x; };
    auto& s = out.sections[i];
    s.centre = carried(u.centre + (w.centre - u.centre) * q + given(t));
    s.along = unit(turned(u.along + (w.along - u.along) * q));
    s.side = turned(u.side + (w.side - u.side) * q);
    s.side = unit(s.side - s.along * dot(s.side, s.along));
    s.up = cross(s.along, s.side);
    s.size = std::lerp(u.size, w.size, q);
    s.area = std::lerp(u.area, w.area, q);
    for (int j = 0; j < rays; ++j) {
      const float x = f(j) / f(rays) * f(round);
      const int c = static_cast<int>(x);
      const auto at = [&](int y, int z) { return from.radius[y * round + z % round]; };
      out.radius[i * rays + j] = std::lerp(std::lerp(at(k, c), at(k, c + 1), x - f(c)), std::lerp(at(k + 1, c), at(k + 1, c + 1), x - f(c)), q);
    }
  }
}

namespace {
bool pinned(const Muscle& m) { return m.scalp > 0 || m.slack < 0; }  // the path is where the table or the skull puts it
bool winds(const Muscle& m) { return std::ranges::any_of(m.path, [](const Point& q) { return (q.joint >= 1 && q.joint <= 3) || (q.joint >= 6 && q.joint <= 8); }); }
}  // namespace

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

void Solver::each(int count, const std::function<void(int)>& work) const {
  if (each_) each_(count, work);
  else for (int i = 0; i < count; ++i) work(i);
}

void Solver::move(Give give) {
  if (!give.bones.empty() && give.bones.size() != body_.bones.size()) throw std::invalid_argument("give: bones differ");
  if (!give.points.empty() && give.points.size() != body_.muscles.size()) throw std::invalid_argument("give: muscles differ");
  for (std::size_t m = 0; m < give.points.size(); ++m) if (give.points[m].size() != body_.muscles[m].path.size()) throw std::invalid_argument("give: a path differs");
  give_ = std::move(give);
}

void Solver::solve(std::span<const Pose> poses, Level level, Genes genes, std::span<const float> tension, std::span<const Solid> solids, Within within) {
  tension_.assign(tension.begin(), tension.end());
  solids_.assign(solids.begin(), solids.end());
  const float cushion = .4f * fat_ * genes.fat;                    // fat pressed between a muscle and a solid
  const Detail d = detail(level);
  rays_ = level == Level::skinning ? 0 : d.rays;
  bone_grow_ = genes.bone;
  bone_poses_.clear();
  for (const auto& b : body_.bones) bone_poses_.push_back(poses[b.joint]);
  for (std::size_t b = 0; b < give_.bones.size(); ++b) {           // first the movement at rest, then the joint
    const Pose joint = bone_poses_[b]; const Pose& own = give_.bones[b];
    for (std::size_t r = 0; r < 3; ++r) bone_poses_[b].row[r] = own.row[0] * joint.row[r].x + own.row[1] * joint.row[r].y + own.row[2] * joint.row[r].z;
    bone_poses_[b].move = apply(joint, own.move);
  }
  const float seam = kFascia * std::clamp(genes.fat, .5f, 4.f);    // fat also lies between muscles
  shapes_.resize(body_.muscles.size());
  if (level == Level::skinning) return;

  std::vector<Turn> turns;
  for (const auto& h : body_.hinges) turns.emplace_back(h, poses[h.above], poses[h.below]);
  // Where a point of a path stands now.
  const auto stand = [&](const Muscle& muscle, int i) {
    Point point = muscle.path[i];
    if (!give_.points.empty()) point.rest = point.rest + give_.points[static_cast<std::size_t>(&muscle - body_.muscles.data())][static_cast<std::size_t>(i)];
    const Vec there = apply(poses[point.joint], point.rest);
    if (i == 0 || i + 1 == static_cast<int>(muscle.path.size())) return there;
    for (const auto& h : body_.hinges) {
      if (point.joint != h.above && point.joint != h.below) continue;
      if (norm(point.rest - h.centre) > h.reach) continue;
      const Turn& turn = turns[static_cast<std::size_t>(&h - body_.hinges.data())];
      return turn.place(poses[h.above], point.rest, turn.share(point.rest));
    }
    return there;
  };

  // Bellies in a row share one line. Where the bones put its inner points decides how the line runs, not how far along it
  // each band of tendon stands: that is the same share of the way as at rest.
  std::vector<std::vector<Vec>> row(shapes_.size());
  for (std::size_t first = 0; first < shapes_.size(); ++first) {
    if (body_.muscles[first].row == 0 || !row[first].empty()) continue;
    std::vector<Vec> now, home;
    std::vector<std::size_t> members;
    for (std::size_t m = first; m < shapes_.size(); ++m) {
      if (body_.muscles[m].row != body_.muscles[first].row) continue;
      members.push_back(m);
      for (int i = 0; i < static_cast<int>(body_.muscles[m].path.size()); ++i) { now.push_back(stand(body_.muscles[m], i)); home.push_back(body_.muscles[m].path[i].rest); }
    }
    const auto run = [](const std::vector<Vec>& p) { std::vector<float> out(p.size()); for (std::size_t i = 1; i < p.size(); ++i) out[i] = out[i - 1] + norm(p[i] - p[i - 1]); return out; };
    const auto want = run(home);
    for (int turn = 0; turn < 4; ++turn) {                         // every turn also cuts the corners of a zigzag
      const auto have = run(now); const auto before = now;
      for (std::size_t i = 1, k = 0; i + 1 < now.size(); ++i) {
        const float s = want[i] / std::max(1e-3f, want.back()) * have.back();
        while (k + 2 < have.size() && have[k + 1] < s) ++k;
        const float step = have[k + 1] - have[k];
        now[i] = before[k] + (before[k + 1] - before[k]) * (step > 1e-6f ? std::clamp((s - have[k]) / step, 0.f, 1.f) : 0.f);
      }
    }
    auto from = now.begin();
    for (const std::size_t m : members) { const auto to = from + static_cast<std::ptrdiff_t>(body_.muscles[m].path.size()); row[m].assign(from, to); from = to; }
  }

  // Paths: a Catmull-Rom curve through points that move with the bones, resampled evenly.
  for (std::size_t m = 0; m < shapes_.size(); ++m) {
    const auto& muscle = body_.muscles[m];
    auto& shape = shapes_[m];
    if (still(m)) { ride(m, poses, d.sections, d.rays, shape); continue; }
    std::array<Vec, 12> p;
    const int n = static_cast<int>(std::min(muscle.path.size(), p.size()));
    for (int i = 0; i < n; ++i) p[i] = row[m].empty() ? stand(muscle, i) : row[m][static_cast<std::size_t>(i)];
    // Guides that ride on different bones may come to stand in a zigzag. A muscle under tone pulls itself straight: between
    // its guides it turns little more than at rest. Guides at a hinge stay, there it has to go around the joint.
    const auto turned_at = [](Vec a, Vec b, Vec c) { return std::acos(std::clamp(dot(unit(b - a), unit(c - b)), -1.f, 1.f)); };
    std::array<float, 12> most{};
    for (int i = 1; i + 1 < n; ++i) {
      most[i] = turned_at(muscle.path[i - 1].rest, muscle.path[i].rest, muscle.path[i + 1].rest) + .12f;
      for (const auto& h : body_.hinges)
        if ((muscle.path[i].joint == h.above || muscle.path[i].joint == h.below) && norm(muscle.path[i].rest - h.centre) <= h.reach) most[i] = 9;
    }
    // What runs on to the leg winds around the hip and the knee, also far from the hinge.
    for (int turn = 0; turn < 12 && !winds(muscle); ++turn)
      for (int i = 1; i + 1 < n; ++i) {
        const float now = turned_at(p[i - 1], p[i], p[i + 1]);
        if (now <= most[i]) continue;
        const float left = norm(p[i] - p[i - 1]), right = norm(p[i + 1] - p[i]);
        p[i] = p[i] + (p[i - 1] + (p[i + 1] - p[i - 1]) * (left / std::max(1e-3f, left + right)) - p[i]) * (.7f * (now - most[i]) / now);
      }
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
    // Tendons hardly change their length; the belly takes nearly all of it and so slides past its neighbours.
    const float head = std::max(0.f, muscle.tendon_start), tail = std::max(0.f, muscle.tendon_end), meat = 1 - head - tail, whole = shape.length / shape.rest_length;
    const float belly_part = std::clamp((whole - (head + tail)) / meat, std::min(.6f, whole), std::max(1.45f, whole));
    const float cord = head + tail > 1e-4f ? (whole - meat * belly_part) / (head + tail) : 1.f;
    std::array<float, 24> way{}, stretch{};                          // place along the path, and length here over length at rest
    for (int i = 0; i < d.sections; ++i) {
      const float u = f(i) / f(d.sections - 1);
      way[i] = shape.rest_length * (cord * std::min(u, head) + belly_part * std::clamp(u - head, 0.f, meat) + cord * std::max(0.f, u - 1 + tail));
    }
    for (int i = 0; i < d.sections; ++i) {
      const int a = std::max(0, i - 1), b = std::min(d.sections - 1, i + 1);
      stretch[i] = std::max(.2f, (way[b] - way[a]) / (shape.rest_length * f(b - a) / f(d.sections - 1)));
    }
    for (int i = 0, k = 0; i < d.sections; ++i) {
      const float s = way[i];
      while (k < fine - 1 && run[k + 1] < s) ++k;
      const float step = run[k + 1] - run[k];
      shape.sections[i].centre = line[k] + (line[k + 1] - line[k]) * (step > 0 ? (s - run[k]) / step : 0);
    }
    // Constant volume: a shorter muscle is thicker. Tension gathers the belly towards its middle.
    const float tight = m < tension.size() && !body_.muscles[m].cord ? 2 * std::clamp(tension[m], 0.f, 1.f) - 1 : 0.f;
    const float pull = tight > 0 ? tight : .35f * tight;
    float sum = 0, packed = 0;
    for (int i = 0; i < d.sections; ++i) {
      auto& s = shape.sections[i];
      const float at = f(i) / f(d.sections - 1), share = i && i < d.sections - 1 ? 1.f : .5f, full = belly(muscle, at);
      s.size = full;
      sum += full * share;
      // Tension moves volume from the ends into the middle.
      s.area = (rest.area.empty() ? full : sample(rest.area, at * (kRestSections - 1))) * (1 + pull * (.9f * full - .35f)) / stretch[i];
      packed += s.area * share * stretch[i];
    }
    const float grown = genes.muscle * (m < genes.muscles.size() ? genes.muscles[m] : 1.f);
    shape.target = (rest.area.empty() ? muscle.volume : rest.volume) * grown;
    const float rest_step = shape.rest_length / f(d.sections - 1);
    for (int i = 0; i < d.sections; ++i) {
      auto& s = shape.sections[i];
      s.size = std::sqrt(s.size * muscle.volume / (sum * rest_step) / kPi * grown / stretch[i]);
      s.area *= shape.target / (packed * rest_step);
    }
  }

  if (within.path) return;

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
  const std::size_t all = shapes_.size();
  // Bones that a muscle can touch at all, from their boxes.
  std::vector<std::vector<int>> beside(all);
  const auto neighbours = [&] {
    std::vector<std::pair<Vec, float>> ball;
    for (std::size_t b = 0; b < body_.bones.size(); ++b) {
      const auto& bone = body_.bones[b];
      const Vec half{.5f * bone.cell * f(bone.size[0] - 1), .5f * bone.cell * f(bone.size[1] - 1), .5f * bone.cell * f(bone.size[2] - 1)}, q = bone.corner + half;
      ball.emplace_back(apply(bone_poses_[b], bone.middle + bone.axes[0] * q.x + bone.axes[1] * q.y + bone.axes[2] * q.z), norm(half) + std::max(0.f, bone_grow_));
    }
    for (std::size_t m = 0; m < all; ++m) {
      beside[m].clear();
      const auto& a = shapes_[m];
      for (std::size_t b = 0; b < ball.size(); ++b) {
        const Vec c = ball[b].first; const float r = ball[b].second + 12;
        if (c.x + r > a.low.x && c.x - r < a.high.x && c.y + r > a.low.y && c.y - r < a.high.y && c.z + r > a.low.z && c.z - r < a.high.z) {
          if (!(body_.muscles[m].inner && body_.bones[b].role.part == Part::chest_wall)) beside[m].push_back(static_cast<int>(b));
        }
      }
    }
  };
  std::vector<std::array<Vec, 24>> pushes(all);
  // The posed skin as a wall around the muscles, and how thin the fat over a muscle may be pressed.
  std::unique_ptr<Shell> shell;
  if (within.skin && level != Level::coarse) shell = std::make_unique<Shell>(within.now, within.skin->triangles);
  const auto thin = [&](std::size_t m) { return .35f * fat_ * body_.muscles[m].cover * std::clamp(genes.fat, .3f, 1.5f); };
  std::vector<std::vector<int>> walls(all);
  std::vector<std::int8_t> hints(all * all * 24, -1);              // where on each other they were in the last pass
  const Pose* trunk = nullptr; Vec trunk_middle{};                  // the chest, to know which way is out on the back
  for (std::size_t b = 0; b < body_.bones.size(); ++b)
    if (body_.bones[b].role.part == Part::chest_wall) { trunk = &bone_poses_[b]; trunk_middle = apply(*trunk, body_.bones[b].middle); }
  std::vector<char> deep_back(all);
  for (std::size_t m = 0; m < all; ++m) deep_back[m] = !body_.muscles[m].outer && std::string_view(body_.muscles[m].group) == "back";
  std::vector<std::array<Vec, 24>> ideal(all);                     // where the paths would run with nothing in the way
  for (std::size_t m = 0; m < all; ++m) for (int i = 0; i < d.sections; ++i) ideal[m][i] = shapes_[m].sections[i].centre;
  for (int pass = 0; pass < d.settle; ++pass) {
    bounds();
    if (pass == 0) {
      neighbours();
      if (shell) each(static_cast<int>(all), [&](int m) { walls[m] = shell->close(shapes_[m].low, shapes_[m].high); });
    }
    each(static_cast<int>(all), [&](int index) {
      const auto m = static_cast<std::size_t>(index);
      const auto& a = shapes_[m];
      auto& push = pushes[m];
      push.fill({});
      if (still(m) || pinned(body_.muscles[m])) return;
      std::vector<int> near;
      for (std::size_t o = 0; o < all; ++o) if (o != m && !apart(a, shapes_[o])) near.push_back(static_cast<int>(o));
      for (int i = 1; i < d.sections - 1; ++i) {
        const auto& s = a.sections[i];
        for (const int b : beside[m]) {
          const float want = .62f * s.size;
          if (bone_clearance(b, s.centre) >= want) continue;
          const float gap = bone_distance(b, s.centre);
          if (gap >= want) continue;
          Vec g;
          bone_distance(b, s.centre, &g);
          push[i] = push[i] + g * std::min(want - gap, 12.f);
        }
        for (const auto& solid : solids_) {
          Vec g;
          const float want = .4f * s.size + cushion, gap = solid.distance(s.centre, &g);
          if (gap < want) push[i] = push[i] + g * std::min(want - gap, 12.f);
        }
        for (const int other : near) {
          const auto o = static_cast<std::size_t>(other);
          Vec q; float size = 0;
          auto& hint = hints[(m * all + o) * 24 + static_cast<std::size_t>(i)];
          int there = std::max<int>(hint, 0);
          const float gap = closest(shapes_[o], s.centre, q, size, &there, hint < 0 ? 1000 : 2), want = .72f * (s.size + size);
          hint = static_cast<std::int8_t>(there);
          if (gap < want && gap > 1e-3f) {
            // Under a deep muscle there is bone, over an outer one only fat: the outer one gives way.
            const bool mine = body_.muscles[m].outer, theirs = body_.muscles[o].outer;
            if (mine != theirs && trunk && deep_back[mine ? o : m]) {
              // The order of the layers never changes: from under a deep muscle the outer one comes out, not further in.
              const Vec v = s.centre - trunk->move, up = column(*trunk, 1), core = trunk_middle - trunk->move;
              Vec way = v - core; way = unit(way - up * dot(way, up)) * (mine ? 1.f : -1.f);
              if (const float over = dot(s.centre - q, way); over < .5f * want) push[i] = push[i] + way * ((mine ? .5f : .12f) * std::min(want - over, 14.f));
              continue;
            }
            push[i] = push[i] + (s.centre - q) * ((mine == theirs ? .45f : mine ? .55f : .3f) * (want - gap) / gap * size / (size + s.size));
          }
          // An attachment is fixed to its bone, so what passes by has to go around it.
          for (const Vec root : {shapes_[o].sections.front().centre, shapes_[o].sections.back().centre}) {
            const Vec from = s.centre - root;
            const float far = norm(from), room = .8f * s.size + 1;
            if (far < room && far > 1e-3f) push[i] = push[i] + from * (.5f * (room - far) / far);
          }
        }
        if (shell && pass % 2 == 1) {
          // The skin holds the muscle in: a path near it, or even outside, moves inwards.
          std::array<float, 8> open; std::array<int, 8> facing;
          Section flat = s;
          flat.along = unit(a.sections[i + 1].centre - a.sections[i - 1].centre);
          flat.side = unit(cross(flat.along, std::abs(flat.along.x) < .8f ? Vec{1, 0, 0} : Vec{0, 0, 1})); flat.up = cross(flat.along, flat.side);
          const float want = .55f * s.size + thin(m);
          shell->look(walls[m], flat, 4 * want + 20, open, facing);
          if (Shell::enter(flat, open, facing)) push[i] = push[i] + (flat.centre - s.centre) * 1.f;
          else for (int j = 0; j < 8; ++j) {
            if (open[j] >= want) continue;
            const float turn = 2 * kPi * f(j) / 8;
            push[i] = push[i] - (flat.side * std::cos(turn) + flat.up * std::sin(turn)) * (.4f * (want - open[j]));
          }
        }
        // Fascia only holds muscles apart. Along its own path a muscle slides freely.
        const Vec along = unit(a.sections[i + 1].centre - a.sections[i - 1].centre);
        push[i] = push[i] - along * dot(push[i], along);
      }
    });
    fascia(pushes, static_cast<int>(level));
    for (std::size_t m = 0; m < all; ++m) if (pinned(body_.muscles[m])) pushes[m].fill({});
    for (std::size_t m = 0; m < all; ++m)
      for (int i = 1; i < d.sections - 1; ++i) {
        auto& centre = shapes_[m].sections[i].centre;
        centre = centre + (pushes[m][i - 1] + pushes[m][i] * 2 + pushes[m][i + 1]) * .25f;
      }
    // A muscle bends as a whole. What pushed it off its own line is spread along it, so that neighbours that press from
    // both sides in turn do not leave it in waves.
    const int stiff = pass + 2 >= d.settle ? 1 : 4;                // the last rounds let it lie down closely
    for (std::size_t m = 0; m < all; ++m) {
      if (still(m)) continue;
      auto& a = shapes_[m];
      std::array<Vec, 24> off{}, even{};
      for (int i = 0; i < d.sections; ++i) off[i] = a.sections[i].centre - ideal[m][i];
      for (int turn = 0; turn < std::max(1, (winds(body_.muscles[m]) ? std::min(stiff, 2) : stiff) * d.sections / 24); ++turn) {
        for (int i = 1; i < d.sections - 1; ++i) even[i] = (off[i - 1] + off[i] * 2 + off[i + 1]) * .25f;
        off = even;
      }
      for (int i = 1; i < d.sections - 1; ++i) a.sections[i].centre = ideal[m][i] + off[i];
    }
  }
  // Whatever pressed on it, no muscle ends up behind the wall of the chest.
  each(static_cast<int>(all), [&](int index) {
    const auto m = static_cast<std::size_t>(index);
    if (still(m)) return;
    auto& a = shapes_[m];
    for (int turn = 0; turn < 4; ++turn) {
      std::array<Vec, 24> out{};
      bool any = false;
      for (const int b : beside[m]) {
        if (body_.bones[b].role.part != Part::chest_wall) continue;
        for (int i = 1; i < d.sections - 1; ++i) {
          const auto& s = a.sections[i];
          const float want = .3f * s.size;
          if (bone_clearance(b, s.centre) >= want) continue;
          Vec g;
          if (const float gap = bone_distance(b, s.centre, &g); gap < want && want - gap > norm(out[i])) { out[i] = g * std::min(want - gap, 15.f); any = true; }
        }
      }
      if (!any) break;
      // The neighbours of a pushed section come along, so that it leaves the wall in one long arc.
      for (int i = 1; i < d.sections - 1; ++i) {
        Vec most = out[i];
        for (int j = 1; j < d.sections - 1; ++j) {
          const float far = f(j - i) * 24 / f(d.sections), end = std::min(1.f, f(std::min(i, d.sections - 1 - i)) / f(std::max(1, std::min(j, d.sections - 1 - j))));
          const Vec with = out[j] * (std::exp(-far * far / 14) * end);
          if (dot(with, with) > dot(most, most)) most = with;
        }
        a.sections[i].centre = a.sections[i].centre + most;
      }
    }
  });
  bounds();
  neighbours();

  const float corner = 1 + 3.f / f(d.rays);
  for (std::size_t m = 0; m < shapes_.size(); ++m) {
    if (still(m)) continue;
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
  const auto swell = [&](int index) {
    const auto m = static_cast<std::size_t>(index);
    if (still(m)) return;
    auto& a = shapes_[m];
    a.radius.resize(d.sections * d.rays);
    float previous = 0; a.volume = 0;
    std::array<std::array<float, kMaxRays>, 24> limits, shape, roof;  // per section: room, the outline it tries to keep, and the skin
    for (auto& r : roof) r.fill(1e9f);
    std::array<const Shape*, 160> near; int count = 0;
    for (std::size_t o = 0; o < shapes_.size() && count < 160; ++o) if (o != m && !apart(a, shapes_[o])) near[count++] = &shapes_[o];
    for (int i = 0; i < d.sections; ++i) {
      const auto& s = a.sections[i];
      const float most = 2.f * std::max(s.size, std::sqrt(s.area / kPi));
      auto &limit = limits[i], &grow = shape[i];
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
            float hi = std::min(limit[j], 1.25f * r + 2), high = outside(hi);
            if (high <= 0) {
              if (hi >= limit[j]) continue;
              hi = limit[j]; high = outside(hi);
              if (high <= 0) continue;
            }
            // The difference is almost straight along a ray, so a line through both ends finds the zero at once.
            float lo = 0, low = std::min(size - s.size - gap, -1e-3f);
            const int steps = level == Level::full ? 4 : 2;
            for (int k = 0; k < steps; ++k) {
              const float mid = lo + (hi - lo) * std::clamp(low / (low - high), .05f, .95f), value = outside(mid);
              if (value > 0) { hi = mid; high = value; low *= .5f; } else { lo = mid; low = value; high *= .5f; }
              if (std::abs(value) < .05f) { lo = mid; break; }
            }
            r = level == Level::full ? lo : std::lerp(lo, hi, std::clamp(low / (low - high), 0.f, 1.f));
          }
          limit[j] = std::min(limit[j], std::max(0.f, r - seam));
        }
      }
      for (const int b : beside[m]) {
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
      for (const auto& solid : solids_) {
        if (solid.distance(s.centre) > most + cushion) continue;
        for (int j = 0; j < d.rays; ++j) {
          const Vec ray = s.side * cosine[j] + s.up * sine[j];
          float r = 0;
          for (int k = 0; k < 8 && r < limit[j]; ++k) {
            const float gap = solid.distance(s.centre + ray * r) - cushion;
            if (gap < .3f) break;
            r += gap;
          }
          limit[j] = std::min(limit[j], std::max(r, .5f));
        }
      }
      if (shell) {
        std::array<float, kMaxRays> open; std::array<int, kMaxRays> facing;
        shell->look(walls[m], s, most + 15, {open.data(), static_cast<std::size_t>(d.rays)}, {facing.data(), static_cast<std::size_t>(d.rays)});
        for (int j = 0; j < d.rays; ++j) if (open[j] < 1e8f) limit[j] = roof[i][j] = std::min(limit[j], facing[j] < 0 ? .5f : std::max(.5f, open[j] - std::min(thin(m), .3f * open[j])));
      }
      // Fill what is left until the section has its area.
      // Muscle is soft: it does not end in a thin spike where neighbours leave a corner free. A sheet may be flat.
      const float slope = body_.muscles[m].fan ? 2 * corner - 1 : corner;
      for (int turn = 0; turn < 2; ++turn) {
        for (int j = 0; j < 2 * d.rays; ++j) limit[(j + 1) % d.rays] = std::min(limit[(j + 1) % d.rays], slope * limit[j % d.rays] + 1);
        for (int j = 2 * d.rays; j > 0; --j) limit[(j - 1) % d.rays] = std::min(limit[(j - 1) % d.rays], slope * limit[j % d.rays] + 1);
      }
    }
    const auto area = [&](int i, float cap) {
      const auto &limit = limits[i], &grow = shape[i];
      float sum = 0;
      for (int j = 0; j < d.rays; ++j) { const int n = (j + 1) % d.rays; sum += std::min(cap * grow[j], limit[j]) * std::min(cap * grow[n], limit[n]); }
      return sum * .5f * std::sin(2 * kPi / f(d.rays));
    };
    // A muscle cannot be compressed. What a bend or a neighbour squeezes out of one place flows along the belly
    // to where there is room, and there the muscle lifts what lies over it.
    const bool packing = !wall_.empty();
    std::array<float, 24> part{}, want{}, got{}, cap{};               // length a section stands for
    for (int i = 0; i < d.sections; ++i) {
      if (i) { const float half = .5f * norm(a.sections[i].centre - a.sections[i - 1].centre); part[i - 1] += half; part[i] += half; }
      want[i] = a.sections[i].area;
    }
    // The sections were given their areas on the path as the bones draw it. Pushed aside the path is longer or shorter.
    if (!packing && !rest_[m].radius.empty()) {
      float now = 0;
      for (int i = 0; i < d.sections; ++i) now += want[i] * part[i];
      const float right = std::clamp(a.target / std::max(1.f, now), .6f, 1.5f);
      for (int i = 0; i < d.sections; ++i) want[i] *= right;
    }
    const float most = rest_[m].radius.empty() ? 1e9f : 3.f;
    for (int turn = 0; turn < 3; ++turn) {
      float lost = 0, room = 0;
      for (int i = 0; i < d.sections; ++i) {
        // A bundle of a sheet spreads until it meets the next one.
        const float full = rest_[m].radius.empty() ? (body_.muscles[m].fan ? 3.8f : 2.f) * std::max(a.sections[i].size, std::sqrt(a.sections[i].area / kPi)) : most;
        if (packing) cap[i] = full;
        else if (turn == 0 || got[i] < .999f * want[i]) {
          float lo = 0, hi = full;
          for (int k = 0; k < 9; ++k) { const float mid = .5f * (lo + hi); (area(i, mid) < want[i] ? lo : hi) = mid; }
          cap[i] = hi;
        }
        got[i] = area(i, cap[i]);
        lost += (want[i] - got[i]) * part[i];
        if (got[i] >= .97f * want[i]) room += want[i] * belly(body_.muscles[m], f(i) / f(d.sections - 1)) * part[i];
      }
      if (packing || turn == 2 || lost < .005f * a.target || room <= 0) break;
      const float more = std::min(.45f, lost / room);
      for (int i = 0; i < d.sections; ++i)
        if (got[i] >= .97f * want[i]) { want[i] = want[i] * (1 + more * belly(body_.muscles[m], f(i) / f(d.sections - 1))); got[i] = 0; }
        else want[i] = got[i];
    }
    for (int i = 0; i < d.sections; ++i) {
      // A tendon is no flesh: whatever lies beside it does not press it flat, it stays a cord. A sheet has no such tendon.
      const float u = f(i) / f(d.sections - 1), cord = packing || pinned(body_.muscles[m]) || body_.muscles[m].fan || std::max(body_.muscles[m].tendon_start, body_.muscles[m].tendon_end) < .1f || !i || i == d.sections - 1 || (u > body_.muscles[m].tendon_start && u < 1 - body_.muscles[m].tendon_end) ? 0.f : std::min(2.2f, .8f * a.sections[i].size);
      for (int j = 0; j < d.rays; ++j) a.radius[i * d.rays + j] = std::max(std::min(cap[i] * shape[i][j], limits[i][j]), std::min(cord, roof[i][j]));
      const float now = area(i, cap[i]);
      if (i) a.volume += .5f * (now + previous) * norm(a.sections[i].centre - a.sections[i - 1].centre);
      previous = now;
    }
  };
  each(static_cast<int>(shapes_.size()), swell);
  // Flesh under pressure presses back. A muscle that did not find its volume counts for more against its neighbours, so the
  // surface they share moves, and the neighbour flows to where it has room.
  if (wall_.empty() && !rest_[0].radius.empty())
    for (int round = 0; round < (level == Level::coarse ? 1 : 2); ++round) {
      std::vector<char> pressed(all), again(all);
      for (std::size_t m = 0; m < all; ++m) {
        auto& a = shapes_[m];
        if (still(m) || a.volume > (level == Level::coarse ? .9f : .97f) * a.target) continue;
        pressed[m] = 1;
        const float more = std::min(1.3f, std::pow(a.target / std::max(1.f, a.volume), .5f));
        for (auto& q : a.sections) q.size *= more;
        // Pressed flat on a bone, its middle moves to where the flesh is.
        if (pinned(body_.muscles[m])) continue;
        std::array<Vec, 24> to{};
        for (int i = 1; i < d.sections - 1; ++i) {
          float sum = 0, x = 0, y = 0;
          for (int j = 0; j < d.rays; ++j) {
            const int n = (j + 1) % d.rays;
            const float r = a.radius[i * d.rays + j], q = a.radius[i * d.rays + n], w = r * q;
            sum += w; x += w * (r * cosine[j] + q * cosine[n]); y += w * (r * sine[j] + q * sine[n]);
          }
          if (sum > 1e-3f) to[i] = (a.sections[i].side * x + a.sections[i].up * y) * (1 / (3 * sum));
        }
        for (int i = 1; i < d.sections - 1; ++i) a.sections[i].centre = a.sections[i].centre + (to[i - 1] + to[i] * 2 + to[i + 1]) * .25f;
      }
      bounds();
      for (std::size_t m = 0; m < all; ++m)
        for (std::size_t o = 0; o < all && !again[m]; ++o) if (pressed[o] && (o == m || !apart(shapes_[m], shapes_[o]))) again[m] = 1;
      each(static_cast<int>(all), [&](int m) { if (again[static_cast<std::size_t>(m)]) swell(m); });
    }
  if (level == Level::coarse) return;
  // What rides on one bone among others of the same bone has nothing to give way to.
  const auto moved = [&](std::size_t m) { return body_.muscles[m].rides && !body_.muscles[m].thin; };
  // The fascia pushes: a tendon whose middle ended up inside a larger muscle slides to its surface.
  for (std::size_t m = 0; m < shapes_.size(); ++m) {
    if ((still(m) && !moved(m)) || pinned(body_.muscles[m])) continue;
    auto& a = shapes_[m];
    std::array<Vec, 24> push{};
    std::vector<std::size_t> near;
    for (std::size_t o = 0; o < shapes_.size(); ++o) if (o != m && !apart(a, shapes_[o])) near.push_back(o);
    for (int i = 1; i < d.sections - 1; ++i) {
      const auto& s = a.sections[i];
      for (const auto o : near) {
        Vec q; float size = 0;
        int there = 0;
        const float gap = closest(shapes_[o], s.centre, q, size, &there);
        if (size < .6f * s.size || gap > 3 * size + 5 || gap < 1e-3f) continue;
        const float depth = muscle_distance(static_cast<int>(o), s.centre, nullptr, &there);
        if (depth < 1) push[i] = push[i] + (s.centre - q) * ((1 - depth) / gap);
      }
    }
    for (int i = 1; i < d.sections - 1; ++i) {
      const Vec side = (push[i - 1] + push[i + 1]) * .5f;           // the path stays smooth
      const Vec from = a.sections[i].centre;
      Vec to = from + (norm(side) > norm(push[i]) ? (side + push[i]) * .5f : push[i]);
      if (dot(to - from, to - from) == 0) continue;
      for (const int b : beside[m]) {                                // and not through the wall of the chest
        if (body_.bones[b].role.part != Part::chest_wall) continue;
        Vec g;
        if (const float gap = bone_distance(b, to, &g); gap < 0) to = to + g * std::min(-gap, 15.f);
      }
      a.sections[i].centre = to;
    }
  }
  // How far every section reaches, to leave alone what cannot touch.
  std::vector<std::array<float, 24>> widest(shapes_.size());
  const auto measure = [&](std::size_t m) {
    for (int i = 0; i < d.sections; ++i) widest[m][i] = *std::max_element(shapes_[m].radius.begin() + i * d.rays, shapes_[m].radius.begin() + (i + 1) * d.rays);
  };
  for (std::size_t m = 0; m < shapes_.size(); ++m) measure(m);
  const int cuts = level == Level::full ? 4 : 2;
  // Paths that cross at an angle can still cut a corner. Pull those points back to the neighbour's
  // finished surface, one muscle after another, so that a pair never retreats twice.
  for (std::size_t m = 0; m < shapes_.size(); ++m) {
    if (still(m) && !moved(m)) continue;
    auto& a = shapes_[m];
    for (std::size_t o = 0; o < shapes_.size(); ++o) {
      if (o == m || apart(a, shapes_[o])) continue;
      const auto& b = shapes_[o];
      for (int i = 1; i < d.sections - 1; ++i) {
        const auto& s = a.sections[i];
        Vec q; float size = 0;
        int there = 0;
        const float gap = closest(b, s.centre, q, size, &there);
        float wide = 0;
        for (int k = std::max(0, there - 3); k <= std::min(d.sections - 1, there + 3); ++k) wide = std::max(wide, widest[o][k]);
        if (gap > widest[m][i] + wide) continue;
        for (int j = 0; j < d.rays; ++j) {
          float& r = a.radius[i * d.rays + j];
          const Vec ray = s.side * cosine[j] + s.up * sine[j];
          for (int k = 0; k < cuts; ++k) {
            int hint = there;
            const Vec p = s.centre + ray * r;
            if (p.x < b.low.x || p.x > b.high.x || p.y < b.low.y || p.y > b.high.y || p.z < b.low.z || p.z > b.high.z) break;
            const float depth = muscle_distance(static_cast<int>(o), p, nullptr, &hint);
            if (depth > -.3f || r <= .2f) break;
            r = std::max(.2f, r + 1.2f * depth);
          }
        }
      }
    }
    // Around an attachment of another muscle the belly leaves a groove.
    for (std::size_t o = 0; o < shapes_.size(); ++o) {
      if (o == m || apart(a, shapes_[o])) continue;
      for (const Vec root : {shapes_[o].sections.front().centre, shapes_[o].sections.back().centre}) {
        Vec middle; int there = 0; float unused = 0; Vec q;
        closest(a, root, q, unused, &there);
        const float depth = muscle_distance(static_cast<int>(m), root, &middle, &there);
        if (depth > .5f) continue;
        for (int i = std::max(0, there - 1); i <= std::min(d.sections - 1, there + 1); ++i) {
          const auto& s = a.sections[i];
          const Vec v = root - s.centre;
          const float x = dot(v, s.side), y = dot(v, s.up), far = std::sqrt(x * x + y * y);
          for (int j = 0; j < d.rays; ++j) {
            const float facing = far > .5f ? (x * cosine[j] + y * sine[j]) / far : 1;
            if (facing > .6f) a.radius[i * d.rays + j] = std::max(.2f, std::min(a.radius[i * d.rays + j], std::max(.2f, far - 1) + 10 * (1 - facing) + 1.5f * f(std::abs(i - there))));
          }
        }
      }
    }
    // Flesh between two cuts does not stand up as a ridge across the muscle.
    for (int turn = 0; turn < 2; ++turn)
      for (int i = 1; i < d.sections - 1; ++i)
        for (int j = 0; j < d.rays; ++j) {
          float& r = a.radius[i * d.rays + j];
          r = std::min(r, 3 + 1.4f * .5f * (a.radius[(i - 1) * d.rays + j] + a.radius[(i + 1) * d.rays + j]));
        }
    measure(m);
    float previous = 0; a.volume = 0;
    for (int i = 0; i < d.sections; ++i) {
      float now = 0;
      for (int j = 0; j < d.rays; ++j) now += a.radius[i * d.rays + j] * a.radius[i * d.rays + (j + 1) % d.rays];
      now *= .5f * std::sin(2 * kPi / f(d.rays));
      if (i) a.volume += .5f * (now + previous) * norm(a.sections[i].centre - a.sections[i - 1].centre);
      previous = now;
    }
  }
  // Flesh does not compress. What the cuts took away flows into the free room that is left around the muscle.
  if (!wall_.empty() || rest_[0].radius.empty()) return;
  std::vector<std::vector<float>> wider(shapes_.size());
  for (int turn = 0; turn < 3; ++turn) {
    each(static_cast<int>(shapes_.size()), [&](int index) {
      const auto m = static_cast<std::size_t>(index);
      auto& next = wider[m];
      next.clear();
      const auto& a = shapes_[m];
      if (still(m) || a.volume > .985f * a.target) return;
      next = a.radius;
      const float grow = std::min(.12f, .6f * (a.target / std::max(1.f, a.volume) - 1));
      std::vector<int> near;
      for (std::size_t o = 0; o < shapes_.size(); ++o) if (o != m && !apart(a, shapes_[o])) near.push_back(static_cast<int>(o));
      for (int i = 1; i < d.sections - 1; ++i) {
        const auto& s = a.sections[i];
        const float body = belly(body_.muscles[m], f(i) / f(d.sections - 1));
        for (int j = 0; j < d.rays; ++j) {
          float& r = next[i * d.rays + j];
          float more = (grow * std::max(r, .5f * s.size) + .3f) * body;
          const Vec ray = s.side * cosine[j] + s.up * sine[j], p = s.centre + ray * r;
          for (const int o : near) {
            const auto& b = shapes_[o];
            if (p.x < b.low.x - 3 || p.x > b.high.x + 3 || p.y < b.low.y - 3 || p.y > b.high.y + 3 || p.z < b.low.z - 3 || p.z > b.high.z + 3) continue;
            more = std::min(more, .45f * (muscle_distance(o, p) - .3f));      // the other one may want the same gap
            if (more <= 0) break;
          }
          if (more <= 0) continue;
          for (const int b : beside[m]) {
            if (bone_clearance(b, p) < more + 1) more = std::min(more, bone_distance(b, p) - .3f);
            if (more <= 0) break;
          }
          if (more > 0) r += more;
        }
        // A bulge has round shoulders.
        for (int j = 0; j < 2 * d.rays; ++j) {
          float& r = next[i * d.rays + (j + 1) % d.rays];
          r = std::max(a.radius[i * d.rays + (j + 1) % d.rays], std::min(r, corner * next[i * d.rays + j % d.rays] + 1.5f));
        }
      }
    });
    for (std::size_t m = 0; m < shapes_.size(); ++m) {
      if (wider[m].empty()) continue;
      auto& a = shapes_[m];
      a.radius.swap(wider[m]);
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
}

void Solver::weigh(Rest& r) {
  r.area.assign(kRestSections, 0); r.volume = 0;
  for (int i = 0; i < kRestSections; ++i)
    for (int j = 0; j < kRestRays; ++j)
      r.area[i] += .5f * std::sin(2 * kPi / kRestRays) * r.radius[i * kRestRays + j] * r.radius[i * kRestRays + (j + 1) % kRestRays];
  const float step = r.length / (kRestSections - 1);
  for (int i = 0; i < kRestSections; ++i) r.volume += r.area[i] * step * (i && i < kRestSections - 1 ? 1.f : .5f);
}
std::vector<Packed> Solver::packed() const {
  std::vector<Packed> out;
  for (std::size_t m = 0; m < rest_.size(); ++m) {
    if (rest_[m].radius.size() != static_cast<std::size_t>(kRestSections * kRestRays)) return {};
    Packed one{{}, rest_[m].length, rest_[m].radius};
    for (const auto& p : body_.muscles[m].path) one.path.push_back(p.rest);
    out.push_back(std::move(one));
  }
  return out;
}
void Solver::unpack(std::span<const Packed> packed, std::span<const Pose> poses, std::span<const float> skin, std::span<const int> tri, float fat) {
  if (packed.size() != rest_.size()) throw std::invalid_argument("unpack: other muscles");
  for (std::size_t m = 0; m < packed.size(); ++m)
    if (packed[m].path.size() != body_.muscles[m].path.size() || packed[m].radius.size() != static_cast<std::size_t>(kRestSections * kRestRays) || !(packed[m].length > 0))
      throw std::invalid_argument("unpack: another " + body_.muscles[m].name);
  give_ = {}; still_.clear(); web_.clear(); wall_.clear(); touches_.clear();
  fat_ = fat;
  fit(skin, tri);
  for (std::size_t m = 0; m < packed.size(); ++m) {
    for (std::size_t k = 0; k < packed[m].path.size(); ++k) body_.muscles[m].path[k].rest = packed[m].path[k];
    rest_[m] = {packed[m].length, 0, {}, packed[m].radius};
    weigh(rest_[m]);
  }
  solve(poses, Level::full);
  settle(poses, skin, tri);
}

void Solver::pack(std::span<const Pose> poses, std::span<const float> skin, std::span<const int> tri, float fat) {
  give_ = {};
  for (auto& r : rest_) r = {};
  still_.clear();
  web_.clear();
  wall_.clear();
  fat_ = fat;
  fit(skin, tri);
  // The sheets on the skull have a few millimetres between bone and skin. Their guides are laid there, seen from the
  // middle of the skull, so that none of them ends up under the bone.
  {
    Vec middle{}; float count = 0;
    std::vector<int> skull;
    for (std::size_t b = 0; b < body_.bones.size(); ++b) {
      const auto& bone = body_.bones[b];
      if (!of_skull(bone.role.part)) continue;
      skull.push_back(static_cast<int>(b));
      if (bone.role.part == Part::vault) { middle = middle + bone.middle; ++count; }
    }
    middle = middle * (1 / std::max(1.f, count));
    const Shell shell(skin, tri);
    for (auto& muscle : body_.muscles) {
      if (muscle.scalp <= 0) continue;
      const bool face = !muscle.fan && muscle.path.front().rest.z > middle.z + 30;
      for (auto& p : muscle.path) {
        // The top of the skull is round; the face is seen from an axis inside the head.
        const Vec from = face ? Vec{0, p.rest.y, middle.z + 30} : middle;
        const float far = norm(p.rest - from);
        if ((!face && p.rest.y < middle.y - 50) || far < 1) continue; // below the temple a path goes its own way
        const Vec out = (p.rest - from) * (1 / far);
        // The outermost layer of flesh on this line, between skin and bone or skin and the mouth.
        const float reach = face ? 24.f : 16.f;
        float low = -1, high = -1, hard = -1;
        bool flesh = false;
        for (float t = std::max(0.f, far - reach); t < far + reach; t += .25f) {
          const Vec q = from + out * t;
          const bool bone = std::ranges::any_of(skull, [&](int b) { return body_.bones[static_cast<std::size_t>(b)].distance(q) < 0; }), now = !bone && shell.inside(q);
          if (bone) hard = t;
          if (now && !flesh) low = t;
          if (now) high = t;
          flesh = now;
        }
        if (hard > high) low = -1;                                  // that was the inside of the skull
        if (low < 0) {                                              // the bone of the scan touches the skin here
          for (float t = far - reach; t < far + reach; t += .25f) if (shell.inside(from + out * t)) low = high = t;
          if (low >= 0) p.rest = from + out * (low - .4f);
          continue;
        }
        const float room = high - low;
        p.rest = from + out * (low + std::max(muscle.scalp * room, std::clamp(.8f * room, .6f, 1.4f)));
      }
    }
  }
  solve(poses, Level::full);
  std::vector<std::vector<Point>> drawn;
  for (const auto& m : body_.muscles) drawn.push_back(m.path);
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
      if (body_.muscles[m].scalp > 0 || body_.muscles[m].slack <= 0) continue;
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
        const float inside = dot(point(v) - s.centre, outward[v]), need = body_.muscles[m].flat > 0 ? fat * body_.muscles[m].cover + .5f * body_.muscles[m].flat : .6f * fat * body_.muscles[m].cover + .6f * std::min(s.size, 20.f);
        const bool rise = body_.muscles[m].outer && inside > need + 2;
        if (inside >= need && !rise) continue;
        std::size_t k = 0;
        for (std::size_t i = 1; i < path.size(); ++i) if (norm(place[i] - s.centre) < norm(place[k] - s.centre)) k = i;
        // The outermost layer comes up to the fat; its two ends stay on their bones, and it dives into the armpit.
        if (rise && (k == 0 || k + 1 == path.size() || (k + 2 == path.size() && path[k + 1].joint != path[k].joint))) continue;
        const Vec deeper = outward[v] * std::min(inside - need, 12.f);
        if (norm(deeper) > norm(push[k])) push[k] = deeper;
      }
      for (std::size_t k = 0; k < path.size(); ++k) {
        if (norm(push[k]) < .2f) continue;
        const auto& row = poses[path[k].joint].row;
        const Vec d = push[k] * .7f;
        const Vec from = drawn[m][k].rest, before = path[k].rest;
        Vec way = before + row[0] * d.x + row[1] * d.y + row[2] * d.z - from;
        // An end holds on to its bone: the belly gives way, the end only by the thickness of a tendon.
        const float most = k == 0 || k + 1 == path.size() ? std::min(4.f, body_.muscles[m].slack) : body_.muscles[m].slack;
        if (const float far = norm(way); far > most) way = way * (most / far);
        path[k].rest = from + way;
        moved = moved || norm(path[k].rest - before) > .1f;
      }
      rest_[m] = {};
    }
    if (!moved) break;
    // Twins of the two sides stay alike when the skin differs by no more than its triangles.
    const std::size_t half = shapes_.size() / 2;
    for (std::size_t m = 0; m < half; ++m) {
      auto &left = body_.muscles[m].path, &right = body_.muscles[m + half].path;
      if (body_.muscles[m + half].name != body_.muscles[m].name + " R" || left.size() != right.size()) continue;
      for (std::size_t k = 0; k < left.size(); ++k) {
        Vec &a = left[k].rest, &b = right[k].rest;
        const Vec mean{.5f * (a.x - b.x), .5f * (a.y + b.y), .5f * (a.z + b.z)};
        if (norm(mean - a) > (k == 0 || k + 1 == left.size() ? 5.f : 3.f)) continue;
        a = mean; b = {-mean.x, mean.y, mean.z};
      }
    }
    solve(poses, Level::full);
  }
  std::vector<float> wall(shapes_.size() * kRestSections * kRestRays, 1e9f);
  for (std::size_t m = 0; m < shapes_.size(); ++m)
    for (int i = 0; i < kRestSections; ++i) {
      const auto& s = shapes_[m].sections[i];
      float* out = &wall[(m * kRestSections + i) * kRestRays];
      if (const float flat = body_.muscles[m].flat; flat > 0) {   // thin across the wall of the belly, which is an ellipse, or across a vault
        const Vec foot = body_.muscles[m].dome, up = s.centre - foot;
        const Vec through = unit(norm(foot) > 0 ? Vec{up.x / (106 * 106.f), up.y / (92 * 92.f), up.z / (55 * 55.f)}
                                                : Vec{s.centre.x / (130 * 130.f), 0, (s.centre.z + 62) / (105 * 105.f)});
        for (int j = 0; j < kRestRays; ++j) {
          const float angle = 2 * kPi * f(j) / f(kRestRays);
          out[j] = .5f * flat / std::max(.02f, std::abs(dot(s.side * std::cos(angle) + s.up * std::sin(angle), through)));
        }
      }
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
          out[j] = std::min(out[j], std::max(.35f * t, t - fat * body_.muscles[m].cover * norm(n) / facing));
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
    weigh(r);
    // Muscles fill the room they find. A ligament does not, and neither do the thin straps around the eye.
    const auto& muscle = body_.muscles[m];
    if ((muscle.cord || muscle.slack < 0) && r.volume > muscle.volume) {
      const float thinner = std::sqrt(muscle.volume / r.volume);
      for (auto& q : r.radius) q *= thinner;
      weigh(r);
    }
  }
  solve(poses, Level::full);
  // Between two rays or two sections a small muscle may still touch a hollow of the skin: it gets thinner there.
  for (int pass = 0; pass < 8; ++pass) {
    bool clean = true;
    for (std::size_t m = 0; m < shapes_.size(); ++m) {
      const auto& a = shapes_[m];
      std::array<bool, kRestSections> tight{};
      for (std::size_t v = 0; v < outward.size(); ++v) {
        const Vec p = point(static_cast<int>(v));
        if (p.x < a.low.x - 1 || p.x > a.high.x + 1 || p.y < a.low.y - 1 || p.y > a.high.y + 1 || p.z < a.low.z - 1 || p.z > a.high.z + 1) continue;
        if (muscle_distance(static_cast<int>(m), p) > .3f) continue;
        int k = 0;
        for (int i = 1; i < kRestSections; ++i) if (norm(a.sections[i].centre - p) < norm(a.sections[k].centre - p)) k = i;
        for (int i = std::max(0, k - 1); i <= std::min(kRestSections - 1, k + 1); ++i) tight[i] = true;
      }
      if (std::ranges::none_of(tight, [](bool t) { return t; })) continue;
      clean = false;
      for (int i = 0; i < kRestSections; ++i) if (tight[i]) for (int j = 0; j < kRestRays; ++j) rest_[m].radius[i * kRestRays + j] *= .85f;
      weigh(rest_[m]);
    }
    if (clean) break;
    solve(poses, Level::full);
  }
  // Radii are kept in whole steps, so that a body from packed() is this one to the last bit.
  for (auto& r : rest_) { for (auto& x : r.radius) x = std::round(x / Packed::kStep) * Packed::kStep; weigh(r); }
  solve(poses, Level::full);
  settle(poses, skin, tri);
}
// What follows from the packed muscles alone.
void Solver::settle(std::span<const Pose> poses, std::span<const float> skin, std::span<const int> tri) {
  hollow_.assign(shapes_.size(), 0);
  {
    const Shell shell(skin, tri);
    for (std::size_t m = 0; m < shapes_.size(); ++m)
      hollow_[m] = body_.muscles[m].slack <= 0 && std::ranges::any_of(shapes_[m].sections, [&](const Section& s) { return !shell.inside(s.centre); });
  }
  still_.resize(shapes_.size());
  for (std::size_t m = 0; m < shapes_.size(); ++m) {
    const auto& path = body_.muscles[m].path;
    const auto &muscle = body_.muscles[m];
    const bool one = std::ranges::all_of(path, [&](const Point& p) { return p.joint == path[0].joint; });
    if (!(one && muscle.thin) && !muscle.rides) continue;
    still_[m] = shapes_[m];
    const Pose& pose = poses[path[0].joint];                       // packed at rest, so all joints agree
    const auto back = [&](Vec v) { return pose.row[0] * v.x + pose.row[1] * v.y + pose.row[2] * v.z; };
    for (auto& s : still_[m].sections) { s.centre = undo(pose, s.centre); s.along = back(s.along); s.side = back(s.side); s.up = back(s.up); }
  }
  touches_.clear();
  for (int a = 0; a < static_cast<int>(shapes_.size()); ++a)
    for (int b = 0; b < static_cast<int>(shapes_.size()); ++b) {
      if (a == b) continue;
      const auto &x = shapes_[a], &y = shapes_[b];
      if (x.high.x < y.low.x || y.high.x < x.low.x || x.high.y < y.low.y || y.high.y < x.low.y || x.high.z < y.low.z || y.high.z < x.low.z) continue;
      for (int i = 3; i < kRestSections - 3; ++i) {
        const auto& s = x.sections[i];
        int k = 0;
        for (int j = 1; j < kRestSections; ++j) if (norm(y.sections[j].centre - s.centre) < norm(y.sections[k].centre - s.centre)) k = j;
        if (k < 3 || k > kRestSections - 4 || std::abs(dot(s.along, y.sections[k].along)) < .7f) continue;
        if (muscle_distance(b, s.centre) - std::sqrt(s.area / kPi) > 3) continue;
        const float t = dot(s.centre - y.sections[k].centre, y.sections[k].along) / (y.length / f(kRestSections - 1));
        touches_.push_back({a, b, f(i) / f(kRestSections - 1), (f(k) + std::clamp(t, -.5f, .5f)) / f(kRestSections - 1), 0});
      }
    }
  weave();
}

namespace {
// Angle as a share of a turn, 0..1. Polynomial, off by less than 0.0002 of a turn.
float turn_of(float y, float x) {
  const float a = std::abs(x), b = std::abs(y), big = std::max(a, b);
  if (big < 1e-12f) return 0;
  const float q = std::min(a, b) / big, s = q * q;
  float t = ((-.0464964749f * s + .15931422f) * s - .327622764f) * s * q + q;
  if (b > a) t = .5f * kPi - t;
  if (x < 0) t = kPi - t;
  if (y < 0) t = 2 * kPi - t;
  return t / (2 * kPi);
}
}  // namespace

float Solver::radius_at(const Shape& a, int i, Vec p, float& along) const noexcept {
  const auto& s = a.sections[i];
  const Vec v = p - s.centre;
  along = dot(v, s.along);
  const float angle = turn_of(dot(v, s.up), dot(v, s.side)) * f(rays_);
  const int j = static_cast<int>(angle);
  return std::lerp(a.radius[i * rays_ + j % rays_], a.radius[i * rays_ + (j + 1) % rays_], angle - f(j));
}

float Solver::muscle_distance(int index, Vec p, Vec* middle, int* hint) const noexcept {
  const auto& a = shapes_[index];
  const int n = static_cast<int>(a.sections.size());
  float best = 1e18f; int k = 0;
  const int from = hint ? std::max(0, *hint - 3) : 0, to = hint ? std::min(n, *hint + 4) : n;
  for (int i = from; i < to; ++i) {
    const Vec v = a.sections[i].centre - p;
    if (const float q = dot(v, v); q < best) { best = q; k = i; }
  }
  if (hint) *hint = k;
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

float Solver::under(const Skin& skin, int v, Vec p, float fill, Memory& memory) const noexcept {
  const int muscles = static_cast<int>(shapes_.size());
  std::array<float, Skin::kNear + 2> d{};
  std::array<Vec, Skin::kNear + 2> middle{};
  std::array<int, Skin::kNear + 2> id{}, slot{};
  int count = 0;
  for (int k = 0; k < Skin::kNear + 2; ++k) {
    const int i = k < Skin::kNear ? skin.near[static_cast<std::size_t>(v * Skin::kNear + k)] : memory.guest[k - Skin::kNear];
    if (i < 0) continue;
    if (memory.skip[k]) continue;
    id[count] = i; slot[count] = k;
    if (i < muscles) {
      const float sections = f(static_cast<int>(shapes_[i].sections.size()) - 1);
      int hint = memory.known || k >= Skin::kNear ? memory.section[k] : static_cast<int>(std::lround(skin.where[v * Skin::kNear + k] * sections));
      d[count] = muscle_distance(i, p, &middle[count], &hint);
      memory.section[k] = static_cast<std::int8_t>(hint);
    } else d[count] = bone_distance(i - muscles, p);
    ++count;
  }
  if (!count) return 1e9f;
  if (!memory.known) {
    // What is much deeper than the nearest cannot matter in the next rounds either.
    const float best = *std::min_element(d.begin(), d.begin() + count);
    for (int k = 0; k < count; ++k) memory.skip[slot[k]] = d[k] > best + 5 * fill + 20;
    memory.known = true;
  }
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

namespace { constexpr float kFilm = .4f; }                         // mm, the deep fascia where nothing makes it thick

std::vector<Join> Solver::joins(std::span<const float> skin, std::span<const int> tri) const {
  std::unique_ptr<Shell> shell;
  if (!skin.empty()) shell = std::make_unique<Shell>(skin, tri);
  constexpr int side = 9, ring = 2 * side;
  Vec chest{}; float walls = 0;                                    // the middle of the chest tells which way is out
  for (std::size_t b = 0; b < body_.bones.size(); ++b)
    if (body_.bones[b].role.part == Part::chest_wall) { chest = chest + apply(bone_poses_[b], body_.bones[b].middle); ++walls; }
  if (walls > 0) chest = chest * (1 / walls);
  std::vector<Join> out;
  for (int m = 0; m + 1 < static_cast<int>(shapes_.size()); ++m) {
    if (!body_.muscles[m].fan || body_.muscles[m].fan != body_.muscles[m + 1].fan) continue;
    const Shape &a = shapes_[m], &b = shapes_[m + 1];
    const int rows = static_cast<int>(std::min(a.sections.size(), b.sections.size()));
    if (rows < 2) continue;
    Join join{m, m + 1, {}, {}};
    std::vector<float> lift; std::vector<Vec> out_way, base;
    Vec before{};
    for (int i = 0; i < rows; ++i) {
      const auto at = [&](const Shape& s) { return s.sections[static_cast<std::size_t>(i) * (s.sections.size() - 1) / static_cast<std::size_t>(rows - 1)]; };
      const Section p = at(a), q = at(b);
      Vec up = cross(p.along + q.along, q.centre - p.centre);
      up = norm(up) > 1e-3f ? unit(up) : p.up;
      if (i && dot(up, before) < 0) up = up * -1;
      before = up;
      float along = 0;
      for (int k = 0; k < ring; ++k) {
        const float face = k < side ? 1.f : -1.f, t = f(k < side ? k : ring - 1 - k) / f(side - 1);
        // From the ridge of one bundle to the ridge of the other, a little thinner in the middle.
        const Vec from = p.centre + up * (face * .9f * radius_at(a, static_cast<int>(static_cast<std::size_t>(i) * (a.sections.size() - 1) / static_cast<std::size_t>(rows - 1)), p.centre + up * face, along));
        const Vec to = q.centre + up * (face * .9f * radius_at(b, static_cast<int>(static_cast<std::size_t>(i) * (b.sections.size() - 1) / static_cast<std::size_t>(rows - 1)), q.centre + up * face, along));
        const Vec flat = p.centre * (1 - t) + q.centre * t;
        Vec x = from * (1 - t) + to * t;
        x = x + (flat - x) * (.8f * t * (1 - t));
        for (int bone = 0; bone < static_cast<int>(body_.bones.size()); ++bone) {
          if (bone_clearance(bone, x) > 1 || (body_.muscles[m].inner && body_.bones[bone].role.part == Part::chest_wall)) continue;
          Vec away{};
          if (const float gap = bone_distance(bone, x, &away); gap < .5f) x = x + away * std::min(.5f - gap, 12.f);
        }
        // The outermost sheets lie over everything else.
        float up_by = 0;
        const Vec outward = dot(up, flat - chest) > 0 ? up : up * -1;
        if (body_.muscles[m].outer) {
          for (int turn = 0; turn < 6; ++turn) {
            const Vec now = x + outward * up_by;
            float deep = .3f;
            for (int o = 0; o < static_cast<int>(shapes_.size()); ++o) {
              const Shape& s = shapes_[o];
              if (body_.muscles[o].outer || now.x < s.low.x || now.x > s.high.x || now.y < s.low.y || now.y > s.high.y || now.z < s.low.z || now.z > s.high.z) continue;
              deep = std::min(deep, muscle_distance(o, now));
            }
            if (deep >= .3f) break;
            up_by += std::min(.6f - deep, 5.f);
          }
        }
        lift.push_back(up_by); out_way.push_back(outward);
        base.push_back(x);
      }
    }
    // A sheet is lifted as a whole, not point by point.
    const auto grid = [&](int i, int k) { return static_cast<std::size_t>(std::clamp(i, 0, rows - 1) * ring + k); };
    for (int turn = 0; turn < 6; ++turn) {
      const auto before_turn = lift;
      for (int i = 0; i < rows; ++i)
        for (int k = 0; k < ring; ++k) {
          const int l = k % side ? k - 1 : k, e = k % side < side - 1 ? k + 1 : k;
          const float even = .25f * (before_turn[grid(i - 1, k)] + before_turn[grid(i + 1, k)] + before_turn[grid(i, l)] + before_turn[grid(i, e)]);
          lift[grid(i, k)] = turn < 3 ? std::max(before_turn[grid(i, k)], even) : .5f * (before_turn[grid(i, k)] + even);
        }
    }
    for (int i = 0; i < rows; ++i)
      for (int k = 0; k < ring; ++k) {
        Vec x = base[grid(i, k)] + out_way[grid(i, k)] * lift[grid(i, k)];
        if (shell && !shell->inside(x)) {
          // Never through the skin: down to the line between the two bundles, or at last to the nearer of them.
          const float t = f(k < side ? k : ring - 1 - k) / f(side - 1);
          const Vec p = a.sections[static_cast<std::size_t>(i) * (a.sections.size() - 1) / static_cast<std::size_t>(rows - 1)].centre;
          const Vec q = b.sections[static_cast<std::size_t>(i) * (b.sections.size() - 1) / static_cast<std::size_t>(rows - 1)].centre;
          for (const Vec goal : {p * (1 - t) + q * t, t < .5f ? p : q})
            for (int turn = 0; turn < 6 && !shell->inside(x); ++turn) x = x + (goal - x) * (turn < 5 ? .3f : 1.f);
        }
        join.points.insert(join.points.end(), {x.x, x.y, x.z});
      }
    for (int i = 0; i + 1 < rows; ++i)
      for (int k = 0; k < ring; ++k) {
        const int o = i * ring + k, e = i * ring + (k + 1) % ring;
        join.triangles.insert(join.triangles.end(), {o, e, o + ring, e, e + ring, o + ring});
      }
    for (int k = 1; k + 1 < ring; ++k) join.triangles.insert(join.triangles.end(), {0, k + 1, k, (rows - 1) * ring, (rows - 1) * ring + k, (rows - 1) * ring + k + 1});
    out.push_back(std::move(join));
  }
  return out;
}

// A taut film over the muscles: it may not enter them, and between them it takes the shortest way.
Envelope Solver::envelope(const Skin& skin, std::span<const float> x) const {
  const int n = static_cast<int>(skin.hold.size());
  const auto normals = skin_normals(x, skin.triangles);
  const auto at = [](std::span<const float> a, int v) { return Vec{a[3 * v], a[3 * v + 1], a[3 * v + 2]}; };
  std::vector<float> most(n, 2.5f), deep;                           // how far below the skin the first muscle or bone is
  std::vector<Vec> way(n);
  each((n + 255) / 256, [&](int c) {
    for (int v = c * 256; v < std::min(n, (c + 1) * 256); ++v) {
      Vec sum = at(normals, v) * 2;
      for (int e = skin.first[v]; e < skin.first[v + 1]; ++e) sum = sum + at(normals, skin.edges[e]);
      way[v] = sum * (-1 / std::max(norm(sum), 1e-6f));
      if (skin.hold[v] <= 0 || skin.near[v * Skin::kNear] < 0) continue;
      Memory memory;
      float t = 0;
      for (int turn = 0; turn < 12 && t < 90; ++turn) {
        const float d = under(skin, v, at(x, v) + way[v] * t, 1, memory);
        if (d < .2f) break;
        t += std::min(d, 90.f);
      }
      most[v] = std::lerp(2.5f, std::min(t, 90.f), skin.hold[v]);
    }
  });
  deep = most;
  for (int turn = 0; turn < 60; ++turn)
    for (int v = 0; v < n; ++v) {
      const int from = skin.first[v], to = skin.first[v + 1];
      if (from == to) continue;
      float sum = 0;
      for (int e = from; e < to; ++e) sum += deep[skin.edges[e]];
      deep[v] = std::max(0.f, std::min(most[v], sum / f(to - from)));
    }
  Envelope out{std::vector<float>(x.size()), skin.sheet};
  for (int v = 0; v < n; ++v) {
    const Vec p = at(x, v) + way[v] * deep[v];
    out.points[3 * v] = p.x; out.points[3 * v + 1] = p.y; out.points[3 * v + 2] = p.z;
  }
  return out;
}

Skin Solver::bind(std::span<const float> skin, std::span<const int> tri, float reach) const {
  Skin out;
  const int n = static_cast<int>(skin.size() / 3), muscles = static_cast<int>(shapes_.size());
  out.near.assign(static_cast<std::size_t>(n * Skin::kNear), -1);
  out.where.assign(static_cast<std::size_t>(n * Skin::kNear), 0); out.meat.resize(n); out.sheet.resize(n); out.calm.resize(n); out.wide.assign(n, 0); out.cleft.resize(n); out.kin.resize(n); out.depth.resize(n); out.speed.assign(n, 1);
  out.rest.assign(skin.begin(), skin.end()); out.triangles.assign(tri.begin(), tri.end()); out.normal = skin_normals(skin, tri);
  out.fat.resize(n); out.fill.resize(n); out.hold.resize(n); out.first.assign(n + 1, 0);
  for (int v = 0; v < n; ++v) {
    const Vec p{skin[3 * v], skin[3 * v + 1], skin[3 * v + 2]};
    std::vector<std::pair<float, int>> d;
    const auto away = [&](const Shape& a) {
      const float x = std::max({a.low.x - p.x, p.x - a.high.x, 0.f}), y = std::max({a.low.y - p.y, p.y - a.high.y, 0.f}), w = std::max({a.low.z - p.z, p.z - a.high.z, 0.f});
      return x * x + y * y + w * w;
    };
    for (int m = 0; m < muscles; ++m) if (away(shapes_[m]) < (reach + 25) * (reach + 25)) d.emplace_back(muscle_distance(m, p), m);
    for (int b = 0; b < static_cast<int>(body_.bones.size()); ++b) if (bone_clearance(b, p) < reach + 25) d.emplace_back(bone_distance(b, p), muscles + b);
    for (const auto& [far, m] : d) if (m < muscles && m < Skin::kMaxMuscles && far < 60) out.kin[v][m / 64] |= std::uint64_t{1} << (m % 64);
    std::sort(d.begin(), d.end());
    const auto thin = [&](int i) { return i < muscles ? body_.muscles[i].thin : body_.bones[i - muscles].thin; };
    const bool film = !d.empty() && thin(d[0].second);
    std::erase_if(d, [&](const auto& x) { return thin(x.second); });
    const float best = d.empty() ? 1e9f : d[0].first;
    for (int k = 0; k < Skin::kNear && k < static_cast<int>(d.size()); ++k)
      if (d[k].first < best + 25 && d[k].first < reach + 25) {
        out.near[v * Skin::kNear + k] = static_cast<std::int16_t>(d[k].second);
        if (d[k].second >= muscles) continue;
        int section = 0; float size = 0;
        const auto& a = shapes_[d[k].second];
        for (int i = 0, last = static_cast<int>(a.sections.size()); i < last; ++i)
          if (norm(a.sections[i].centre - p) < norm(a.sections[section].centre - p)) section = i;
        out.where[v * Skin::kNear + k] = f(section) / f(static_cast<int>(a.sections.size()) - 1);
        size = std::sqrt(a.sections[section].area / kPi);
        out.meat[v] = std::max(out.meat[v], 1.6f * size * std::clamp(1 - (d[k].first - best) / 15, 0.f, 1.f));
      }
    for (const auto& soft : body_.soft) {
      const float far = norm(p - soft.centre) / soft.radius, deep = far < 1 ? soft.depth * (1 - far * far) * (1 - far * far) : 0;
      if (deep > out.depth[v]) { out.depth[v] = deep; out.speed[v] = soft.speed; }
    }
    for (const auto& calm : body_.calm) {
      const float far = std::min(1.f, norm(p - calm.centre) / calm.radius);
      out.calm[v] = std::max(out.calm[v], calm.amount * std::min(1.f, 1.6f * (1 - far * far)));
    }
    Memory fresh;
    // A thick sheet spans the grooves: less relief shows through it.
    float sheet = kFilm;
    for (const auto& s : body_.sheets) {
      const Vec e = s.to - s.from;
      const float far = norm(p - s.from - e * std::clamp(dot(p - s.from, e) / std::max(1.f, dot(e, e)), 0.f, 1.f)) / s.radius, in = std::clamp((1 - far) / .4f, 0.f, 1.f);
      sheet = std::max(sheet, std::lerp(kFilm, s.thickness, in * in * (3 - 2 * in)));
    }
    out.sheet[v] = sheet;
    out.fill[v] = std::clamp(.4f * best, 2.f, 12.f) * (1 + .25f * (sheet - kFilm));
    // The bundles of one wide muscle lie in one sheath, which spans them. Heads and digitations stay apart.
    const auto sheet_of = [&](std::size_t k) { return k < d.size() && d[k].second < muscles ? body_.muscles[d[k].second].fan : 0; };
    if (const int one = sheet_of(0); one && !body_.muscles[d[0].second].heads && sheet_of(1) == one) out.wide[v] = 1;
    out.fat[v] = under(out, v, p, out.fill[v], fresh);
    if (out.calm[v] > 0) {
      // Skin that faces other skin across a narrow gap, as between the buttocks.
      const Vec a{out.normal[3 * v], out.normal[3 * v + 1], out.normal[3 * v + 2]};
      for (int u = 0; u < n; ++u) {
        const Vec d = Vec{skin[3 * u], skin[3 * u + 1], skin[3 * u + 2]} - p;
        const float gap = norm(d);
        if (gap > 26 || dot(d, a) < .4f * gap || dot(a, {out.normal[3 * u], out.normal[3 * u + 1], out.normal[3 * u + 2]}) > -.2f) continue;
        out.cleft[v] = std::max(out.cleft[v], std::min(1.f, (26 - gap) / 10));
      }
    }
    out.hold[v] = film ? 0.f : std::clamp((reach - best) / (.4f * reach), 0.f, 1.f);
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
  // What is outside the region hangs together as the head, two hands and two feet. All but the head can press other flesh.
  {
    out.blunt.assign(static_cast<std::size_t>(n), 0);
    std::vector<char> seen(static_cast<std::size_t>(n));
    float top = -1e9f, floor = 1e9f;
    for (int v = 0; v < n; ++v) { top = std::max(top, skin[3 * v + 1]); floor = std::min(floor, skin[3 * v + 1]); }
    for (int v = 0; v < n; ++v) {
      if (seen[v] || out.hold[v] > 0) continue;
      std::vector<int> part{v}; seen[v] = 1; float high = -1e9f;
      for (std::size_t i = 0; i < part.size(); ++i) {
        const int a = part[i]; high = std::max(high, skin[3 * a + 1]);
        for (int e = out.first[a]; e < out.first[a + 1]; ++e) if (const int o = out.edges[e]; !seen[o] && out.hold[o] <= 0) { seen[o] = 1; part.push_back(o); }
      }
      if (high < floor + .75f * (top - floor)) for (const int a : part) out.blunt[a] = 1;
    }
  }
  for (std::size_t t = 0; t + 2 < tri.size(); t += 3)
    if (out.hold[tri[t]] > 0 || out.hold[tri[t + 1]] > 0 || out.hold[tri[t + 2]] > 0) out.inner.insert(out.inner.end(), {tri[t], tri[t + 1], tri[t + 2]});
  for (int pass = 0; pass < 8; ++pass) {
    const auto was = out.wide;
    for (int v = 0; v < n; ++v) if (const int from = out.first[v], to = out.first[v + 1]; from < to) {
      float sum = 0;
      for (int e = from; e < to; ++e) sum += was[out.edges[e]];
      out.wide[v] = .5f * was[v] + .5f * sum / f(to - from);
    }
  }
  for (int v = 0; v < n; ++v) out.wide[v] *= (1 - out.calm[v]) * (1 - out.cleft[v]);   // not across a fold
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
  // The fat that is gained lies as one broad sheet: it does not repeat every hollow between the muscles.
  constexpr float broad = 45;                                        // mm over which it evens out
  out.broad = out.fat;
  for (int pass = 0; pass < 160; ++pass) {
    for (int v = 0; v < n; ++v) {
      if (out.hold[v] <= 0) continue;
      float sum = out.fat[v], weight = 1; const int from = out.first[v], to = out.first[v + 1];
      for (int e = from; e < to; ++e) {
        const int o = out.edges[e];
        if (out.hold[o] <= 0) continue;
        const float x = skin[3 * o] - skin[3 * v], y = skin[3 * o + 1] - skin[3 * v + 1], z = skin[3 * o + 2] - skin[3 * v + 2];
        const float w = broad * broad / std::max(4.f, x * x + y * y + z * z) / f(to - from);
        sum += w * out.broad[o]; weight += w;
      }
      next[v] = sum / weight;
    }
    out.broad.swap(next);
  }
  // A breast keeps its form. Beside it the skin gains no fat, and all of it `fade` mm further: the points of the crease stand so close
  // together that a steeper way would tear it.
  constexpr float fade = 60;
  std::vector<float> far(static_cast<std::size_t>(n), fade);
  using Way = std::pair<float, int>;
  std::priority_queue<Way, std::vector<Way>, std::greater<>> ways;
  for (int v = 0; v < n; ++v) if (out.hold[v] < .95f && out.depth[v] > .5f) { far[v] = 0; ways.push({0.f, v}); }
  while (!ways.empty()) {
    const auto [so_far, v] = ways.top(); ways.pop();
    if (so_far > far[v]) continue;
    for (int e = out.first[v]; e < out.first[v + 1]; ++e) {
      const int o = out.edges[e];
      const float x = skin[3 * o] - skin[3 * v], y = skin[3 * o + 1] - skin[3 * v + 1], z = skin[3 * o + 2] - skin[3 * v + 2];
      if (const float to = so_far + std::sqrt(x * x + y * y + z * z); to < far[o]) { far[o] = to; ways.push({to, o}); }
    }
  }
  out.gain.resize(n);
  for (int v = 0; v < n; ++v) { const float t = far[v] / fade; out.gain[v] = out.hold[v] * t * t * (3 - 2 * t); }
  attach(out);
  // The way from every vertex to its bone, and the muscles on it.
  constexpr float step = 5, deepest = 80;
  std::vector<std::vector<Skin::Flesh>> found(static_cast<std::size_t>(n));
  out.round.assign(n, 100);
  each((n + 127) / 128, [&](int c) {
    std::vector<int> close, bones;
    for (int v = c * 128; v < std::min(n, (c + 1) * 128); ++v) {
      if (out.hold[v] <= 0) continue;
      const Vec p{skin[3 * v], skin[3 * v + 1], skin[3 * v + 2]};
      Vec in{};
      for (int e = out.first[v]; e < out.first[v + 1]; ++e) { const int o = 3 * out.edges[e]; in = in - Vec{out.normal[o], out.normal[o + 1], out.normal[o + 2]}; }
      in = unit(in);
      const Vec end = p + in * deepest;
      close.clear(); bones.clear();
      for (int m = 0; m < muscles; ++m) {
        const auto& a = shapes_[m];
        if (std::max(p.x, end.x) > a.low.x && std::min(p.x, end.x) < a.high.x && std::max(p.y, end.y) > a.low.y && std::min(p.y, end.y) < a.high.y && std::max(p.z, end.z) > a.low.z && std::min(p.z, end.z) < a.high.z) close.push_back(m);
      }
      for (int b = 0; b < static_cast<int>(body_.bones.size()); ++b) if (bone_clearance(b, p) < deepest) bones.push_back(b);
      for (float t = 2; t < deepest; t += step) {
        const Vec q = p + in * t;
        const auto wall = std::ranges::find_if(bones, [&](int b) { return bone_clearance(b, q) < 2 && bone_distance(b, q) < 2; });
        if (wall != bones.end()) {
          const auto part = body_.bones[*wall].role.part;
          if (part == Part::femur || part == Part::humerus || part == Part::tibia || part == Part::fibula || part == Part::radius || part == Part::ulna) out.round[v] = t + 12;
          break;
        }
        int best = -1; float near = 1.5f;
        for (const int m : close) if (const float d = muscle_distance(m, q); d < near) { near = d; best = m; }
        if (best < 0) continue;
        auto& list = found[static_cast<std::size_t>(v)];
        const auto same = std::ranges::find(list, static_cast<std::int16_t>(best), &Skin::Flesh::muscle);
        if (same != list.end()) same->thick += step; else list.push_back({static_cast<std::int16_t>(best), step});
      }
    }
  });
  out.flesh_first.assign(1, 0);
  for (const auto& list : found) { out.flesh.insert(out.flesh.end(), list.begin(), list.end()); out.flesh_first.push_back(static_cast<int>(out.flesh.size())); }
  return out;
}

void Solver::make_room(const Skin& skin, std::span<float> x, const Genes& genes) const {
  const auto size = [&](int m) { return genes.muscle * (m < static_cast<int>(genes.muscles.size()) ? genes.muscles[m] : 1.f); };
  const int n = static_cast<int>(skin.hold.size());
  std::vector<float> more(n), next;
  float most = 0;
  for (int v = 0; v < n; ++v) {
    float extra = 0;
    for (int k = skin.flesh_first[v]; k < skin.flesh_first[v + 1]; ++k) extra += skin.flesh[k].thick * (size(skin.flesh[k].muscle) - 1);
    if (extra <= 0) continue;
    const float r = skin.round[v];                                   // the same area in a ring around the bone
    more[v] = (std::sqrt(r * r + 2 * extra * std::max(.5f * r, r - .5f * extra)) - r) * skin.hold[v] * (1 - skin.cleft[v]);
    most = std::max(most, more[v]);
  }
  if (most < .5f) return;
  next = more;
  for (int turn = 0; turn < 10; ++turn) {
    for (int v = 0; v < n; ++v) {
      const int from = skin.first[v], to = skin.first[v + 1];
      if (skin.hold[v] <= 0 || from == to) continue;
      float sum = 0;
      for (int e = from; e < to; ++e) sum += more[skin.edges[e]];
      next[v] = .4f * more[v] + .6f * sum / f(to - from);
    }
    more.swap(next);
  }
  const auto normals = skin_normals(x, skin.triangles);
  std::vector<Vec> way(n);
  for (int v = 0; v < n; ++v) {
    Vec sum{normals[3 * v], normals[3 * v + 1], normals[3 * v + 2]};
    for (int e = skin.first[v]; e < skin.first[v + 1]; ++e) { const int o = 3 * skin.edges[e]; sum = sum + Vec{normals[o], normals[o + 1], normals[o + 2]}; }
    way[v] = unit(sum) * std::min(more[v], 60.f);
  }
  for (int v = 0; v < n; ++v) { x[3 * v] += way[v].x; x[3 * v + 1] += way[v].y; x[3 * v + 2] += way[v].z; }
}

float Solver::tension_at(const Skin& skin, int v) const noexcept {
  if (tension_.empty()) return .5f;
  float sum = 0, weight = 0;
  for (int k = 0; k < Skin::kNear; ++k) {
    const int m = skin.near[v * Skin::kNear + k];
    if (m < 0) break;
    if (m >= static_cast<int>(tension_.size())) continue;
    sum += std::clamp(tension_[m], 0.f, 1.f) / f(1 + k); weight += 1 / f(1 + k);
  }
  return weight > 0 ? sum / weight : .5f;
}

void Solver::cover(const Skin& skin, std::span<float> x, std::span<const float> normals, Genes genes) const {
  if (rays_ == 0) return;
  const int n = static_cast<int>(skin.fat.size()), muscles = static_cast<int>(shapes_.size());
  const auto at = [](std::span<const float> a, int v) { return Vec{a[3 * v], a[3 * v + 1], a[3 * v + 2]}; };
  // How thick the fat should be over every vertex.
  std::vector<int> held;
  std::vector<float> layer(n), fill(n), move(n), next(n), relief(n), even_out(n, 24);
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
    // Tension draws the relief out, a loose muscle gives way to the fat over it.
    const float tight = 2 * tension_at(skin, v) - 1;
    const float shown = (1 - skin.calm[v]) * (tight > 0 ? std::lerp(genes.definition, std::max(genes.definition, .85f), tight) : genes.definition * (1 + tight));
    const float lost = 1 / std::max(1.f, fat);                       // under much fat no muscle is seen
    even_out[v] = 24 * std::clamp(fat, 1.f, 2.f);
    const float show = relief[v] = lost * shown * skin.hold[v] * skin.hold[v];   // no ridge where the region ends
    const float loose = 1 + std::max(.5f * std::max(0.f, -tight), 1.2f * skin.calm[v]);
    // A breast keeps its form in all this fat, so what lies beside it grows the less, or the crease under it would be torn open.
    const float own = std::lerp(skin.fat[v], skin.even[v], show);
    layer[v] = fat_layer(skin, v, own, fat);
    if (layer[v] > own) layer[v] = std::lerp(own, layer[v], skin.gain[v]);
    fill[v] = skin.fill[v] * loose * std::lerp(1.f, .5f, show);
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
      const float spread = 5 + 12 * skin.wide[v] + 1.2f * std::min(layer[v], even_out[v]) * (1 - .7f * relief[v]);
      pull[e] = std::min(30.f, spread * spread / std::max(length * length, 4.f)) / f(skin.first[v + 1] - skin.first[v]);
    }
    way[v] = sum * (1 / std::max(norm(sum), 1e-6f));
  }
  // Skin squeezed in a fold is slack: it lies between its neighbours instead of clinging to the muscle below.
  std::vector<float> firm(n, 1), slack(n);
  for (const int v : held) {
    float least = 9, sum = 0; const int from = skin.first[v], to = skin.first[v + 1];
    for (int e = from; e < to; ++e) {
      const float ratio = norm(at(x, skin.edges[e]) - base[v]) / std::max(1.f, norm(at(skin.rest, skin.edges[e]) - at(skin.rest, v)));
      least = std::min(least, ratio); sum += ratio;
    }
    const float t = std::clamp((std::min(least * 1.15f, sum / f(std::max(1, to - from))) - .45f) / .35f, 0.f, 1.f);
    firm[v] = t * t * (3 - 2 * t) * (1 - skin.cleft[v]);
  }
  for (int pass = 0; pass < 2; ++pass) {
    slack = firm;
    for (const int v : held) {
      float sum = 0; const int from = skin.first[v], to = skin.first[v + 1];
      for (int e = from; e < to; ++e) sum += slack[skin.edges[e]];
      firm[v] = std::min(slack[v], .5f * slack[v] + .5f * sum / f(std::max(1, to - from)));
    }
  }
  constexpr float sink = -20;
  const int rounds = rays_ >= kMaxRays ? 4 : 3;
  std::vector<Memory> memory(n);
  constexpr int kChunk = 256;
  const int chunks = (static_cast<int>(held.size()) + kChunk - 1) / kChunk;
  // In a deep bend a muscle can slide under skin that it did not touch at rest.
  each(chunks, [&](int c) {
    for (int i = c * kChunk; i < std::min<int>((c + 1) * kChunk, static_cast<int>(held.size())); ++i) {
      const int v = held[i];
      const Vec p = base[v];
      std::array<float, 2> far{1e9f, 1e9f};
      for (int m = 0; m < std::min(muscles, Skin::kMaxMuscles); ++m) {
        const auto& a = shapes_[m];
        if (!(skin.kin[v][m / 64] >> (m % 64) & 1) || p.x < a.low.x || p.x > a.high.x || p.y < a.low.y || p.y > a.high.y || p.z < a.low.z || p.z > a.high.z) continue;
        bool known = false;
        for (int k = 0; k < Skin::kNear; ++k) known = known || skin.near[v * Skin::kNear + k] == m;
        if (known) continue;
        int hint = 0;
        for (int k = 1; k < static_cast<int>(a.sections.size()); ++k)
          if (dot(a.sections[k].centre - p, a.sections[k].centre - p) < dot(a.sections[hint].centre - p, a.sections[hint].centre - p)) hint = k;
        const int section = hint;
        const float d = muscle_distance(m, p, nullptr, &hint);
        const int slot = far[0] > far[1] ? 0 : 1;
        if (d > layer[v] || d >= far[slot]) continue;
        far[slot] = d; memory[v].guest[slot] = static_cast<std::int16_t>(m); memory[v].section[Skin::kNear + slot] = static_cast<std::int8_t>(section);
      }
    }
  });
  for (int round = 0; round < rounds; ++round) {
    each(chunks, [&](int c) {
      for (int i = c * kChunk; i < std::min<int>((c + 1) * kChunk, static_cast<int>(held.size())); ++i) {
        const int v = held[i];
        const float miss = layer[v] - under(skin, v, base[v] + way[v] * move[v], fill[v], memory[v]);
        move[v] = std::clamp((move[v] + miss) * skin.hold[v], sink, 30 + 2 * layer[v]);
      }
    });
    // Skin and fat are one elastic sheet: it minimises the miss plus its own bending over a length that
    // grows with the fat. The length is in mm, so finer triangles give the same shape, only smoother.
    next = move;
    for (int sweep = 0; sweep < 8; ++sweep)
      for (const int v : held) {
        float weight = firm[v] + .02f, sum = next[v] * firm[v];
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
      const float keep = (.03f + .13f * relief[v]) * reach[v];     // what may stay visible
      extra = extra > 0 ? std::max(0.f, extra - keep) : std::min(0.f, extra + 1.5f * keep);
      next[v] = move[v] + extra * .6f * skin.hold[v];
    }
    for (const int v : held) move[v] = next[v];
    place();
  }
}
}  // namespace rengine::lsg::living
