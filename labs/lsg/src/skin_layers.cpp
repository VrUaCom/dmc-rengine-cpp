#include "skin_layers.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <unordered_map>

// Fat as a layer that grows by depots, skin as a stretched sheet, and the rule that nothing leaves the skin.
namespace rengine::lsg::living {
namespace {
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float norm(Vec a) { return std::sqrt(dot(a, a)); }
Vec unit(Vec a) { return a * (1 / std::max(1e-9f, norm(a))); }
std::size_t z(int i) { return static_cast<std::size_t>(i); }
Vec at(std::span<const float> a, int i) { return {a[z(3 * i)], a[z(3 * i + 1)], a[z(3 * i + 2)]}; }
void put(std::span<float> a, int i, Vec v) { a[z(3 * i)] = v.x; a[z(3 * i + 1)] = v.y; a[z(3 * i + 2)] = v.z; }
Vec placed(const Pose& p, Vec v) { return Vec{dot(p.row[0], v), dot(p.row[1], v), dot(p.row[2], v)} + p.move; }

// Weights of the point of a triangle that is nearest to p.
std::array<float, 3> nearest(Vec p, Vec a, Vec b, Vec c) {
  const Vec ab = b - a, ac = c - a, ap = p - a;
  const float d1 = dot(ab, ap), d2 = dot(ac, ap);
  if (d1 <= 0 && d2 <= 0) return {1, 0, 0};
  const Vec bp = p - b; const float d3 = dot(ab, bp), d4 = dot(ac, bp);
  if (d3 >= 0 && d4 <= d3) return {0, 1, 0};
  const float vc = d1 * d4 - d3 * d2;
  if (vc <= 0 && d1 >= 0 && d3 <= 0) { const float t = d1 / std::max(1e-9f, d1 - d3); return {1 - t, t, 0}; }
  const Vec cp = p - c; const float d5 = dot(ab, cp), d6 = dot(ac, cp);
  if (d6 >= 0 && d5 <= d6) return {0, 0, 1};
  const float vb = d5 * d2 - d1 * d6;
  if (vb <= 0 && d2 >= 0 && d6 <= 0) { const float t = d2 / std::max(1e-9f, d2 - d6); return {1 - t, 0, t}; }
  const float va = d3 * d6 - d5 * d4;
  if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) { const float t = (d4 - d3) / std::max(1e-9f, (d4 - d3) + (d5 - d6)); return {0, 1 - t, t}; }
  const float sum = 1 / std::max(1e-12f, va + vb + vc), v = vb * sum, w = vc * sum;
  return {1 - v - w, v, w};
}

// Vertices in cells, to find the skin near a point.
class Cells {
public:
  Cells(std::span<const float> x, float size) : x_(x), size_(size) {
    for (int v = 0; v < static_cast<int>(x.size() / 3); ++v) cells_[key(at(x, v))].push_back(v);
  }
  int near(Vec p, int rings) const {
    float best = 1e18f; int found = -1;
    const float s = size_;
    for (int i = -rings; i <= rings; ++i) for (int j = -rings; j <= rings; ++j) for (int k = -rings; k <= rings; ++k) {
      const auto it = cells_.find(key(p + Vec{s * static_cast<float>(i), s * static_cast<float>(j), s * static_cast<float>(k)}));
      if (it == cells_.end()) continue;
      for (const int v : it->second) { const Vec d = at(x_, v) - p; if (const float q = dot(d, d); q < best) { best = q; found = v; } }
    }
    return found;
  }
  // All in the cell of p and those around it.
  template <class F> void around(Vec p, F f) const {
    for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) for (int k = -1; k <= 1; ++k)
      if (const auto it = cells_.find(key(p + Vec{size_ * static_cast<float>(i), size_ * static_cast<float>(j), size_ * static_cast<float>(k)})); it != cells_.end()) for (const int v : it->second) f(v);
  }

private:
  std::int64_t key(Vec p) const {
    const auto k = [this](float a) { return static_cast<std::int64_t>(std::floor(a / size_)) & 0xFFFFF; };
    return (k(p.x) << 40) | (k(p.y) << 20) | k(p.z);
  }
  std::span<const float> x_;
  float size_;
  std::unordered_map<std::int64_t, std::vector<int>> cells_;
};

// Points spread over the surface of a bone at rest, with the direction out of it.
std::vector<std::pair<Vec, Vec>> crust(const Bone& b, float apart) {
  std::vector<std::pair<Vec, Vec>> out;
  const int step = std::max(1, static_cast<int>(std::lround(apart / b.cell)));
  for (int i = 0; i < b.size[0]; i += step) for (int j = 0; j < b.size[1]; j += step) for (int k = 0; k < b.size[2]; k += step) {
    const Vec q = b.corner + Vec{static_cast<float>(i), static_cast<float>(j), static_cast<float>(k)} * b.cell;
    Vec p = b.middle + b.axes[0] * q.x + b.axes[1] * q.y + b.axes[2] * q.z, n;
    float d = b.distance(p, &n);
    if (std::abs(d) > .8f * b.cell * static_cast<float>(step)) continue;
    for (int r = 0; r < 2; ++r) { p = p - n * d; d = b.distance(p, &n); }
    if (std::abs(d) < .5f) out.emplace_back(p, unit(n));
  }
  return out;
}
constexpr float kDermis = 1.6f;                                     // skin itself does not grow with the fat
}  // namespace

float fat_layer(const Skin& skin, int v, float rest, float fat) noexcept {
  const float share = std::pow(std::max(fat, .02f), skin.depot[z(v)]), own = rest <= kDermis ? rest : kDermis + (rest - kDermis) * share;
  if (share <= 1) return own;
  // What is lost goes from every place by its own thickness; what is gained comes as a broad sheet. Breasts keep their form.
  const float sheet = std::min(skin.broad[z(v)], 2.5f * std::max(rest, kDermis) + 2) - kDermis;
  return std::lerp(rest + std::max(0.f, sheet) * (share - 1), own, std::clamp((skin.fat[z(v)] - 25) / 15, 0.f, 1.f));
}

std::vector<float> skin_strain(const Skin& skin, std::span<const float> x) {
  std::vector<float> out(skin.hold.size());
  for (int v = 0; v < static_cast<int>(out.size()); ++v) {
    const int from = skin.first[z(v)], to = skin.first[z(v + 1)];
    float now = 0, then = 0;
    for (int e = from; e < to; ++e) { now += norm(at(x, skin.edges[z(e)]) - at(x, v)); then += skin.length[z(e)]; }
    out[z(v)] = then > 0 ? now / then - 1 : 0.f;
  }
  return out;
}

