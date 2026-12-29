#include "rengine/lsg/living.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <utility>
#include <string>

namespace rengine::lsg::living {
namespace {
[[noreturn]] void refuse(const std::string& why) { throw std::invalid_argument("scan: " + why); }

template <class T> std::vector<T> numbers(std::string_view json, std::string_view key) {
  const std::string name = '"' + std::string(key) + '"';
  std::size_t at = json.find(name);
  const auto blank = [&] { while (at < json.size() && std::string_view(" \t\r\n").contains(json[at])) ++at; };
  const auto take = [&](char c) { blank(); if (at >= json.size() || json[at] != c) return false; ++at; return true; };
  if (at == std::string_view::npos) refuse("no " + name);
  at += name.size();
  std::vector<T> out;
  if (!take(':') || !take('[')) refuse(name + " is not a list");
  if (take(']')) return out;
  do {
    blank();
    const std::size_t from = at;
    while (at < json.size() && std::string_view("+-.eE0123456789").contains(json[at])) ++at;
    const std::string word(json.substr(from, at - from));
    char* end = nullptr;
    const double value = std::strtod(word.c_str(), &end);
    if (word.empty() || *end || !(std::abs(value) < 1e9)) refuse(name + " has something that is not a number");
    out.push_back(static_cast<T>(value));
  } while (take(','));
  if (!take(']')) refuse(name + " does not end");
  return out;
}
void check(const Scan& scan) {
  const std::size_t n = scan.skin.size() / 3;
  if (n == 0 || scan.skin.size() % 3 || scan.triangles.empty() || scan.triangles.size() % 3) refuse("no skin");
  for (const int v : scan.triangles) if (v < 0 || static_cast<std::size_t>(v) >= n) refuse("a triangle without a vertex");
  if (scan.index.size() != 4 * n || scan.weight.size() != 4 * n) refuse("the weights are of another skin");
  for (const auto j : scan.index) if (j >= kRigJoints) refuse("a weight without a joint");
  for (std::size_t v = 0; v < n; ++v) {
    float sum = 0;
    for (std::size_t k = 4 * v; k < 4 * v + 4; ++k) { if (!(scan.weight[k] >= 0)) refuse("a weight below nothing"); sum += scan.weight[k]; }
    if (std::abs(sum - 1) > .02f) refuse("a vertex that does not hang on its joints");
  }
  if (!(scan.fat > 0)) refuse("no fat");
}
bool finite(const Pose& p) {
  float sum = p.move.x + p.move.y + p.move.z;
  for (const Vec r : p.row) sum += r.x + r.y + r.z;
  return std::isfinite(sum);
}
}  // namespace

Scan read_scan(std::string_view body, std::span<const std::uint8_t> bones, std::span<const std::uint8_t> weights) {
  Scan out{read_bones(bones), numbers<float>(body, "v"), numbers<int>(body, "tri"), {}, {}};
  const std::size_t n = out.skin.size() / 3;
  if (weights.size() != 4 + 8 * n) refuse("the weights are of another skin");
  out.index.assign(weights.begin() + 4, weights.begin() + 4 + static_cast<std::ptrdiff_t>(4 * n));
  for (const auto share : weights.subspan(4 + 4 * n)) out.weight.push_back(static_cast<float>(share) / 255);
  check(out);
  return out;
}

Stock::Stock(Scan scan, const dna::Species& species) : scan_(std::move(scan)), species_(&species) {
  check(scan_);
  usual_ = whole_body(scan_.bones);
  finer_ = refine(scan_.skin, scan_.triangles, usual_.fine);
  auto normals = skin_normals(scan_.skin, scan_.triangles);
  finer_.apply(scan_.skin, normals);
  faces_ = std::exchange(scan_.triangles, finer_.triangles);
  // A new point hangs on the joints of both ends of its edge, on the four that matter most.
  for (const auto& [a, b] : finer_.parents) {
    std::vector<std::pair<float, std::uint8_t>> hangs;
    for (const int from : {a, b}) for (std::size_t k = 4 * static_cast<std::size_t>(from), end = k + 4; k < end; ++k) {
      const auto same = std::ranges::find(hangs, scan_.index[k], &std::pair<float, std::uint8_t>::second);
      if (same != hangs.end()) same->first += scan_.weight[k]; else hangs.emplace_back(scan_.weight[k], scan_.index[k]);
    }
    std::ranges::stable_sort(hangs, std::greater{}, &std::pair<float, std::uint8_t>::first);
    hangs.resize(4);
    const float sum = hangs[0].first + hangs[1].first + hangs[2].first + hangs[3].first;
    for (const auto& [share, joint] : hangs) { scan_.index.push_back(joint); scan_.weight.push_back(share / sum); }
  }
}
Stock::Stock(const Stock& from, const Mould& mould, std::string_view body, float fat) : species_(from.species_), mark_(mould.mark()) {
  if (from.mark_) throw std::invalid_argument("stock: a mould is made for the scan itself");
  scan_ = {{}, numbers<float>(body, "v"), from.scan_.triangles, from.scan_.index, from.scan_.weight, fat};
  if (scan_.skin.size() != 3 * static_cast<std::size_t>(from.finer_.base)) refuse("the two bodies have other skins");
  finer_ = from.finer_; faces_ = from.faces_;
  auto normals = skin_normals(scan_.skin, faces_);
  finer_.apply(scan_.skin, normals);
  for (std::size_t i = 2; i < scan_.skin.size(); i += 3) scan_.skin[i] += mould.away();
  check(scan_);
  usual_ = moulded(from.usual_, mould, from.scan_.skin, scan_.skin);
}

int dress(Solver& solver, const Skin& link, std::span<const Pose> poses, std::vector<float>& x, const Dress& how) {
  if (how.level == Level::skinning) return 0;
  const bool moving = how.dt > 0;
  if (moving && how.flow) how.flow->start(x, how.dt);
  solver.span(link, x, poses);                                       // the fascia of the thigh bridges the bent hip
  solver.make_room(link, x, how.genes);                              // larger muscles need a larger room
  solver.fold(link, x, how.level);                                   // the two walls of a fold meet halfway
  solver.solve(poses, how.level, how.genes, how.tension, how.solids, {.path = true});
  solver.string(link, x, poses);                                     // tendons beside a bent joint lift the skin
  if (!how.skin) { solver.solve(poses, how.level, how.genes, how.tension, how.solids, {&link, x}); return 0; }
  const auto normals = skin_normals(x, link.triangles);
  solver.solve(poses, how.level, how.genes, how.tension, how.solids, {&link, x});   // muscles find their place inside
  solver.cover(link, x, normals, how.genes);                         // fat and skin lie on them
  solver.tighten(link, x, how.genes);                                // the skin is drawn, and slides
  solver.string(link, x, poses);                                     // what was drawn in between is lifted again
  if (moving && how.inertia) {
    const auto before = x;
    how.inertia->step(solver, link, x, how.dt, how.genes);           // what is soft comes later
    if (how.flow) how.flow->ride(before, x);
  }
  const int touched = solver.contact(link, x);                       // folds and seats
  const auto rested = how.solids.empty() ? std::vector<float>{} : x;
  solver.span(link, x, poses);
  solver.string(link, x, poses);                                     // the tendons carry the drawn sheet as well
  for (std::size_t v = 0; v + 2 < rested.size(); v += 3)             // what lies on a seat stays there
    for (const auto& s : how.solids) if (std::abs(s.distance({rested[v], rested[v + 1], rested[v + 2]})) < .5f) std::copy_n(rested.begin() + static_cast<std::ptrdiff_t>(v), 3, x.begin() + static_cast<std::ptrdiff_t>(v));
  solver.enclose(link, x, moving ? how.flow : nullptr);              // the last word: nothing leaves the skin
  return touched;
}

struct Living::Self {
  // All that has to be made again when a gene of the cost `pack` changes.
  struct Grown {
    std::optional<Figure> figure;                                    // nothing for a body with the usual bones and forms
    Solver solver;
    std::vector<float> rest;
    JointSkin joints;
    Skin link;
  };
  std::shared_ptr<const Stock> stock;
  dna::Genome genome;
  dna::Expressed expressed;
  std::unique_ptr<Grown> grown;
  Solver::Each each;
  std::optional<Breath> breath;
  std::vector<Vec> reach;
  std::vector<Pose> poses;
  std::vector<float> skin, tension;
  Flow flow;
  Inertia inertia;

