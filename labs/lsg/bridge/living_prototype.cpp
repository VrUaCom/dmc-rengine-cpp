#include "living_prototype.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numeric>

namespace rengine::lsg::living {
namespace {
namespace viz = dmc::rengine::modviz;
constexpr int kSpineFirst = 11, kSpineLinks = 25, kHands = kSpineFirst + kSpineLinks, kToes = kHands + 32;
std::size_t z(int i) { return static_cast<std::size_t>(i); }

int above(int joint) {                                               // the parent in the rig
  if (joint == 0) return -1;
  if (joint < kSpineFirst) { const int own = (joint - 1) % 5, side = joint - own; return own == 0 ? 0 : own == 3 ? kSpineFirst + 12 : side + own - 1; }
  if (joint < kHands) return joint == kSpineFirst ? 0 : joint - 1;
  if (joint < kToes) { const int own = (joint - kHands) % 16, hand = joint - own; return own == 0 ? (joint == kHands ? 5 : 10) : own % 3 == 1 ? hand : joint - 1; }
  return joint == kToes ? 3 : 8;
}
bool kept(int joint) { return joint < kSpineFirst || joint >= kHands || (joint - kSpineFirst) % 2 == 0; }   // chest (12) and head (24) stay
int keeper(int joint) { while (!kept(joint)) joint = above(joint); return joint; }

std::string called(int joint) {
  static constexpr std::array<const char*, 5> limb{"thigh", "shin", "foot", "upper-arm", "forearm"};
  static constexpr std::array<const char*, 5> finger{"thumb", "index", "middle", "ring", "little"};
  if (joint == 0) return "pelvis";
  if (joint < kSpineFirst) return std::string(joint < 6 ? "l-" : "r-") + limb[z((joint - 1) % 5)];
  if (joint < kHands) return joint == kSpineFirst + 12 ? "chest" : joint == kHands - 1 ? "head" : "spine-" + std::to_string(joint - kSpineFirst);
  if (joint >= kToes) return joint == kToes ? "l-toes" : "r-toes";
  const int own = (joint - kHands) % 16;
  const std::string side = joint < kHands + 16 ? "l-" : "r-";
  return own == 0 ? side + "hand" : side + finger[z((own - 1) / 3)] + "-" + std::to_string((own - 1) % 3 + 1);
}

// Shares of at most four joints as three fifths of a byte: what is left over goes to those that lost most.
viz::PrototypeVertexSkin quantized(std::map<int, float> shares) {
  std::vector<std::pair<float, int>> best;
  for (const auto& [node, share] : shares) if (share > 0) best.emplace_back(share, node);
  std::ranges::sort(best, [](const auto& a, const auto& b) { return a.first > b.first || (a.first == b.first && a.second < b.second); });
  if (best.size() > 3) best.resize(3);
  const float sum = std::accumulate(best.begin(), best.end(), 0.f, [](float s, const auto& b) { return s + b.first; });
  viz::PrototypeVertexSkin out{};
  std::array<float, 3> lost{-1, -1, -1};
  int left = 31;
  for (std::size_t i = 0; i < best.size(); ++i) {
    const float want = 31 * best[i].first / sum;
    const int whole = static_cast<int>(want);
    out[i] = {static_cast<std::uint8_t>(best[i].second), static_cast<std::uint8_t>(whole)}; lost[i] = want - static_cast<float>(whole); left -= whole;
  }
  for (; left > 0; --left) { const auto i = static_cast<std::size_t>(std::ranges::max_element(lost) - lost.begin()); ++out[i].quantized_weight; lost[i] -= 1; }
  for (auto& one : out) if (one.quantized_weight == 0) one = {};
  return out;
}
}  // namespace

viz::CharacterPrototype bake(Living& body, const Stock& stock, std::string name, Bake how) {
  viz::CharacterPrototype out;
  out.name = std::move(name);
  const Scan& scan = stock.scan();
  const Frame still = body.frame();
  const auto points = how.fine ? still.skin.size() / 3 : z(stock.finer().base);
  const std::span<const int> faces = how.fine ? still.triangles : stock.faces();
  out.positions.assign(still.skin.begin(), still.skin.begin() + static_cast<std::ptrdiff_t>(3 * points));
  out.triangles.assign(faces.begin(), faces.end());
  out.normals = skin_normals(out.positions, faces);
  for (std::size_t i = 0; i < out.normals.size(); i += 3) {
    const float l = std::hypot(out.normals[i], out.normals[i + 1], out.normals[i + 2]);
    if (l > 1e-6f) for (std::size_t k = 0; k < 3; ++k) out.normals[i + k] /= l;
    else { out.normals[i] = out.normals[i + 2] = 0; out.normals[i + 1] = 1; }
  }

  // Parents before children, so the arms wait for the chest and the toes for the feet.
  std::array<int, kRigJoints> node; node.fill(-1);
  while (true) {
    bool more = false;
    for (int j = 0; j < kRigJoints; ++j) {
      if (!kept(j) || node[z(j)] >= 0) continue;
      const int parent = j == 0 ? -1 : keeper(above(j));
      if (parent >= 0 && node[z(parent)] < 0) { more = true; continue; }
      node[z(j)] = static_cast<int>(out.nodes.size());
      out.nodes.push_back({parent < 0 ? -1 : node[z(parent)], {}, called(j)});
    }
    if (!more) break;
  }

  // A joint lies in the middle of the ring of skin that both of its bones share. The large ones are known better.
  std::vector<std::array<double, 4>> ring(out.nodes.size());
  for (std::size_t v = 0; v < points; ++v) {
    std::map<int, float> shares;
    for (std::size_t k = 0; k < 4; ++k) if (scan.weight[4 * v + k] > 0) shares[node[z(keeper(scan.index[4 * v + k]))]] += scan.weight[4 * v + k];
    for (const auto& [own, share] : shares) if (const int parent = out.nodes[z(own)].parent; parent >= 0) if (const auto other = shares.find(parent); other != shares.end()) {
      const double w = static_cast<double>(share) * static_cast<double>(other->second);
      for (std::size_t k = 0; k < 3; ++k) ring[z(own)][k] += w * static_cast<double>(out.positions[3 * v + k]);
      ring[z(own)][3] += w;
    }
    out.skin.push_back(quantized(std::move(shares)));
  }
  const auto place = [&](int joint, Vec p) { out.nodes[z(node[z(joint)])].rest = {p.x, p.y, p.z}; };
  for (std::size_t i = 0; i < out.nodes.size(); ++i) {
    const auto parent = out.nodes[i].parent;
    if (ring[i][3] > 0) for (std::size_t k = 0; k < 3; ++k) out.nodes[i].rest[k] = static_cast<float>(ring[i][k] / ring[i][3]);
    else if (parent >= 0) out.nodes[i].rest = out.nodes[z(parent)].rest;
  }
  const Places& at = body.body().at;
  for (const int side : {0, 5}) {
    const auto turned = [&](Vec p) { return side ? Vec{-p.x, p.y, p.z} : p; };
    place(1 + side, turned(at.hip)); place(2 + side, turned(at.knee)); place(4 + side, turned(at.shoulder)); place(5 + side, turned(at.elbow));
  }
  place(0, {0, at.hip.y, at.hip.z});
  std::array<int, kSpineLinks> bone; bone.fill(-1);                  // the spine turns in its vertebrae and not in the skin
  const auto& bones = body.body().bones;
  for (std::size_t b = 0; b < bones.size(); ++b)
    if (bones[b].role.part == Part::vertebra && bones[b].joint >= kSpineFirst && bones[b].joint < kHands) bone[z(bones[b].joint - kSpineFirst)] = static_cast<int>(b);
  for (int i = 0; i < kSpineLinks; ++i) if (kept(kSpineFirst + i) && bone[z(i)] >= 0) place(kSpineFirst + i, bones[z(bone[z(i)])].middle);
  if (const int atlas = bone[z(kSpineLinks - 2)]; atlas >= 0) { const Vec m = bones[z(atlas)].middle; place(kHands - 1, {m.x, m.y + 8, m.z}); }   // the head nods on the first vertebra
  return out;
}
}  // namespace rengine::lsg::living