// A scanned skeleton and a skin from another person never agree everywhere. Bones that stand out of the resting skin
// are moved and scaled a little, the skull as one piece, until skin covers them.
void Solver::fit(std::span<const float> skin, std::span<const int> tri) {
  const auto normal = skin_normals(skin, tri);
  const Cells cells(skin, 20);
  std::vector<std::vector<Bone*>> groups(1);
  for (auto& b : body_.bones) if (b.deep) continue; else if (of_skull(b.role.part)) groups[0].push_back(&b); else groups.push_back({&b});
  for (auto& group : groups) {
    if (group.empty()) continue;
    std::vector<std::pair<Vec, Vec>> points;
    for (const Bone* b : group) { const auto more = crust(*b, 4); points.insert(points.end(), more.begin(), more.end()); }
    if (points.empty()) continue;
    Vec centre{};
    for (const auto& p : points) centre = centre + p.first;
    centre = centre * (1 / static_cast<float>(points.size()));
    const bool small = group.size() == 1 && group[0]->thin;
    const float most = small ? 6.f : 3.f;
    float scale = 1; Vec move{};
    for (int round = 0; round < 60; ++round) {
      Vec pull{}; float shrink = 0, inertia = 0, worst = 0; int count = 0;
      for (const auto& [rest, out] : points) {
        const Vec arm = (rest - centre) * scale, p = centre + arm + move;
        const int v = cells.near(p, 1);
        if (v < 0) continue;
        const Vec n = at(normal, v);
        if (dot(n, out) < .3f) continue;                            // the inside of the mouth is not the skin over a bone
        const float miss = dot(p - at(skin, v), n) + 1.5f;
        if (miss <= 0 || miss > 14) continue;
        worst = std::max(worst, miss);
        pull = pull - n * miss; shrink += miss * dot(n, arm); inertia += dot(arm, arm); ++count;
      }
      if (count == 0 || worst < .3f) break;
      move = move + pull * (.5f / static_cast<float>(count));
      if (const float far = norm(move); far > most) move = move * (most / far);   // more would spoil the joints; the rest the skin does
      scale = std::max(small ? .85f : .965f, scale * (1 - std::clamp(.5f * shrink / std::max(1.f, inertia), 0.f, .01f)));
    }
    for (Bone* b : group) {
      b->middle = centre + (b->middle - centre) * scale + move;
      b->corner = b->corner * scale; b->cell *= scale; b->band *= scale; b->step *= scale;
    }
  }
}

void Solver::attach(Skin& skin) const {
  const int n = static_cast<int>(skin.hold.size());
  skin.length.resize(skin.edges.size());
  for (int v = 0; v < n; ++v) for (int e = skin.first[z(v)]; e < skin.first[z(v + 1)]; ++e) skin.length[z(e)] = std::max(.1f, norm(at(skin.rest, skin.edges[z(e)]) - at(skin.rest, v)));
  skin.fan_first.assign(z(n + 1), 0);
  for (const int v : skin.triangles) ++skin.fan_first[z(v + 1)];
  for (int v = 0; v < n; ++v) skin.fan_first[z(v + 1)] += skin.fan_first[z(v)];
  skin.fan.resize(skin.triangles.size());
  auto next = skin.fan_first;
  for (std::size_t t = 0; t < skin.triangles.size(); ++t) skin.fan[z(next[z(skin.triangles[t])]++)] = static_cast<int>(t / 3);
  skin.depot.assign(z(n), 1);
  for (int v = 0; v < n; ++v) {
    float sum = .15f, share = .15f;
    for (const auto& d : body_.depots) {
      const float far = norm(at(skin.rest, v) - d.centre) / d.radius, w = far < 1.5f ? std::exp(-3 * far * far) : 0.f;
      sum += w * d.share; share += w;
    }
    skin.depot[z(v)] = sum / share;
  }
  int skipped = 0;
  const Cells cells(skin.rest, 24);
  const int count = static_cast<int>(body_.bones.size());
  for (int b = 0; b < count; ++b) {
    const Bone& bone = body_.bones[z(b)];
    if (bone.deep) continue;
    const float size = bone.cell * static_cast<float>(*std::max_element(bone.size.begin(), bone.size.end()));
    for (const auto& [p, out] : crust(bone, size < 40 ? 2.f : size < 70 ? 2.5f : 5.f)) {
      const int v = cells.near(p, 1);
      const Vec normal = v < 0 ? out : at(skin.normal, v);
      const float deep = v < 0 ? 99.f : dot(at(skin.rest, v) - p, normal);
      if (deep > 20 && !bone.thin) {                                // far from the skin, unless a fold comes down to it
        if (++skipped % 4 == 0) skin.studs.push_back({b, -1, p, deep});
        continue;
      }
      if (dot(normal, out) < .3f || deep > 20 || deep < -8) continue;
      skin.studs.push_back({b, v, p, deep});
    }
  }
}

void Solver::tighten(const Skin& skin, std::span<float> x, const Genes& genes) const {
  if (rays_ == 0) return;
  const int n = static_cast<int>(skin.hold.size());
  std::vector<int> held;
  std::vector<Vec> start(z(n)), step(z(n));
  const auto normal = skin_normals(x, skin.inner);
  std::vector<float> give(z(n));
  for (int v = 0; v < n; ++v) {
    start[z(v)] = at(x, v);
    if (skin.hold[z(v)] <= 0) continue;
    held.push_back(v);
    give[z(v)] = skin.hold[z(v)] * std::min(6.f, .3f * fat_layer(skin, v, skin.fat[z(v)], genes.fat));
  }
  // Young, taut skin is shorter than what it covers even at rest; loose skin hardly pulls.
  const float shorter = 1 - .14f * std::clamp(genes.tight - 1, 0.f, 1.f), pull = .7f * std::clamp(genes.tight, 0.f, 1.f);
  constexpr int chunk = 512;
  const int chunks = (static_cast<int>(held.size()) + chunk - 1) / chunk, rounds = rays_ >= 20 ? 14 : 6;
  for (int round = 0; round < rounds; ++round) {
    each(chunks, [&](int c) {
      for (int i = c * chunk; i < std::min<int>((c + 1) * chunk, static_cast<int>(held.size())); ++i) {
        const int v = held[z(i)];
        const Vec p = at(x, v); Vec sum{}; float weight = 0;
        for (int e = skin.first[z(v)]; e < skin.first[z(v + 1)]; ++e) {
          const Vec d = at(x, skin.edges[z(e)]) - p;
          const float l = norm(d), rest = skin.length[z(e)] * shorter, strain = l / rest - 1;
          // Collagen is slack at first and takes over once the skin is drawn: soft up to a tenth, then ever stiffer.
          const float k = (strain > 0 ? .3f + 6 * std::min(strain, 1.f) : .05f) / rest;
          if (strain > 0) sum = sum + d * (k * (l - rest) / l);
          weight += k;
        }
        step[z(v)] = weight > 0 ? sum * (pull / weight) : Vec{};
      }
    });
    for (const int v : held) {
      const Vec a = at(normal, v);
      Vec q = at(x, v) + step[z(v)] * skin.hold[z(v)] - start[z(v)];
      const float up = dot(q, a); Vec along = q - a * up;
      // The sheet slides over the fascia as far as its loose fibres let it, and presses the fat only so much.
      const float most = 14 * skin.hold[z(v)], far = norm(along);
      if (far > most) along = along * (most / far);
      put(x, v, start[z(v)] + along + a * std::clamp(up, -give[z(v)], 8 * skin.hold[z(v)]));
    }
  }
  // Loose skin does not carry its fat: the layer hangs down over what lies below, most where the skin stands upright.
  if (const float loose = 1 - std::clamp(genes.tight, 0.f, 1.f); loose > 0) {
    std::vector<float> down(z(n)), next;
    for (const int v : held) down[z(v)] = loose * skin.hold[z(v)] * std::min(22.f, .6f * fat_layer(skin, v, skin.fat[z(v)], genes.fat)) * (1 - std::abs(at(normal, v).y));
    for (int round = 0; round < 6; ++round) {
      next = down;
      for (const int v : held) {
        float sum = 0; int count = 0;
        for (int e = skin.first[z(v)]; e < skin.first[z(v + 1)]; ++e) { sum += down[z(skin.edges[z(e)])]; ++count; }
        if (count > 0) next[z(v)] = std::lerp(down[z(v)], sum / static_cast<float>(count), .5f);
      }
      down.swap(next);
    }
    for (const int v : held) put(x, v, at(x, v) - Vec{0, down[z(v)], 0});
  }
  // Fat that tight skin pressed away moves aside.
  std::vector<float> before(x.size()), source(z(n));
  for (int v = 0; v < n; ++v) { put(before, v, start[z(v)]); source[z(v)] = std::max(0.f, dot(start[z(v)] - at(x, v), at(normal, v))); }
  if (const double lost = volume(before, skin.triangles) - volume(x, skin.triangles); lost > 0) swell(skin, x, std::move(source), std::vector<float>(z(n)), lost, 12, 6);
}

