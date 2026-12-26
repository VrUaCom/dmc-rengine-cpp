#include "rengine/lsg/anatomical_field.hpp"
#include "rengine/lsg/anatomy_contract.inc"

#include <algorithm>
#include <cmath>

namespace rengine::lsg {
namespace {

float smooth01(float value) noexcept {
  const float x = std::clamp(value, 0.0f, 1.0f);
  return x * x * (3.0f - 2.0f * x);
}

float smooth_range(float value, float lo, float hi) noexcept {
  if (!(hi > lo)) return value >= hi ? 1.0f : 0.0f;
  return smooth01((value - lo) / (hi - lo));
}

float smooth_band(float value, float rise0, float rise1, float fall0, float fall1) noexcept {
  return smooth_range(value, rise0, rise1) * (1.0f - smooth_range(value, fall0, fall1));
}

AnatomicalPoint apply_limb_and_neck(AnatomicalPoint p, float limb_delta, float neck_offset) noexcept {
  const AnatomicalPoint raw = p;
  const float height = raw.y - RENGINE_ANATOMY_FLOOR_Y;
  p.y += limb_delta * (std::min(height, RENGINE_ANATOMY_HIP_HEIGHT) -
                       RENGINE_ANATOMY_HIP_HEIGHT *
                           smooth_range(height, RENGINE_ANATOMY_HIP_HEIGHT,
                                        RENGINE_ANATOMY_TORSO_TOP_HEIGHT));
  const float side = raw.x < 0.0f ? -1.0f : 1.0f;
  const float arm = limb_delta *
                    smooth_range(std::abs(raw.x), RENGINE_ANATOMY_ARM_X0, RENGINE_ANATOMY_ARM_X1) *
                    smooth_range(raw.y, RENGINE_ANATOMY_ARM_Y0, RENGINE_ANATOMY_ARM_Y1);
  p.x += arm * (raw.x - side * RENGINE_ANATOMY_SHOULDER_X);
  p.y += arm * (raw.y - RENGINE_ANATOMY_SHOULDER_Y);
  p.z += arm * (raw.z - RENGINE_ANATOMY_SHOULDER_Z);
  p.y += neck_offset * smooth_range(raw.y, RENGINE_ANATOMY_NECK_Y0, RENGINE_ANATOMY_NECK_Y1);
  return p;
}

} // namespace

AnatomicalWeights sample_anatomical_weights(float body_y01) noexcept {
  const float y = std::clamp(body_y01, 0.0f, 1.0f);
  AnatomicalWeights out{};
  out.shoulder = smooth_band(y, 0.55f, 0.64f, 0.78f, 0.87f);
  out.chest = smooth_band(y, 0.50f, 0.58f, 0.70f, 0.79f);
  out.waist = smooth_band(y, 0.39f, 0.46f, 0.55f, 0.63f);
  out.pelvis = smooth_band(y, 0.29f, 0.36f, 0.47f, 0.55f);
  out.head = smooth_range(y, 0.78f, 0.89f);
  return out;
}

AnatomicalPoint deform_anatomy_rest(
    AnatomicalPoint centered_position_m,
    const DerivedCharacterParameters& p) noexcept {
  const float body_y01 = centered_position_m.y / 1.75f + 0.5f;
  const auto w = sample_anatomical_weights(body_y01);

  const float fat_delta = p.body_fat_scale - 1.0f;
  const float muscle_delta = p.muscle_scale - 1.0f;
  float width_scale = 1.0f + 0.55f * fat_delta;
  float depth_scale = 1.0f + 0.70f * fat_delta;

  width_scale += w.shoulder * ((p.shoulder_scale - 1.0f) + 0.55f * muscle_delta);
  width_scale += w.waist * (p.waist_scale - 1.0f);
  width_scale += w.pelvis * (p.pelvis_scale - 1.0f);
  width_scale += w.head * (p.head_scale - 1.0f);

  depth_scale += w.chest * ((p.chest_depth_scale - 1.0f) + 0.35f * muscle_delta);
  depth_scale += w.waist * 0.50f * (p.waist_scale - 1.0f);
  depth_scale += w.pelvis * 0.50f * (p.pelvis_scale - 1.0f);
  depth_scale += w.head * (p.head_scale - 1.0f);

  width_scale = std::clamp(width_scale, 0.75f, 1.25f);
  depth_scale = std::clamp(depth_scale, 0.75f, 1.25f);

  const AnatomicalPoint proportioned =
      apply_limb_and_neck(centered_position_m, p.limb_scale - 1.0f, p.neck_offset_m);
  return {
      proportioned.x * width_scale,
      proportioned.y * p.height_scale,
      proportioned.z * depth_scale};
}

} // namespace rengine::lsg
