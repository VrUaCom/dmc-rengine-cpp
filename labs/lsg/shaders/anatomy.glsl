#ifndef RENGINE_LSG_ANATOMY_GLSL
#define RENGINE_LSG_ANATOMY_GLSL

// One body deformation for skin and eyes, so the eyes can never drift out of the head.
// Mirrors src/anatomical_field.cpp. Include after the push constant block `pc`, which must
// provide geometry0 (height, shoulders, pelvis, chest depth) and geometry1 (waist, muscle,
// body fat, head); limb and neck genes come from character_state.body.

#include "../include/rengine/lsg/anatomy_contract.inc"

#include "character_gpu_state.glsl"

vec3 rotate_y(vec3 v, float a) {
    float c = cos(a), s = sin(a);
    return vec3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z);
}

vec3 rotate_x(vec3 v, float a) {
    float c = cos(a), s = sin(a);
    return vec3(v.x, c * v.y - s * v.z, s * v.y + c * v.z);
}

float smooth01(float x) {
    x = clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}

float smooth_range(float value, float lo, float hi) {
    return smooth01((value - lo) / max(hi - lo, 1e-6));
}

float smooth_band(float value, float rise0, float rise1, float fall0, float fall1) {
    return smooth_range(value, rise0, rise1) * (1.0 - smooth_range(value, fall0, fall1));
}

struct AnatomyField {
    float shoulder;
    float chest;
    float waist;
    float pelvis;
    float head;
};

AnatomyField anatomy_field(float body_y01) {
    float y = clamp(body_y01, 0.0, 1.0);
    AnatomyField w;
    w.shoulder = smooth_band(y, 0.55, 0.64, 0.78, 0.87);
    w.chest = smooth_band(y, 0.50, 0.58, 0.70, 0.79);
    w.waist = smooth_band(y, 0.39, 0.46, 0.55, 0.63);
    w.pelvis = smooth_band(y, 0.29, 0.36, 0.47, 0.55);
    w.head = smooth_range(y, 0.78, 0.89);
    return w;
}

vec2 anatomy_xz_scales(AnatomyField w) {
    float fat_delta = pc.geometry1.z - 1.0;
    float muscle_delta = pc.geometry1.y - 1.0;

    float width_scale = 1.0 + 0.55 * fat_delta;
    float depth_scale = 1.0 + 0.70 * fat_delta;

    width_scale += w.shoulder * ((pc.geometry0.y - 1.0) + 0.55 * muscle_delta);
    width_scale += w.waist * (pc.geometry1.x - 1.0);
    width_scale += w.pelvis * (pc.geometry0.z - 1.0);
    width_scale += w.head * (pc.geometry1.w - 1.0);

    depth_scale += w.chest * ((pc.geometry0.w - 1.0) + 0.35 * muscle_delta);
    depth_scale += w.waist * 0.50 * (pc.geometry1.x - 1.0);
    depth_scale += w.pelvis * 0.50 * (pc.geometry0.z - 1.0);
    depth_scale += w.head * (pc.geometry1.w - 1.0);

    return clamp(vec2(width_scale, depth_scale), vec2(0.75), vec2(1.25));
}

vec3 anatomy_limb_and_neck(vec3 raw_p) {
    vec3 p = raw_p;
    float limb_delta = character_state.body.x;
    float height = raw_p.y - RENGINE_ANATOMY_FLOOR_Y;
    p.y += limb_delta * (min(height, RENGINE_ANATOMY_HIP_HEIGHT) -
                         RENGINE_ANATOMY_HIP_HEIGHT *
                             smooth_range(height, RENGINE_ANATOMY_HIP_HEIGHT,
                                          RENGINE_ANATOMY_TORSO_TOP_HEIGHT));
    float side = raw_p.x < 0.0 ? -1.0 : 1.0;
    float arm = limb_delta *
                smooth_range(abs(raw_p.x), RENGINE_ANATOMY_ARM_X0, RENGINE_ANATOMY_ARM_X1) *
                smooth_range(raw_p.y, RENGINE_ANATOMY_ARM_Y0, RENGINE_ANATOMY_ARM_Y1);
    p += arm * (raw_p - vec3(side * RENGINE_ANATOMY_SHOULDER_X,
                             RENGINE_ANATOMY_SHOULDER_Y,
                             RENGINE_ANATOMY_SHOULDER_Z));
    p.y += character_state.body.y *
           smooth_range(raw_p.y, RENGINE_ANATOMY_NECK_Y0, RENGINE_ANATOMY_NECK_Y1);
    return p;
}

vec3 anatomy_position(vec3 raw_p, AnatomyField w) {
    vec2 xz_scale = anatomy_xz_scales(w);
    return anatomy_limb_and_neck(raw_p) * vec3(xz_scale.x, pc.geometry0.x, xz_scale.y);
}

float anatomy_idle_time(float t) { return t + character_state.body.w; }

vec3 apply_head_idle(vec3 p, float head_weight, float t) {
    const float neck_pivot_y = 0.525;
    vec3 relative = p - vec3(0.0, neck_pivot_y, 0.0);
    vec3 rotated = rotate_y(relative, 0.0040 * sin(t * 0.37));
    rotated = rotate_x(rotated, 0.0025 * sin(t * 0.29 + 0.7));
    rotated += vec3(0.0, neck_pivot_y, 0.0);
    return mix(p, rotated, head_weight);
}

vec3 apply_head_idle_normal(vec3 n, float head_weight, float t) {
    vec3 rotated = rotate_y(n, 0.0040 * sin(t * 0.37));
    rotated = rotate_x(rotated, 0.0025 * sin(t * 0.29 + 0.7));
    return normalize(mix(n, rotated, head_weight));
}

vec3 apply_body_sway(vec3 p, float t) {
    p.x += 0.0018 * sin(t * 0.43);
    p.y += 0.0007 * sin(t * 0.61 + 1.3);
    return p;
}

#endif
