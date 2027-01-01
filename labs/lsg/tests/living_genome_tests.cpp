#include "rengine/lsg/body_form.hpp"
#include "rengine/lsg/living_genome.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using namespace rengine::lsg;
using namespace rengine::lsg::dna;
namespace {
bool near(float a, float b) { return std::abs(a - b) < 1e-4f; }
}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) return 2;
  // The table: numbers grow, names are unique, and the human has sound ranges for all of it.
  std::set<std::string_view> names;
  GeneId last = GeneId::none;
  for (const auto& g : genes()) {
    assert(last < g.id && names.insert(g.name).second);
    last = g.id;
    assert(find(g.id) == &g && find(g.name) == &g);
    const Range* r = human().range(g.id);
    assert(r && r->low < r->high && r->low <= r->normal && r->normal <= r->high);
    // Ends and normal are whole steps, so that a set value is what one gets back.
    for (const float v : {r->low, r->high, r->normal}) assert(near(std::round(v / step(g.unit)), v / step(g.unit)));
  }
  assert(!find("wing") && !find(static_cast<GeneId>(999)) && !human().range(static_cast<GeneId>(999)));

  // Only what is not normal is kept, and one body is written in one way.
  Genome a(human());
  assert(a.loci().empty() && a.strand().size() == 16);
  assert(a.set(GeneId::fat_size, 1.5f) && a.set(GeneId::fat_size, 1) && a.loci().empty());
  assert(a.set(GeneId::fat_size, 99) && near(a.get(GeneId::fat_size), 3));
  assert(a.set(GeneId::fat_size, NAN) && a.loci().empty());
  assert(!a.set(static_cast<GeneId>(999), 1) && !a.set(GeneId::thigh_length, 1.1f, Side::left) && a.loci().empty());
  const GeneId arms = muscles_of(Region::arms);
  assert(a.set(arms, 1.4f, Side::right) && near(a.get(arms, Side::left), 1) && near(a.get(arms, Side::right), 1.4f) && a.loci().size() == 1);
  assert(a.set(arms, 1.4f, Side::left) && a.loci().size() == 1 && a.loci()[0].side == Side::both);
  assert(a.set(arms, 1.2f, Side::left) && a.loci().size() == 2 && near(a.get(arms, Side::right), 1.4f));
  assert(a.set(arms, 1) && a.loci().empty());

  // Any order of changes, any genes: the strand gives the same body back.
  std::mt19937 dice(7);
  for (int round = 0; round < 500; ++round) {
    std::vector<Locus> wish;
    for (int n = static_cast<int>(dice() % 40); n > 0; --n) {
      const auto& g = genes()[dice() % genes().size()];
      const Range& r = *human().range(g.id);
      const float v = r.low + (r.high - r.low) * static_cast<float>(dice() % 1001) / 1000;
      const Side side = g.paired ? static_cast<Side>(dice() % 3) : Side::both;
      if (std::ranges::find(wish, g.id, &Locus::gene) == wish.end()) wish.push_back({g.id, side, static_cast<std::int32_t>(std::lround(v / step(g.unit)))});
    }
    Genome one(human()), two(human());
    for (const auto& w : wish) assert(one.set(w.gene, static_cast<float>(w.steps) * step(find(w.gene)->unit), w.side));
    std::ranges::shuffle(wish, dice);
    for (const auto& w : wish) assert(two.set(w.gene, static_cast<float>(w.steps) * step(find(w.gene)->unit), w.side));
    assert(one == two && one.strand() == two.strand());
    const auto back = Genome::read(one.strand());
    assert(back.genome && *back.genome == one && back.fault == Fault::none);
  }

  // What was written once is read for ever: this strand must never be changed, only new ones added below it.
  Genome old(human());
  old.set(GeneId::thigh_length, 1.12f); old.set(GeneId::pelvis_width, .9f); old.set(GeneId::bone_size, -1.5f); old.set(GeneId::fat_size, 1.6f); old.set(GeneId::definition, .4f);
  old.set(fat_over(Region::belly), 2); old.set(muscles_of(Region::shoulders), 1.3f, Side::left); old.set(find("soleus")->id, 1.25f, Side::right);
  const std::string kept = "AAACAAACAACATAAAAAATATGATGGAAAAGAACAATGTAAGAGAAAAACCAACAGGAAAAACGCCCAACAGAGAAACATAGAAAAGGGAAAACGTCCGACGATTCAAAATATCGGGGT";
  if (old.strand() != kept) std::printf("%s\n", old.strand().c_str());
  assert(old.strand() == kept);

  // Damage is seen, and an unknown gene is named.
  assert(Genome::read("ACGU").fault == Fault::letter && Genome::read("ACG").fault == Fault::length && Genome::read("").fault == Fault::length);
  for (std::size_t i = 0; i < kept.size(); ++i) for (const char c : {'A', 'C', 'G', 'T'}) if (kept[i] != c) { auto bad = kept; bad[i] = c; assert(Genome::read(bad).fault == Fault::checksum); }
  const auto written = [](std::vector<unsigned> bytes) {            // with a right checksum
    unsigned c = 0xffff;
    for (const auto b : bytes) { c ^= b << 8; for (int k = 0; k < 8; ++k) c = (c << 1 ^ (c & 0x8000 ? 0x1021u : 0u)) & 0xffff; }
    bytes.push_back(c >> 8); bytes.push_back(c & 255);
    std::string s;
    for (const auto b : bytes) for (int k = 6; k >= 0; k -= 2) s += "ACGT"[b >> k & 3];
    return Genome::read(s);
  };
  assert(written({1, 1}).genome && written({2, 1}).fault == Fault::format && written({1, 9}).fault == Fault::species);
  const auto unknown = written({1, 1, 90 << 2 & 127 | 128, 90 >> 5, 200, 1});
  assert(unknown.fault == Fault::gene && unknown.gene == 90);
  assert(written({1, 1, 1 << 2 | 1, 200, 3}).fault == Fault::side && written({1, 1, 1 << 2, 0}).fault == Fault::range);
  assert(written({1, 1, 1 << 2, 144, 3}).fault == Fault::form);     // thigh.length 1: normal, so it may not be there
  assert(written({1, 1, 1 << 2}).fault == Fault::length && written({1, 1, 255, 255, 255, 255, 255, 1}).fault == Fault::length);
  for (int round = 0; round < 20000; ++round) {                     // no strand does harm
    std::vector<unsigned> bytes{1, 1};
    for (auto n = dice() % 12; n > 0; --n) bytes.push_back(dice() & 255);
    const auto r = written(bytes);
    assert(r.genome.has_value() == (r.fault == Fault::none));
  }

  // The body: a gene for every muscle and no gene without one.
  std::ifstream in(argv[1], std::ios::binary);
  const std::vector<char> raw{std::istreambuf_iterator<char>(in), {}};
  const auto body = living::whole_body(living::read_bones({reinterpret_cast<const std::uint8_t*>(raw.data()), raw.size()}));
  const auto usual = express(Genome(human()), body);
  assert(usual.muscles.size() == body.muscles.size() && usual.genes().fat == 1 && usual.genes().bone == 0 && living::Trunk(usual.limbs.trunk).usual());
  for (std::size_t m = 0; m < usual.muscles.size(); ++m) assert(usual.muscles[m] == 1 && usual.fats[m] == 1);
  for (const auto& g : genes()) {
    if (g.layer != Layer::muscle && g.layer != Layer::fat) continue;
    if (static_cast<int>(g.id) < 100) continue;                     // of the whole body
    Genome one(human());
    one.set(g.id, 1.5f, Side::right);
    const auto grown = express(one, body);
    int touched = 0;
    for (std::size_t m = 0; m < body.muscles.size(); ++m) {
      const bool now = near(grown.muscles[m], 1.5f) || near(grown.fats[m], 1.5f);
      touched += now;
      assert(!now || body.muscles[m].name.ends_with(" R"));
    }
    assert(touched > 0 && (static_cast<int>(g.id) < 1000 || touched == 1));
  }
  {  // Single bones: a gene for every one of them, and parts as a whole.
    Genome one(human());
    assert(find("bone rib4.width") && find("bone f12.length") && !find("bone fem.length") && find("bone tl13.depth"));
    one.set(find("bone rib4.width")->id, 1.2f); one.set(find("bone sp7.length")->id, 1.1f); one.set(GeneId::hand_size, 1.3f); one.set(GeneId::pelvis_depth, .9f);
    const auto made = express(one, body).limbs;
    assert(near(made.sizes.bone[static_cast<std::size_t>(living::kind_of(living::left(living::Part::rib, 4)))].width, 1.2f) && near(made.trunk.taller[7], .1f));
    assert(near(made.sizes.hand.length, 1.3f) && near(made.trunk.hip_deep, .9f) && usual.limbs.sizes.usual());
  }
  const auto grown = express(old, body);
  assert(near(grown.limbs.thigh.length, 1.12f) && near(grown.limbs.trunk.hips, .9f) && near(grown.bone, -1.5f) && near(grown.genes().fat, 1.6f) && near(grown.definition, .4f));
  Genome soft(human());
  soft.set(GeneId::fat_inner, .8f); soft.set(GeneId::skin_tension, 1.5f);
  const auto round = express(soft, body);
  assert(near(round.limbs.inner, .8f) && near(round.genes().tight, 1.5f) && usual.genes().tight == 1 && usual.limbs.inner == 0);
  Genome formed(human());
  formed.set(GeneId::breast_size, 1.5f); formed.set(GeneId::buttock_hold, 12); formed.set(GeneId::pec_gap, 20); formed.set(GeneId::breast_apart, .4f); formed.set(GeneId::breast_out, -7.5f); formed.set(GeneId::firm_buttock, 2); formed.set(GeneId::give_side, 1.8f);
  const auto shape = express(*Genome::read(formed.strand()).genome, body);
  assert(near(shape.limbs.form.breast.size, 1.5f) && near(shape.limbs.form.buttock.hold, 12) && near(shape.limbs.form.chest.gap, 20) && near(shape.limbs.form.breast.out, -7.5f));
  assert(near(shape.limbs.form.breast_of(true).size, 1.8f) && near(shape.limbs.form.breast_of(false).size, 1.2f));
  assert(near(shape.genes().tissue.buttock, 2) && near(shape.genes().tissue.side, 1.8f) && usual.limbs.form == living::Form{});
  {  // One breast greater than the other: on the body it is the right one, x below 0.
    const living::Form apart{.apart = .4f};
    const auto out = [&](float x) { return living::form_way(apart, {x, 1236, 80}).z; };
    assert(out(-108) > 1 && out(108) < -1);
  }
  auto strange = body;
  strange.muscles[0].name = "flight muscle";
  bool refused = false;
  try { (void)express(old, strange); } catch (const std::invalid_argument&) { refused = true; }
  assert(refused);
  std::printf("%zu genes, the usual body in %zu letters, eight changes in %zu\n", genes().size(), Genome(human()).strand().size(), kept.size());
}