constexpr float kColumn = 12;
Shell::Shell(std::span<const float> x, std::span<const int> tri) : x_(x), tri_(tri), box_(2 * tri.size()) {
  for (std::size_t t = 0; t + 2 < tri.size(); t += 3) {
    const Vec a = at(x, tri[t]), b = at(x, tri[t + 1]), c = at(x, tri[t + 2]);
    const float in[6]{std::min({a.x, b.x, c.x}), std::min({a.y, b.y, c.y}), std::min({a.z, b.z, c.z}), std::max({a.x, b.x, c.x}), std::max({a.y, b.y, c.y}), std::max({a.z, b.z, c.z})};
    std::copy(in, in + 6, box_.begin() + static_cast<std::ptrdiff_t>(2 * t));
  }
  if (tri.empty()) return;
  Vec high{-1e9f, -1e9f, -1e9f}; low_ = {1e9f, 1e9f, 1e9f};
  for (std::size_t b = 0; b < box_.size(); b += 6) {
    low_.y = std::min(low_.y, box_[b + 1]); low_.z = std::min(low_.z, box_[b + 2]);
    high.y = std::max(high.y, box_[b + 4]); high.z = std::max(high.z, box_[b + 5]);
  }
  wide_ = static_cast<int>((high.y - low_.y) / kColumn) + 1; deep_ = static_cast<int>((high.z - low_.z) / kColumn) + 1;
  const auto cells = [&](std::size_t b, auto&& use) {
    for (int i = static_cast<int>((box_[b + 1] - low_.y) / kColumn); i <= static_cast<int>((box_[b + 4] - low_.y) / kColumn); ++i)
      for (int k = static_cast<int>((box_[b + 2] - low_.z) / kColumn); k <= static_cast<int>((box_[b + 5] - low_.z) / kColumn); ++k) use(z(i * deep_ + k));
  };
  column_.assign(z(wide_ * deep_) + 1, 0);
  for (std::size_t b = 0; b < box_.size(); b += 6) cells(b, [&](std::size_t c) { ++column_[c + 1]; });
  for (std::size_t c = 1; c < column_.size(); ++c) column_[c] += column_[c - 1];
  listed_.resize(z(column_.back()));
  auto next = column_;
  for (std::size_t b = 0; b < box_.size(); b += 6) cells(b, [&](std::size_t c) { listed_[z(next[c]++)] = static_cast<int>(b / 6); });
}
bool Shell::inside(Vec p) const {
  const int i = static_cast<int>(std::floor((p.y - low_.y) / kColumn)), k = static_cast<int>(std::floor((p.z - low_.z) / kColumn));
  if (i < 0 || k < 0 || i >= wide_ || k >= deep_) return false;
  const std::size_t cell = z(i * deep_ + k);
  // A hair to the side, so that the line does not run along an edge.
  const double y = static_cast<double>(p.y) + 1.37e-3, q = static_cast<double>(p.z) + 9.1e-4;
  int around = 0;
  for (int e = column_[cell]; e < column_[cell + 1]; ++e) {
    const int t = listed_[z(e)];
    if (box_[z(6 * t + 3)] < p.x) continue;
    const Vec a = at(x_, tri_[z(3 * t)]), b = at(x_, tri_[z(3 * t + 1)]), c = at(x_, tri_[z(3 * t + 2)]);
    const double ay = a.y - y, az = a.z - q, by = b.y - y, bz = b.z - q, cy = c.y - y, cz = c.z - q;
    const double u = by * cz - bz * cy, v = cy * az - cz * ay, w = ay * bz - az * by;
    if (!((u > 0 && v > 0 && w > 0) || (u < 0 && v < 0 && w < 0))) continue;
    if ((u * a.x + v * b.x + w * c.x) / (u + v + w) > p.x) around += u > 0 ? 1 : -1;
  }
  return around > 0;
}

std::vector<int> Shell::close(Vec low, Vec high) const {
  std::vector<int> out;
  for (int t = 0; t < static_cast<int>(tri_.size() / 3); ++t) {
    const float* b = &box_[z(6 * t)];
    if (b[0] < high.x && b[1] < high.y && b[2] < high.z && b[3] > low.x && b[4] > low.y && b[5] > low.z) out.push_back(t);
  }
  return out;
}

