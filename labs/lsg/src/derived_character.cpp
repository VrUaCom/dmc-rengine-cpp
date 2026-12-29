#include "rengine/lsg/derived_character.hpp"
#include "rengine/lsg/deterministic_hash.hpp"

#include <algorithm>

namespace rengine::lsg {
namespace {
float bounded_scale(std::int16_t value, float amplitude) noexcept {
  return std::clamp(1.0f + decode_snorm16(value) * amplitude, 0.80f, 1.20f);
}
}

DerivedCharacterParameters derive_character_parameters(const CharacterGenomeV0& genome) noexcept {
  DerivedCharacterParameters out{};
  out.height_scale = bounded_scale(genome.geometry.height, 0.06f);
  out.shoulder_scale = bounded_scale(genome.geometry.shoulder_width, 0.10f);
  out.pelvis_scale = bounded_scale(genome.geometry.pelvis_width, 0.10f);
  out.chest_depth_scale = bounded_scale(genome.geometry.chest_volume, 0.08f);
  out.waist_scale = bounded_scale(genome.geometry.waist, 0.08f);
  out.muscle_scale = bounded_scale(genome.geometry.muscle, 0.06f);
  out.body_fat_scale = bounded_scale(genome.geometry.body_fat, 0.08f);
  out.head_scale = bounded_scale(genome.geometry.head_scale, 0.05f);
  out.limb_scale = bounded_scale(genome.geometry.limb_length, 0.08f);
  out.neck_offset_m = decode_snorm16(genome.geometry.neck) * 0.012f;

  // The Vulkan push constant budget is kept at the Vulkan 1.2 guaranteed 128-byte minimum.
  // Fold the 64-bit genome seed deterministically instead of silently discarding its high half.
  out.surface_seed_low = fold_seed64(genome.surface_seed);
  out.idle_offset_s = 64.0f * hash01(pcg_hash(fold_seed64(genome.identity_seed)));
  return out;
}

} // namespace rengine::lsg