  static bool packs(const dna::Locus& l) { return dna::find(l.gene)->cost == dna::Cost::pack; }
  static std::unique_ptr<Grown> make(const Stock& stock, const dna::Genome& genome, const living::Limbs& limbs, const Solver::Each& each, std::span<const Packed> packed = {}) {
    const Scan& scan = stock.scan();
    std::optional<Figure> figure;
    if (std::ranges::any_of(genome.loci(), packs)) figure.emplace(stock.usual(), limbs);
    auto rest = figure ? figure->skin(scan.skin, scan.index, scan.weight) : scan.skin;
    Solver solver(figure ? figure->body() : stock.usual());
    solver.run_on(each);
    if (packed.empty()) solver.pack(std::vector<Pose>(kBodyJoints), rest, scan.triangles, scan.fat);
    else solver.unpack(packed, std::vector<Pose>(kBodyJoints), rest, scan.triangles, scan.fat);
    auto link = solver.bind(rest, scan.triangles);
    auto joints = whole_body_skin(rest, scan.triangles, scan.index, scan.weight, figure ? figure->places() : stock.usual().at, scan.skin, stock.usual().at);
    whole_body_flesh(joints, solver.body());
    return std::make_unique<Grown>(std::move(figure), std::move(solver), std::move(rest), std::move(joints), std::move(link));
  }
  void forget() noexcept { flow = {}; inertia.reset(); }
};

Living::Living(std::unique_ptr<Self> self) : self_(std::move(self)) {}
Living::Living(Living&&) noexcept = default;
Living& Living::operator=(Living&&) noexcept = default;
Living::~Living() = default;

namespace {
// "LSP1", the strand and its length, the number of muscles; for each: guides, length and radii in steps of 2 um, where every
// radius is written as its way from the one a section before. At the end a sum over all bytes.
struct Writer {
  std::vector<std::uint8_t> out;
  void whole(std::uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(v >> (8 * i))); }
  void real(float v) { whole(std::bit_cast<std::uint32_t>(v)); }
  void small(std::int32_t v) { for (auto n = static_cast<std::uint32_t>(v) << 1 ^ static_cast<std::uint32_t>(v >> 31);; n >>= 7) { out.push_back(static_cast<std::uint8_t>(n > 127 ? n | 128 : n)); if (n < 128) return; } }
};
struct Reader {
  std::span<const std::uint8_t> in;
  std::uint8_t one() { if (in.empty()) refuse("the saved body is cut short"); const auto b = in.front(); in = in.subspan(1); return b; }
  std::uint32_t whole() { std::uint32_t v = 0; for (int i = 0; i < 4; ++i) v |= static_cast<std::uint32_t>(one()) << (8 * i); return v; }
  float real() { const float v = std::bit_cast<float>(whole()); if (!(std::abs(v) < 1e5f)) refuse("the saved body has something that is not a number"); return v; }
  std::int32_t small() { std::uint32_t n = 0; for (int shift = 0; shift < 32; shift += 7) { const auto b = one(); n |= static_cast<std::uint32_t>(b & 127) << shift; if (b < 128) break; } return static_cast<std::int32_t>(n >> 1 ^ (~(n & 1) + 1)); }
};
std::uint32_t sum_of(std::span<const std::uint8_t> bytes, std::uint32_t mark) { std::uint32_t h = 2166136261u ^ mark; for (const auto b : bytes) h = (h ^ b) * 16777619u; return h; }
constexpr std::size_t kAround = 24, kRadii = 24 * kAround;           // see Packed
}  // namespace