void Shell::look(const std::vector<int>& close, const Section& s, float reach, std::span<float> limit, std::span<int> facing) const {
  std::fill(limit.begin(), limit.end(), 1e9f); std::fill(facing.begin(), facing.end(), 0);
  const int rays = static_cast<int>(limit.size());
  const float turn = static_cast<float>(rays) / (2 * std::numbers::pi_v<float>), half = .5f * static_cast<float>(rays);
  for (const int t : close) {
    const float* b = &box_[z(6 * t)];
    if (b[0] > s.centre.x + reach || b[1] > s.centre.y + reach || b[2] > s.centre.z + reach || b[3] < s.centre.x - reach || b[4] < s.centre.y - reach || b[5] < s.centre.z - reach) continue;
    const Vec p = at(x_, tri_[z(3 * t)]) - s.centre, q = at(x_, tri_[z(3 * t + 1)]) - s.centre, r = at(x_, tri_[z(3 * t + 2)]) - s.centre;
    const float u = dot(p, s.along), v = dot(q, s.along), w = dot(r, s.along);
    if ((u > 0 && v > 0 && w > 0) || (u < 0 && v < 0 && w < 0)) continue;
    // The triangle cuts the plane of the section in a line; a ray meets it where the line stands.
    std::array<std::array<float, 2>, 3> cut{}; int k = 0;
    const auto edge = [&](Vec c, float g, Vec d, float h) {
      if (k < 2 && (g > 0) != (h > 0)) { const Vec e = c + (d - c) * (g / (g - h)); cut[z(k++)] = {dot(e, s.side), dot(e, s.up)}; }
    };
    edge(p, u, q, v); edge(q, v, r, w); edge(r, w, p, u);
    if (k < 2) continue;
    const Vec normal = cross(q - p, r - p);
    const float nx = dot(normal, s.side), ny = dot(normal, s.up);
    const float from = std::atan2(cut[0][1], cut[0][0]) * turn;
    float by = std::atan2(cut[1][1], cut[1][0]) * turn - from;
    if (by > half) by -= 2 * half; else if (by < -half) by += 2 * half;
    const float lowest = std::min(from, from + by), top = std::max(from, from + by);
    for (int j = static_cast<int>(std::ceil(lowest - 1e-3f)); static_cast<float>(j) <= top + 1e-3f; ++j) {
      const float angle = static_cast<float>(j) / turn, cx = std::cos(angle), cy = std::sin(angle), against = cx * nx + cy * ny;
      if (std::abs(against) < 1e-6f) continue;
      const float d = (cut[0][0] * nx + cut[0][1] * ny) / against;
      const int ray = ((j % rays) + rays) % rays;
      if (d <= 0 || d >= limit[z(ray)]) continue;
      limit[z(ray)] = d; facing[z(ray)] = against > 0 ? 1 : -1;
    }
  }
}

bool Shell::enter(Section& s, std::span<const float> limit, std::span<const int> facing) {
  int entry = -1, inside = 0, outside = 0;
  for (int j = 0; j < static_cast<int>(limit.size()); ++j) {
    inside += facing[z(j)] > 0; outside += facing[z(j)] < 0;
    if (facing[z(j)] < 0 && (entry < 0 || limit[z(j)] < limit[z(entry)])) entry = j;
  }
  if (outside <= inside || entry < 0) return false;
  const float angle = 2 * std::numbers::pi_v<float> * static_cast<float>(entry) / static_cast<float>(limit.size());
  s.centre = s.centre + (s.side * std::cos(angle) + s.up * std::sin(angle)) * (limit[z(entry)] + 2.5f);
  return true;
}

void Solver::string(const Skin& skin, std::span<float> x, std::span<const Pose> poses) const {
  if (rays_ == 0) return;
  const int n = static_cast<int>(skin.hold.size());
  std::vector<Vec> own(z(n)), push, next;
  bool any = false;
  for (const auto& h : body_.hinges) {
    if (h.reach > 140 || norm(h.centre - body_.at.shoulder) < 1 || norm(Vec{-h.centre.x, h.centre.y, h.centre.z} - body_.at.shoulder) < 1) continue;   // the knee and the elbow
    const Pose &one = poses[z(h.above)], &two = poses[z(h.below)];
    float same = 0; for (std::size_t r = 0; r < 3; ++r) same += dot(one.row[r], two.row[r]);
    const float bend = std::acos(std::clamp(.5f * (same - 1), -1.f, 1.f)), begun = std::clamp((bend - .35f) / .7f, 0.f, 1.f), drawn = begun * begun * (3 - 2 * begun);
    if (drawn <= 0) continue;                                        // a straight limb: the tendons lie flat beside the bone
    const Vec joint = placed(one, h.centre);
    for (int v = 0; v < n; ++v) {
      if (skin.hold[z(v)] <= 0 || norm(at(skin.rest, v) - h.centre) > 1.3f * h.reach) continue;
      const Vec p = at(x, v);
      Vec sum{}; float weight = 0;                                     // of all cords here, so that none takes over at once
      for (int k = 0; k < Skin::kNear; ++k) {
        const int m = skin.near[z(v * Skin::kNear + k)];
        if (m < 0) break;
        if (m >= static_cast<int>(shapes_.size())) continue;
        const auto& a = shapes_[z(m)];
        const int last = static_cast<int>(a.sections.size()) - 1;
        const float u = std::clamp(skin.where[z(v * Skin::kNear + k)], 0.f, 1.f) * static_cast<float>(last);
        const int i = std::min(last - 1, static_cast<int>(u));
        const Vec from = a.sections[z(i)].centre, to = a.sections[z(i + 1)].centre, along = unit(to - from);
        // The nearest place on this stretch and those beside it.
        Vec c{}; float near = 1e9f;
        for (int e = std::max(0, i - 1); e <= std::min(last - 1, i + 1); ++e) {
          const Vec b = a.sections[z(e)].centre, w = a.sections[z(e + 1)].centre - b;
          const Vec q = b + w * std::clamp(dot(p - b, w) / std::max(1e-3f, dot(w, w)), 0.f, 1.f);
          if (const float d = norm(p - q); d < near) { near = d; c = q; }
        }
        Vec out = c - joint; out = out - along * dot(out, along);
        const float arm = norm(out);
        if (arm < 12) continue;
        out = out * (1 / arm);
        const float r = std::min(6.f, std::sqrt(a.sections[z(i)].area / std::numbers::pi_v<float>));
        const Vec q = p - c;
        const float up = dot(q, out), aside = norm(q - out * up - along * dot(q, along));
        const float need = std::min(45.f, r + 2.5f - up) * std::clamp(1 - (aside - r) / 16, 0.f, 1.f) * skin.hold[z(v)] * drawn;
        if (need > 0) { sum = sum + out * (need * need); weight += need; }
      }
      if (weight > 0) { own[z(v)] = sum * (1 / weight); any = true; }
    }
  }
  if (!any) return;
  // Between the cords and beside them the skin is a taut sheet.
  push = next = own;
  for (int sweep = 0; sweep < 14; ++sweep) {
    for (int v = 0; v < n; ++v) {
      const int from = skin.first[z(v)], to = skin.first[z(v + 1)];
      if (skin.hold[z(v)] <= 0 || from == to) continue;
      Vec sum{};
      for (int e = from; e < to; ++e) sum = sum + push[z(skin.edges[z(e)])];
      sum = sum * (.96f / static_cast<float>(to - from));
      const float need = norm(own[z(v)]);
      if (need > .01f) { const Vec o = own[z(v)] * (1 / need); if (const float have = dot(sum, o); have < need) sum = sum + o * (need - have); }
      next[z(v)] = sum;
    }
    push.swap(next);
  }
  for (int v = 0; v < n; ++v) if (dot(push[z(v)], push[z(v)]) > 1e-4f) put(x, v, at(x, v) + push[z(v)]);
}

