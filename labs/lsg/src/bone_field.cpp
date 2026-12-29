#include "rengine/lsg/living_body.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace rengine::lsg::living {
namespace {
// Weights of the four cubic B-splines at a fraction of a cell, and their slopes.
void weights(float t, float (&w)[4], float (&s)[4]) {
  const float u = 1 - t, t2 = t * t, u2 = u * u;
  w[0] = u * u2 / 6; w[3] = t * t2 / 6;
  w[1] = 2.f / 3 - t2 + t * t2 / 2; w[2] = 2.f / 3 - u2 + u * u2 / 2;
  s[0] = -u2 / 2; s[3] = t2 / 2; s[1] = -2 * t + 1.5f * t2; s[2] = 2 * u - 1.5f * u2;
}
float dot3(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

struct Reader {
  std::span<const std::uint8_t> data;
  std::size_t at{};
  std::uint64_t whole(int bytes) {
    if (data.size() - at < static_cast<std::size_t>(bytes)) throw std::invalid_argument("bones: the file is cut short");
    std::uint64_t v = 0;
    for (int i = 0; i < bytes; ++i) v |= static_cast<std::uint64_t>(data[at++]) << (8 * i);
    return v;
  }
  float real() {
    const float v = std::bit_cast<float>(static_cast<std::uint32_t>(whole(4)));
    if (!std::isfinite(v)) throw std::invalid_argument("bones: not a number");
    return v;
  }
  std::string text() {
    std::string s;
    for (int i = 0; i < 8; ++i) if (const auto c = static_cast<char>(whole(1)); c) s += c;
    return s;
  }
};
std::uint32_t crc32(std::span<const std::uint8_t> data) {
  std::uint32_t c = ~0u;
  for (const auto b : data) { c ^= b; for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (c & 1 ? 0xEDB88320u : 0u); }
  return ~c;
}
}  // namespace

float Bone::distance(Vec p, Vec* outward) const noexcept {
  const Vec v{p.x - middle.x, p.y - middle.y, p.z - middle.z};
  const float raw[3]{(dot3(v, axes[0]) - corner.x) / cell, (dot3(v, axes[1]) - corner.y) / cell, (dot3(v, axes[2]) - corner.z) / cell};
  int k[3]; float w[3][4], s[3][4], beyond[3];
  for (int a = 0; a < 3; ++a) {
    const float x = std::clamp(raw[a], 1.f, static_cast<float>(size[static_cast<std::size_t>(a)]) - 2.001f);
    beyond[a] = (raw[a] - x) * cell;
    k[a] = static_cast<int>(x);
    weights(x - static_cast<float>(k[a]), w[a], s[a]);
  }
  float g = 0, dx = 0, dy = 0, dz = 0;
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) {
      const std::int8_t* n = numbers.data() + ((k[0] - 1 + i) * size[1] + k[1] - 1 + j) * size[2] + k[2] - 1;
      const float n0 = n[0], n1 = n[1], n2 = n[2], n3 = n[3];
      const float line = n0 * w[2][0] + n1 * w[2][1] + n2 * w[2][2] + n3 * w[2][3];
      g += w[0][i] * w[1][j] * line;
      if (!outward) continue;
      dx += s[0][i] * w[1][j] * line; dy += w[0][i] * s[1][j] * line;
      dz += w[0][i] * w[1][j] * (n0 * s[2][0] + n1 * s[2][1] + n2 * s[2][2] + n3 * s[2][3]);
    }
  g = std::clamp(g * step / band, -.985f, .985f);
  const float away = std::sqrt(beyond[0] * beyond[0] + beyond[1] * beyond[1] + beyond[2] * beyond[2]);
  if (outward) {
    float d[3]{dx, dy, dz};
    if (away > 0) for (int a = 0; a < 3; ++a) d[a] = beyond[a];
    const float n = 1 / std::max(1e-9f, std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
    *outward = {(axes[0].x * d[0] + axes[1].x * d[1] + axes[2].x * d[2]) * n, (axes[0].y * d[0] + axes[1].y * d[1] + axes[2].y * d[2]) * n,
                (axes[0].z * d[0] + axes[1].z * d[1] + axes[2].z * d[2]) * n};
  }
  return band * g / std::sqrt(1 - g * g) + away;
}

float bone_volume(const Bone& b) noexcept {
  // Each half-cell counts by how much of it lies inside.
  const float h = .5f * b.cell;
  double sum = 0;
  const auto at = [&](Vec q) {
    return Vec{b.middle.x + b.axes[0].x * q.x + b.axes[1].x * q.y + b.axes[2].x * q.z, b.middle.y + b.axes[0].y * q.x + b.axes[1].y * q.y + b.axes[2].y * q.z,
               b.middle.z + b.axes[0].z * q.x + b.axes[1].z * q.y + b.axes[2].z * q.z};
  };
  for (int i = 2; i < 2 * b.size[0] - 4; ++i)
    for (int j = 2; j < 2 * b.size[1] - 4; ++j)
      for (int k = 2; k < 2 * b.size[2] - 4; ++k)
        sum += std::clamp(.5f - b.distance(at({b.corner.x + h * static_cast<float>(i), b.corner.y + h * static_cast<float>(j), b.corner.z + h * static_cast<float>(k)})) / h, 0.f, 1.f);
  return static_cast<float>(sum * h * h * h);
}

std::vector<Bone> read_bones(std::span<const std::uint8_t> file) {
  if (file.size() < 12 || std::memcmp(file.data(), "LSB1", 4) != 0) throw std::invalid_argument("bones: not a bone file");
  Reader end{file.last(4)};
  file = file.first(file.size() - 4);
  if (crc32(file) != end.whole(4)) throw std::invalid_argument("bones: the file is damaged");
  Reader in{file, 4};
  const auto count = in.whole(4);
  if (count > 4096) throw std::invalid_argument("bones: too many");
  std::vector<Bone> out;
  for (std::uint64_t n = 0; n < count; ++n) {
    auto& b = out.emplace_back();
    b.name = in.text(); in.text();                                   // the segment of the scan: the role says more
    b.role = role_of(b.name);
    const auto vec = [&] { Vec v; v.x = in.real(); v.y = in.real(); v.z = in.real(); return v; };
    b.middle = vec();
    for (auto& a : b.axes) a = vec();
    b.corner = vec();
    b.cell = in.real(); b.band = in.real(); b.step = in.real(); b.scanned_volume = in.real();
    for (auto& s : b.size) s = static_cast<int>(in.whole(2));
    in.whole(2);
    if (!(b.cell > 0 && b.band > 0 && b.step > 0) || std::ranges::any_of(b.size, [](int s) { return s < 5 || s > 512; }))
      throw std::invalid_argument("bones: wrong size of " + b.name);
    const auto total = static_cast<std::size_t>(b.size[0]) * static_cast<std::size_t>(b.size[1]) * static_cast<std::size_t>(b.size[2]);
    if (file.size() - in.at < total) throw std::invalid_argument("bones: the file is cut short");
    b.numbers.resize(total);
    std::memcpy(b.numbers.data(), file.data() + in.at, total);
    in.at += total;
  }
  if (in.at != file.size()) throw std::invalid_argument("bones: extra bytes");
  return out;
}
}  // namespace rengine::lsg::living