std::vector<std::uint8_t> Living::save() const {
  Writer w{{'L', 'S', 'P', '1'}};
  const auto strand = self_->genome.strand();
  w.whole(static_cast<std::uint32_t>(strand.size()));
  w.out.insert(w.out.end(), strand.begin(), strand.end());
  const auto packed = self_->grown->solver.packed();
  w.whole(static_cast<std::uint32_t>(packed.size()));
  for (const auto& m : packed) {
    w.whole(static_cast<std::uint32_t>(m.path.size()));
    for (const Vec p : m.path) { w.real(p.x); w.real(p.y); w.real(p.z); }
    w.real(m.length);
    std::array<std::int32_t, kAround> last{};
    for (std::size_t i = 0; i < m.radius.size(); ++i) {
      const auto now = static_cast<std::int32_t>(std::lround(m.radius[i] / Packed::kStep));
      w.small(now - last[i % kAround]);
      last[i % kAround] = now;
    }
  }
  w.whole(sum_of(w.out, self_->stock->mark()));
  return std::move(w.out);
}

Living wake(std::shared_ptr<const Stock> stock, std::span<const std::uint8_t> saved, Solver::Each each) {
  if (!stock) throw std::invalid_argument("wake: no stock");
  if (saved.size() < 16 || saved[0] != 'L' || saved[1] != 'S' || saved[2] != 'P' || saved[3] != '1') refuse("not a saved body");
  if (Reader{saved.last(4)}.whole() != sum_of(saved.first(saved.size() - 4), stock->mark())) refuse("the saved body is damaged, or of another stock");
  Reader in{saved.subspan(4, saved.size() - 8)};
  const std::size_t letters = in.whole();
  if (letters > in.in.size()) refuse("the saved body is cut short");
  std::string strand;
  for (std::size_t i = 0; i < letters; ++i) strand += static_cast<char>(in.one());
  auto reading = dna::Genome::read(strand);
  if (!reading.genome || reading.genome->species().id != stock->species().id) refuse("the saved body is of another species");
  auto expressed = dna::express(*reading.genome, stock->usual());
  if (in.whole() != stock->usual().muscles.size()) refuse("the saved body has other muscles");
  std::vector<Packed> packed;
  for (const auto& muscle : stock->usual().muscles) {
    auto& m = packed.emplace_back();
    if (in.whole() != muscle.path.size()) refuse("the saved body has another " + muscle.name);
    for (std::size_t k = 0; k < muscle.path.size(); ++k) { Vec p; p.x = in.real(); p.y = in.real(); p.z = in.real(); m.path.push_back(p); }
    m.length = in.real();
    std::array<std::int32_t, kAround> last{};
    for (std::size_t i = 0; i < kRadii; ++i) m.radius.push_back(static_cast<float>(last[i % kAround] += in.small()) * Packed::kStep);
  }
  if (!in.in.empty()) refuse("the saved body has extra bytes");
  auto grown = Living::Self::make(*stock, *reading.genome, expressed.limbs, each, packed);
  Breath breath(grown->solver.body(), expressed.breath);
  auto reach = breath.reach(grown->rest, stock->scan().index, stock->scan().weight);
  return Living(std::unique_ptr<Living::Self>(new Living::Self{std::move(stock), std::move(*reading.genome), std::move(expressed), std::move(grown), std::move(each), std::move(breath), std::move(reach), {}, {}, {}, {}, {}}));
}