void Solver::span(const Skin& skin, std::span<float> x, std::span<const Pose> poses) const {
  if (rays_ == 0) return;
  const int n = static_cast<int>(skin.hold.size());
  // Where a sheet of fascia is drawn over the side of a joint: its middle at rest, how far it reaches, the parts it joins, from which bend on.
  struct Drawn { Vec middle; float reach; int above, below; float side, begins; };
  std::vector<Drawn> places;
  for (const auto& s : body_.sheets) {
    if (std::string_view(s.name) != "iliotibial band") continue;
    const float d = s.from.x < 0 ? -1.f : 1.f;
    const Vec upper = s.from + (s.to - s.from) * .08f;
    Vec middle = upper;                                              // the trochanter: what stands out most at the top of the thigh bone
    float most = -1e9f;
    for (const auto& stud : skin.studs) if (body_.bones[z(stud.bone)].role.part == Part::femur && norm(stud.rest - upper) < 75 && stud.rest.x * d > most) { most = stud.rest.x * d; middle = stud.rest; }
    places.push_back({middle, 165, 0, d < 0 ? 6 : 1, d, .9f});
    // Both sides of the hollow of the knee.
    const int thigh = d < 0 ? 6 : 1;
    for (const auto& h : body_.hinges) if (h.above == thigh && h.below == thigh + 1)
      for (const float way : {d, -d}) places.push_back({h.centre + Vec{45 * way, 0, -35}, way == d ? 105.f : 75.f, h.above, h.below, way, 1.2f});
  }
  for (const auto& at_place : places) {
    const float d = at_place.side, kReach = at_place.reach;
    const Vec middle = at_place.middle;
    const Pose &one = poses[z(at_place.above)], &two = poses[z(at_place.below)];
    float same = 0; for (std::size_t r = 0; r < 3; ++r) same += dot(one.row[r], two.row[r]);
    const float bend = std::acos(std::clamp(.5f * (same - 1), -1.f, 1.f)), begun = std::clamp((bend - at_place.begins) / .8f, 0.f, 1.f), drawn = begun * begun * (3 - 2 * begun);
    if (drawn <= 0) continue;
    const auto side = [&](const Pose& p) { return Vec{p.row[0].x * d, p.row[1].x * d, p.row[2].x * d}; };
    const Vec out = unit(side(one) + side(two));
    std::vector<int> patch; std::vector<float> loose;
    for (int v = 0; v < n; ++v) {
      if (skin.hold[z(v)] <= 0) continue;
      const float in = std::clamp((1 - norm(at(skin.rest, v) - middle) / kReach) / .45f, 0.f, 1.f) *
                       std::clamp((at(skin.normal, v).x * d + .05f) / .4f, 0.f, 1.f) *     // this side only: the groin folds by itself
                       (at_place.above ? std::clamp((middle.z + 45 - at(skin.rest, v).z) / 30, 0.f, 1.f) : 1.f);     // and not the knee-cap
      if (in > 0) { patch.push_back(v); loose.push_back(in * in * (3 - 2 * in) * skin.hold[z(v)]); }
    }
    // What stands out of the bone carries it like the pole of a tent.
    struct Pole { Vec top; float clear; };
    std::vector<Pole> poles;
    for (const auto& stud : skin.studs) {
      const Part part = body_.bones[z(stud.bone)].role.part;
      const bool upper = part == Part::femur, lower = at_place.above != 0 && (part == Part::tibia || part == Part::fibula);
      if ((upper || lower) && dot(stud.rest - (at_place.above ? middle - Vec{45 * d, 0, 0} : Vec{}), {d, 0, 0}) > 0 && norm(stud.rest - middle) < .6f * kReach)
        poles.push_back({placed(upper == (at_place.above != 0) ? one : two, stud.rest), std::clamp(.6f * stud.deep, 4.f, 9.f)});
    }
    // A sheet that is drawn lies smooth between its rims. What it loses of the form it had at rest is laid on again, turned with the skin.
    const auto drawn_out = [&](std::span<const float> from_skin) {
      std::vector<float> even(from_skin.begin(), from_skin.end());
      for (int sweep = 0; sweep < (at_place.above ? 40 : 100); ++sweep)
        for (std::size_t i = 0; i < patch.size(); ++i) {
          const int v = patch[i], from = skin.first[z(v)], to = skin.first[z(v + 1)];
          Vec sum{};
          for (int e = from; e < to; ++e) sum = sum + at(even, skin.edges[z(e)]);
          if (from < to) put(even, v, at(even, v) + (sum * (1 / static_cast<float>(to - from)) - at(even, v)) * loose[i]);
        }
      return even;
    };
    const auto calm = drawn_out(skin.rest);
    auto even = drawn_out(x);
    const auto calm_out = skin_normals(calm, skin.triangles), even_out = skin_normals(even, skin.triangles);
    std::vector<Vec> form(patch.size());
    for (std::size_t i = 0; i < patch.size(); ++i) {
      const int v = patch[i];
      const Vec lost = at(skin.rest, v) - at(calm, v), n0 = at(calm_out, v), n1 = at(even_out, v);
      int got = 0;
      for (int e = skin.first[z(v)]; e < skin.first[z(v + 1)]; ++e) {
        const int o = skin.edges[z(e)];
        Vec a = at(calm, o) - at(calm, v), b = at(even, o) - at(even, v);
        a = a - n0 * dot(a, n0); b = b - n1 * dot(b, n1);
        if (norm(a) < 1e-3f || norm(b) < 1e-3f) continue;
        a = unit(a); b = unit(b); ++got;
        form[i] = form[i] + n1 * dot(lost, n0) + b * dot(lost, a) + cross(n1, b) * dot(lost, cross(n0, a));
      }
      if (got) form[i] = form[i] * (1 / static_cast<float>(got));
    }
    for (std::size_t i = 0; i < patch.size(); ++i) {
      const int v = patch[i];
      put(even, v, at(x, v) + (at(even, v) + form[i] - at(x, v)) * (drawn * std::min(1.f, 2 * loose[i])));
    }
    // Over the trochanter it is lifted, and what lies around goes along.
    std::vector<float> lift(z(n)), next(z(n));
    for (int turn = 0; turn < 3; ++turn) {
      for (std::size_t i = 0; i < patch.size(); ++i) {
        const Vec p = at(even, patch[i]) + out * lift[z(patch[i])];
        float need = 0;
        for (const auto& pole : poles) {
          const Vec way = pole.top - p; const float up = dot(way, out) + pole.clear * drawn;
          if (up > need && dot(way, way) - dot(way, out) * dot(way, out) < 200) need = up;
        }
        lift[z(patch[i])] += std::min(need, 40.f) * std::min(1.f, 3 * loose[i]);
      }
      if (turn == 2) break;
      for (int sweep = 0; sweep < 8; ++sweep) {
        next = lift;
        for (const int v : patch) {
          float sum = 0; const int from = skin.first[z(v)], to = skin.first[z(v + 1)];
          for (int e = from; e < to; ++e) sum += lift[z(skin.edges[z(e)])];
          next[z(v)] = std::max(lift[z(v)], .97f * sum / static_cast<float>(std::max(1, to - from)));
        }
        lift.swap(next);
      }
    }
    for (const int v : patch) put(x, v, at(even, v) + out * lift[z(v)]);
  }
}

