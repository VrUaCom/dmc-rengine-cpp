#include "living_prototype.hpp"
#include "dmc_rengine/formats/mod_skin.hpp"
#include "../tests/body_checks.hpp"

#include <cstdio>

// A grown body goes into the engine whole: it holds to the contract, and every vertex reads back with the decoder of the game.
int main(int count, char** given) {
  using namespace checks;
  namespace viz = dmc::rengine::modviz;
  const auto must = [](bool ok, const char* what) { if (!ok) { std::fprintf(stderr, "FAILED: %s\n", what); std::exit(1); } };
  must(count >= 4, "ada.json ada.bones ada.weights [saved body]");
  const auto stock = std::make_shared<const Stock>(scan(given[1], given[2], given[3]));
  const auto saved = count > 4 ? file(given[4]) : std::vector<char>{};
  Living body = count > 4 ? wake(stock, {reinterpret_cast<const std::uint8_t*>(saved.data()), saved.size()}) : grow(stock, rengine::lsg::dna::Genome(rengine::lsg::dna::human()));
  for (const bool fine : {true, false}) {
    const auto p = bake(body, *stock, "Ada", {.fine = fine});
    std::printf("%s: %zu points, %zu triangles, %zu nodes, %s\n", fine ? "fine" : "scan", p.vertex_count(), p.triangles.size() / 3, p.nodes.size(), std::string(viz::to_string(viz::validate(p))).c_str());
    must(viz::validate(p) == viz::PrototypeStatus::ok, "the contract");
    must(p.nodes.size() == 58 && p.vertex_count() == (fine ? stock->scan().skin.size() / 3 : static_cast<std::size_t>(stock->finer().base)), "nodes and points");
    float off = 0;
    for (const auto& s : p.skin) {
      const auto raw = viz::encode_vertex_skin(s);
      must(dmc::rengine::formats::mod::decode_vertex_skin(raw.blend_indices, raw.packed_weights, static_cast<std::uint8_t>(p.nodes.size())).ok(), "the decoder of the game reads it");
    }
    // Every node has its own place inside the body, and left and right are alike.
    const std::vector<int> faces(p.triangles.begin(), p.triangles.end());
    const Around skin(p.positions, faces);
    for (std::size_t i = 0; i < p.nodes.size(); ++i) {
      const auto& n = p.nodes[i];
      const int in = skin.count({n.rest[0], n.rest[1], n.rest[2]});
      if (in < 1) std::printf("%s at %.0f %.0f %.0f is outside\n", n.name.c_str(), static_cast<double>(n.rest[0]), static_cast<double>(n.rest[1]), static_cast<double>(n.rest[2]));
      must(in >= 1, "a node lies in the body");
      if (!n.name.starts_with("l-")) continue;
      const auto twin = std::ranges::find(p.nodes, "r-" + n.name.substr(2), &viz::PrototypeNode::name);
      must(twin != p.nodes.end(), "a twin");
      off = std::max(off, std::hypot(n.rest[0] + twin->rest[0], n.rest[1] - twin->rest[1], n.rest[2] - twin->rest[2]));
    }
    std::printf("  left and right differ by %.1f mm\n", static_cast<double>(off));
    must(off < 5, "left and right");
  }
}