Living grow(std::shared_ptr<const Stock> stock, const dna::Genome& genome, Solver::Each each) {
  if (!stock) throw std::invalid_argument("grow: no stock");
  if (genome.species().id != stock->species().id) throw std::invalid_argument("grow: the genome is of another species");
  auto expressed = dna::express(genome, stock->usual());
  auto grown = Living::Self::make(*stock, genome, expressed.limbs, each);
  Breath breath(grown->solver.body(), expressed.breath);
  auto reach = breath.reach(grown->rest, stock->scan().index, stock->scan().weight);
  return Living(std::unique_ptr<Living::Self>(new Living::Self{std::move(stock), genome, std::move(expressed), std::move(grown), std::move(each), std::move(breath), std::move(reach), {}, {}, {}, {}, {}}));
}

bool Living::swift(const dna::Genome& genome) const {
  // A head whose bones have other sizes is laid out as a whole.
  if (!self_->expressed.limbs.sizes.usual() && std::ranges::any_of(genome.loci(), [](const dna::Locus& l) { return dna::find(l.gene)->region == dna::Region::bones; })) return false;
  const auto same = [](const dna::Genome& a, const dna::Genome& b) {
    return std::ranges::all_of(a.loci(), [&](const dna::Locus& l) { return !Self::packs(l) || dna::find(l.gene)->region == dna::Region::face || std::ranges::find(b.loci(), l) != b.loci().end(); });
  };
  return same(genome, self_->genome) && same(self_->genome, genome);
}