void Solver::enclose(const Skin& skin, std::span<float> x, Flow* flow) {
  const int n = static_cast<int>(skin.hold.size());
  // 1. Bone is hard: the skin over it moves out.
  {
    std::vector<Vec> push(z(n)), home(z(n));
    for (int v = 0; v < n; ++v) home[z(v)] = at(x, v);
    std::vector<int> over(skin.studs.size());
    std::vector<Vec> place(skin.studs.size());
    const Cells cells(x, 14);
    for (std::size_t s = 0; s < skin.studs.size(); ++s) { over[s] = skin.studs[s].vertex; place[s] = placed(bone_poses_[z(skin.studs[s].bone)], skin.studs[s].rest); if (over[s] < 0) over[s] = cells.near(place[s], 1); }
    struct Hit { std::array<int, 3> corner{}; Vec way{}; float miss{-99}; };
    std::vector<int> watch(skin.studs.size());                       // after the first round only bone close to the skin
    for (std::size_t s = 0; s < watch.size(); ++s) watch[s] = static_cast<int>(s);
    std::vector<Hit> hits(skin.studs.size());
    constexpr int chunk = 512;
    const auto lift = [&](int rounds) {
      for (int round = 0; round < rounds; ++round) {
        bool moved = false;
        std::fill(push.begin(), push.end(), Vec{});
        each((static_cast<int>(watch.size()) + chunk - 1) / chunk, [&](int c) {
        for (std::size_t i = z(c * chunk); i < std::min(watch.size(), z((c + 1) * chunk)); ++i) {
          const auto s = z(watch[i]);
          hits[s] = {};
          const Vec p = place[s]; int v = over[s];
          if (v < 0) continue;
          for (int walk = 0; walk < 12; ++walk) {                      // the skin slides over the bone
            int best = v; float far = dot(at(x, v) - p, at(x, v) - p);
            for (int e = skin.first[z(v)]; e < skin.first[z(v + 1)]; ++e) { const Vec d = at(x, skin.edges[z(e)]) - p; if (const float q = dot(d, d); q < far) { far = q; best = skin.edges[z(e)]; } }
            if (best == v) break;
            v = best;
          }
          over[s] = v;
          // Skin slides a little way over a bone, but never to the next finger.
          const int own = skin.studs[s].vertex < 0 ? v : skin.studs[s].vertex;
          if (v != own && norm(at(skin.rest, v) - at(skin.rest, own)) > 6 + 90 * skin.hold[z(v)]) { over[s] = own; continue; }
          if (dot(at(skin.normal, v), at(skin.normal, own)) < .1f) continue;   // lips and eyelids have an inner side
          float close = 1e18f, out = 0; Vec way{}; const int* corner = nullptr;
          for (int k = skin.fan_first[z(v)]; k < skin.fan_first[z(v + 1)]; ++k) {
            const int* t = &skin.triangles[z(3 * skin.fan[z(k)])];
            const Vec a = at(x, t[0]), b = at(x, t[1]), c = at(x, t[2]);
            const auto w = nearest(p, a, b, c);
            const Vec d = p - (a * w[0] + b * w[1] + c * w[2]);
            // At an edge or a corner all triangles are as near; the one that faces the point says on which side it is.
            if (const float q = dot(d, d); q < close + 1e-2f) {
              const Vec face = unit(cross(b - a, c - a)); const float off = dot(p - a, face);
              if (q < close - 1e-2f || std::abs(off) > std::abs(out)) { way = face; out = off; corner = t; }
              close = std::min(close, q);
            }
          }
          // In a crease a triangle can lie inside out, and bone deep below it looks far out. Bone lifts skin only to the side on which skin lies on it.
          const Pose& bone = bone_poses_[z(skin.studs[s].bone)]; const Vec lies = at(skin.normal, own);
          if (dot(way, {dot(bone.row[0], lies), dot(bone.row[1], lies), dot(bone.row[2], lies)}) < 0) continue;
          const float miss = out + std::clamp(.6f * skin.studs[s].deep, .4f, 1.5f);
          if (corner) hits[s] = {{corner[0], corner[1], corner[2]}, way, miss};
        }
        });
        std::vector<int> next;
        for (const int s : watch) {
          const auto& [corner, way, miss] = hits[z(s)];
          if (miss > -6) next.push_back(s);
          if (miss <= .05f || miss > 10 + 15 * skin.hold[z(corner[0])]) continue;
          moved = true;
          const float now = std::min(miss, 2.5f + 1.5f * skin.hold[z(corner[0])]);                      // small steps, or a crowd of points throws a vertex about
          for (int k = 0; k < 3; ++k) if (norm(push[z(corner[k])]) < now) push[z(corner[k])] = way * now;
        }
        watch.swap(next);
        if (!moved) break;
        // Skin over flesh is a sheet: what lies around the place is lifted along.
        for (int v = 0; v < n; ++v) {
          Vec sum = push[z(v)];
          const int from = skin.first[z(v)], to = skin.first[z(v + 1)];
          if (skin.hold[z(v)] > .5f) for (int e = from; e < to; ++e) if (const Vec o = push[z(skin.edges[z(e)])] * .45f; dot(o, o) > dot(sum, sum)) sum = o;
          if (dot(sum, sum) <= 0) continue;
          Vec far = at(x, v) + sum - home[z(v)];
          const float most = 5 + 13 * skin.hold[z(v)];
          if (const float l = norm(far); l > most) far = far * (most / l);
          put(x, v, home[z(v)] + far);
        }
      }
    };
    lift(8);
    // Where that went into another part of the body, the flesh there gives way.
    std::vector<float> stiff(z(n)); std::vector<char> near(z(n));
    constexpr float kFirm = 5;                                       // mm that bone has to lift it, to hold it for good
    int lifted = 0;
    for (int v = 0; v < n; ++v) if (const float far = norm(at(x, v) - home[z(v)]); far > .5f) stiff[z(v)] = std::min(1.f, far / kFirm), ++lifted;
    if (lifted && rays_ > 0) {
      const Cells there(x, 24);
      const auto facing = skin_normals(x, skin.triangles);
      int met = 0;
      for (int v = 0; v < n; ++v) if (stiff[z(v)] > 0) there.around(at(x, v), [&](int u) {
        // Only what it really went into: skin of another place that faces it and lies behind it.
        const Vec b = at(facing, v), apart = at(x, u) - at(x, v); const float behind = dot(apart, b);
        if (dot(at(facing, u), b) > -.15f || behind > .5f || norm(apart - b * behind) > 22 || norm(at(skin.rest, u) - at(skin.rest, v)) < 30) return;
        ++met; near[z(u)] = near[z(v)] = 1;
      });
      if (met) {
        // Skin right on a bone does not go down into it either, though it was not lifted.
        for (const int s : watch) if (const auto& h = hits[z(s)]; h.miss > -3) for (const int v : h.corner) stiff[z(v)] = std::max(stiff[z(v)], std::min(1.f, 1 + h.miss / 3));
        const std::vector<float> open(x.begin(), x.end());
        close_folds(skin, x, rays_ >= 20, near, stiff);
        const auto covered = [&](std::size_t s) { return over[s] >= 0 && norm(at(x, over[s]) - at(open, over[s])) > .5f; };
        // Bone has the last word: where the fold closed over it all the same, it lifts the skin once more.
        for (int v = 0; v < n; ++v) home[z(v)] = at(x, v);
        watch.clear();
        for (std::size_t s = 0; s < hits.size(); ++s) if (hits[s].miss <= .05f && covered(s)) watch.push_back(static_cast<int>(s));
        lift(6);
      }
    }
  }
  if (flow) flow->step(x);
  if (rays_ == 0) return;
  // 2. Muscle is soft. Where a fold holds the skin, the muscle under it is flattened along the skin.
  const Shell shell(x, skin.triangles);
  const auto normal = skin_normals(x, skin.triangles);
  each(static_cast<int>(shapes_.size()), [&](int m) {
    if (in_hollow(z(m))) return;
    auto& a = shapes_[z(m)];
    const int sections = static_cast<int>(a.sections.size());
    Vec low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
    std::vector<float> wide(z(sections));
    for (int i = 0; i < sections; ++i) {
      wide[z(i)] = *std::max_element(a.radius.begin() + i * rays_, a.radius.begin() + (i + 1) * rays_);
      const Vec c = a.sections[z(i)].centre; const float r = wide[z(i)] + 12;
      low = {std::min(low.x, c.x - r), std::min(low.y, c.y - r), std::min(low.z, c.z - r)};
      high = {std::max(high.x, c.x + r), std::max(high.y, c.y + r), std::max(high.z, c.z + r)};
    }
    const auto close = shell.close(low, high);
    if (close.empty()) return;
    bool touched = false;
    std::vector<char> lost(z(sections));
    std::vector<float> limit(z(rays_)); std::vector<int> facing(z(rays_));
    const auto over = [&](Vec p) {                                  // the nearest vertex of the skin
      float far = 1e18f; int best = skin.triangles[z(3 * close[0])];
      for (const int t : close) for (int k = 0; k < 3; ++k) { const int v = skin.triangles[z(3 * t + k)]; const Vec d = at(x, v) - p; if (const float q = dot(d, d); q < far) { far = q; best = v; } }
      return best;
    };
    const float corner = 1 + 4.f / static_cast<float>(rays_);
    for (int i = 0; i < sections; ++i) {
      auto& s = a.sections[z(i)];
      for (int attempt = 0; attempt < 4; ++attempt) {
        shell.look(close, s, wide[z(i)] + 12, limit, facing);
        if (shell.inside(s.centre)) break;
        lost[z(i)] = attempt == 3 || !Shell::enter(s, limit, facing);
        if (lost[z(i)]) break;
        touched = true;
      }
      if (lost[z(i)]) { touched = true; continue; }
      bool cut = false;
      for (int j = 0; j < rays_; ++j) {
        limit[z(j)] = facing[z(j)] < 0 ? .1f : std::max(.1f, std::min(limit[z(j)] - 1, .93f * limit[z(j)]));
        cut = cut || a.radius[z(i * rays_ + j)] > limit[z(j)];
      }
      if (!cut) continue;
      touched = true;
      for (int j = 0; j < 2 * rays_; ++j) limit[z((j + 1) % rays_)] = std::min(limit[z((j + 1) % rays_)], corner * limit[z(j % rays_)] + 1.5f);
      for (int j = 2 * rays_; j > 0; --j) limit[z((j - 1) % rays_)] = std::min(limit[z((j - 1) % rays_)], corner * limit[z(j % rays_)] + 1.5f);
      for (int j = 0; j < rays_; ++j) a.radius[z(i * rays_ + j)] = std::min(a.radius[z(i * rays_ + j)], limit[z(j)]);
    }
    // Where the layers are too thin for a path of its own the muscle is a flat band between its better parts.
    for (int i = 0; i < sections; ++i) {
      if (!lost[z(i)]) continue;
      int before = i, after = i;
      while (before >= 0 && lost[z(before)]) --before;
      while (after < sections && lost[z(after)]) ++after;
      auto& s = a.sections[z(i)];
      const Vec from = before >= 0 ? a.sections[z(before)].centre : a.sections[z(std::min(after, sections - 1))].centre, to = after < sections ? a.sections[z(after)].centre : from;
      s.centre = from + (to - from) * (static_cast<float>(i - before) / static_cast<float>(std::max(1, after - before)));
      shell.look(close, s, wide[z(i)] + 12, limit, facing);
      if (!shell.inside(s.centre)) {
        // Not even there: then right under the nearest skin.
        const int v = over(s.centre);
        s.centre = at(x, v) - at(normal, v) * 3;
        shell.look(close, s, wide[z(i)] + 12, limit, facing);
        if (!shell.inside(s.centre) && (before >= 0 || after < sections)) {
          s.centre = a.sections[z(before >= 0 ? before : after)].centre;   // squeezed shut: the muscle ends here for now
          std::fill(facing.begin(), facing.end(), -1);
        }
      }
      for (int j = 0; j < rays_; ++j) a.radius[z(i * rays_ + j)] = std::min(a.radius[z(i * rays_ + j)], facing[z(j)] > 0 ? std::max(.1f, .9f * limit[z(j)] - .5f) : .1f);
    }
    // The last word: every point of the surface is asked, also in a crease where a ray can miss the skin.
    // A crease may also cross the ray half way and leave its end inside, so the whole ray is asked.
    const auto hold_in = [&](const Section& s, int i) {
      bool any = false;
      for (int j = 0; j < rays_; ++j) {
        const float angle = 2 * std::numbers::pi_v<float> * static_cast<float>(j) / static_cast<float>(rays_);
        const Vec ray = s.side * std::cos(angle) + s.up * std::sin(angle);
        float& r = a.radius[z(i * rays_ + j)];
        const auto held = [&] { for (const float part : {1.f, .9f, .7f, .4f}) if (!shell.inside(s.centre + ray * (part * r))) return false; return true; };
        for (int turn = 0; turn < 7 && r > .1f && !held(); ++turn, any = true) r = std::max(.1f, turn < 6 ? .75f * r : .1f);
      }
      return any;
    };
    for (int i = 0; i < sections; ++i) {
      auto& s = a.sections[z(i)];
      const auto sound = [&] {                                       // not in a crack of the crease either
        const Vec c = s.centre, u = s.side * .6f, w = s.up * .6f;
        return shell.inside(c) && shell.inside(c + u) && shell.inside(c - u) && shell.inside(c + w) && shell.inside(c - w);
      };
      for (int far = 1; far < sections && !sound(); ++far) {
        if (i - far >= 0) s.centre = a.sections[z(i - far)].centre, touched = true;                      // already sound
        else if (i + far < sections) s.centre = a.sections[z(i + far)].centre, touched = true;
      }
      touched = hold_in(s, i) || touched;
    }
    // In a crease the way from one section to the next can still lead through the air: both go a little across, to where its
    // middle is under the skin.
    for (int turn = 0; turn < 3; ++turn)
      for (int i = 0; i + 1 < sections; ++i) {
        auto &s = a.sections[z(i)], &o = a.sections[z(i + 1)];
        const Vec way = o.centre - s.centre;
        if (norm(way) < 1) continue;
        const auto sunk = [&](Vec shift) { for (const float t : {.25f, .5f, .75f}) if (!shell.inside(s.centre + way * t + shift)) return false; return true; };
        if (sunk({})) continue;
        const Vec along = unit(way), side = unit(std::abs(along.x) < .8f ? cross(along, {1, 0, 0}) : cross(along, {0, 1, 0})), up = cross(along, side);
        bool found = false;
        for (float d = 1; d <= 16 && !found; d += 1)
          for (int k = 0; k < 16 && !found; ++k) {
            const float t = std::numbers::pi_v<float> * static_cast<float>(k) / 8;
            const Vec shift = (side * std::cos(t) + up * std::sin(t)) * d;
            if (!sunk(shift) || !shell.inside(s.centre + shift) || !shell.inside(o.centre + shift)) continue;
            s.centre = s.centre + shift; o.centre = o.centre + shift; found = touched = true;
          }
      }
    if (!touched) return;
    // Where the skin holds it down in two places the flesh between them does not stand up as a ridge.
    for (int turn = 0; turn < 3; ++turn)
      for (int i = 1; i + 1 < sections; ++i)
        for (int j = 0; j < rays_; ++j) {
          float& r = a.radius[z(i * rays_ + j)];
          r = std::min(r, 1 + 1.15f * .5f * (a.radius[z((i - 1) * rays_ + j)] + a.radius[z((i + 1) * rays_ + j)]));
        }
    for (int i = 0; i < sections; ++i) hold_in(a.sections[z(i)], i);
    // Every point may lie inside and a face between two of them still cross a crease: there both sections give way.
    const auto point = [&](int i, int j) {
      const auto& s = a.sections[z(i)];
      const float angle = 2 * std::numbers::pi_v<float> * static_cast<float>(j) / static_cast<float>(rays_);
      return s.centre + (s.side * std::cos(angle) + s.up * std::sin(angle)) * a.radius[z(i * rays_ + j)];
    };
    for (int turn = 0; turn < 8; ++turn) {
      bool any = false;
      for (int i = 0; i + 1 < sections; ++i)
        for (int j = 0; j < rays_; ++j) {
          const int k = (j + 1) % rays_;
          float *r[] = {&a.radius[z(i * rays_ + j)], &a.radius[z((i + 1) * rays_ + j)], &a.radius[z((i + 1) * rays_ + k)]};
          if (*r[0] <= .1f && *r[1] <= .1f && *r[2] <= .1f) continue;
          const Vec p = point(i, j), q = point(i + 1, j), o = point(i + 1, k);
          bool in = true;
          for (const float t : {.25f, .5f, .75f}) in = in && shell.inside(p + (q - p) * t);
          if (in && shell.inside(p + (o - p) * .5f)) continue;
          for (float* v : r) *v = std::max(.1f, turn < 7 ? .7f * *v : .1f);
          any = true;
        }
      if (!any) break;
    }
    float previous = 0; a.volume = 0;
    for (int i = 0; i < sections; ++i) {
      float now = 0;
      for (int j = 0; j < rays_; ++j) now += a.radius[z(i * rays_ + j)] * a.radius[z(i * rays_ + (j + 1) % rays_)];
      now *= .5f * std::sin(2 * std::numbers::pi_v<float> / static_cast<float>(rays_));
      if (i) a.volume += .5f * (now + previous) * norm(a.sections[z(i)].centre - a.sections[z(i - 1)].centre);
      previous = now;
    }
  });
}

float Solver::fat_share(const Skin& skin, const Genes& genes) const {
  double body = 0, under = 0, before = 0;
  std::vector<float> area(skin.hold.size());
  for (std::size_t t = 0; t + 2 < skin.triangles.size(); t += 3) {
    const Vec a = at(skin.rest, skin.triangles[t]), b = at(skin.rest, skin.triangles[t + 1]), c = at(skin.rest, skin.triangles[t + 2]), n = cross(b - a, c - a);
    body += static_cast<double>(dot(a, cross(b, c))) / 6;
    for (std::size_t k = 0; k < 3; ++k) area[z(skin.triangles[t + k])] += norm(n) / 6;
  }
  for (int v = 0; v < static_cast<int>(area.size()); ++v) {
    // The inner side of a curved layer is smaller than the outer one: about a tenth here.
    const float held = skin.hold[z(v)], rest = std::lerp(6.f, std::min(skin.fat[z(v)], 45.f), held);
    const auto thick = [&](float fat) { return static_cast<double>(.9f * area[z(v)] * (fat_layer(skin, v, rest, fat) - std::min(rest, kDermis)) + .35f * area[z(v)] * skin.depth[z(v)] * std::pow(std::max(fat, .02f), .7f)); };
    before += thick(1); under += thick(genes.fat);
  }
  double meat = 0;
  for (const auto& r : rest_) meat += static_cast<double>(r.volume);
  // A tenth of the fat lies deep, around the organs and between muscles; 3% of the lean mass is fat that no one can lose.
  const double lean = (body - 1.1 * before + (static_cast<double>(genes.muscle) - 1) * meat) * 1.1, fat = 1.1 * under * .9;
  return static_cast<float>((fat + .03 * lean) / (fat + lean));
}