Change Living::change(const dna::Genome& genome) {
  Self& s = *self_;
  if (genome.species().id != s.stock->species().id) throw std::invalid_argument("change: the genome is of another species");
  if (genome == s.genome) return Change::none;
  bool pack = false, breath = false;
  const auto differs = [&](const dna::Genome& a, const dna::Genome& b) {
    for (const auto& l : a.loci()) if (std::ranges::find(b.loci(), l) == b.loci().end()) {
      pack |= Self::packs(l); breath |= dna::find(l.gene)->layer == dna::Layer::breath;
    }
  };
  differs(genome, s.genome); differs(s.genome, genome);
  auto expressed = dna::express(genome, s.stock->usual());
  std::unique_ptr<Self::Grown> grown;
  if (pack) {
    std::vector<Packed> packed;
    if (swift(genome)) { packed = s.grown->solver.packed(); Figure(s.stock->usual(), expressed.limbs).other_face(packed, s.expressed.limbs); }
    grown = Self::make(*s.stock, genome, expressed.limbs, s.each, packed);
  }
  std::optional<Breath> lungs;
  std::vector<Vec> reach;
  if (pack || breath) {
    const auto& now = grown ? *grown : *s.grown;
    lungs.emplace(now.solver.body(), expressed.breath);
    reach = lungs->reach(now.rest, s.stock->scan().index, s.stock->scan().weight);
  }
  dna::Genome copy = genome;
  // From here on nothing can fail.
  if (lungs) { s.breath = std::move(lungs); s.reach = std::move(reach); }
  if (grown) { s.grown = std::move(grown); s.forget(); }
  s.expressed = std::move(expressed);
  s.genome = std::move(copy);
  return pack ? Change::pack : Change::frame;
}

Frame Living::frame(const Motion& motion) {
  Self& s = *self_;
  Self::Grown& g = *s.grown;
  const std::size_t muscles = g.solver.body().muscles.size();
  if (!motion.joints.empty() && motion.joints.size() != static_cast<std::size_t>(kRigJoints)) throw std::invalid_argument("frame: joints of another rig");
  if (!std::ranges::all_of(motion.joints, finite)) throw std::invalid_argument("frame: a joint is nowhere");
  if (!motion.tension.empty() && motion.tension.size() != muscles) throw std::invalid_argument("frame: tension of other muscles");
  if (!std::isfinite(motion.dt)) throw std::invalid_argument("frame: time without an end");

  s.poses = whole_body_poses(motion.joints.empty() ? std::vector<Pose>(kRigJoints) : std::vector<Pose>(motion.joints.begin(), motion.joints.end()), s.stock->usual().at);
  if (g.figure) g.figure->repose(s.poses);
  s.skin.resize(g.rest.size());
  s.tension.assign(motion.tension.begin(), motion.tension.end());
  if (motion.breath) {
    const auto [depth, effort] = *motion.breath;
    g.joints.pose(s.poses, s.skin, s.reach, depth);
    g.solver.move(s.breath->at(depth));
    auto own = s.breath->tension(depth, effort);
    if (s.tension.empty()) s.tension = std::move(own);
    else for (std::size_t m = 0; m < muscles; ++m) s.tension[m] = std::clamp(s.tension[m] + own[m] - .5f, 0.f, 1.f);
  } else {
    g.joints.pose(s.poses, s.skin);
    g.solver.move({});
  }
  // A still picture, or one too small to see folds, is no part of a movement.
  const bool bare = motion.level == Level::skinning, moving = motion.dt > 0 && !bare && motion.skin;
  if (!moving || !motion.viscous) s.flow = {};
  if (!moving || !motion.shake) s.inertia.reset();
  if (bare) g.solver.solve(s.poses, motion.level);                   // only for the places of the bones
  const int touched = dress(g.solver, g.link, s.poses, s.skin, {s.expressed.genes(), s.tension, motion.solids, motion.level, motion.dt, motion.viscous ? &s.flow : nullptr, motion.shake ? &s.inertia : nullptr, motion.skin});
  return {s.skin, s.stock->scan().triangles, bare ? std::span<const Shape>{} : g.solver.shapes(), s.poses, g.solver.bone_poses(), touched};
}

void Living::rest() noexcept { self_->forget(); }
void Living::run_on(Solver::Each each) { self_->each = each; self_->grown->solver.run_on(std::move(each)); }
const dna::Genome& Living::genome() const noexcept { return self_->genome; }
const Body& Living::body() const noexcept { return self_->grown->solver.body(); }
const Solver& Living::solver() const noexcept { return self_->grown->solver; }
const Skin& Living::link() const noexcept { return self_->grown->link; }
std::span<const float> Living::skin() const noexcept { return self_->grown->rest; }
Genes Living::genes() const noexcept { return self_->expressed.genes(); }
float Living::dome() const noexcept { return self_->breath->dome(); }
}  // namespace rengine::lsg::living