float Solver::fat_for(const Skin& skin, float share, Genes genes) const {
  float low = .02f, high = 6;
  for (int k = 0; k < 24; ++k) { genes.fat = std::sqrt(low * high); (fat_share(skin, genes) < share ? low : high) = genes.fat; }
  return std::sqrt(low * high);
}

std::vector<Solver::Slide> Solver::slides() const {
  std::vector<Slide> out;
  for (const auto& t : touches_) {
    const auto &a = shapes_[z(t.a)], &b = shapes_[z(t.b)];
    const int na = static_cast<int>(a.sections.size()) - 1, nb = static_cast<int>(b.sections.size()) - 1;
    const Vec p = a.sections[z(static_cast<int>(std::lround(t.s * static_cast<float>(na))))].centre;
    int k = 0;
    const int first = std::max(0, static_cast<int>((t.u - .25f) * static_cast<float>(nb))), final = std::min(nb, static_cast<int>((t.u + .25f) * static_cast<float>(nb)) + 1);
    k = first;
    for (int i = first; i <= final; ++i) if (norm(b.sections[z(i)].centre - p) < norm(b.sections[z(k)].centre - p)) k = i;
    const float along = dot(p - b.sections[z(k)].centre, b.sections[z(k)].along);
    // From the place on b that lay here at rest to the place that lies here now.
    const float then = t.u * static_cast<float>(nb); float way = along;
    const auto run = [&](float s) { float sum = 0; const int whole = std::clamp(static_cast<int>(s), 0, nb - 1); for (int i = 0; i < whole; ++i) sum += norm(b.sections[z(i + 1)].centre - b.sections[z(i)].centre); return sum + (s - static_cast<float>(whole)) * norm(b.sections[z(whole + 1)].centre - b.sections[z(whole)].centre); };
    way += run(static_cast<float>(k)) - run(then);
    if (out.empty() || out.back().a != t.a || out.back().b != t.b) out.push_back({t.a, t.b, 0});
    if (std::abs(way) > std::abs(out.back().mm)) out.back().mm = way;
  }
  return out;
}
}  // namespace rengine::lsg::living
