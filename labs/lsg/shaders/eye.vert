#version 450

#include "face_field.glsl"

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;
layout(location = 3) in uint in_component;

layout(location = 0) out vec3 view_normal;
layout(location = 1) out vec2 eye_uv;
layout(location = 2) flat out uint component_id;
layout(location = 3) out vec3 view_position;
layout(location = 4) out vec3 object_position_m;

layout(push_constant) uniform EyePush {
    vec4 center_units; // body source-space center.xyz, metres-per-source-unit
    vec4 camera;       // yaw, pitch, distance metres, target Y metres
    vec4 geometry0;    // height, shoulders, pelvis, chest depth
    vec4 geometry1;    // waist, muscle, body fat, head
    vec4 render;       // logical aspect, vertical FOV radians, time, reserved
    vec4 eye0;         // primary iris rgb, pupil bias
    vec4 eye1;         // secondary iris rgb, sclera tint
    uvec4 flags;       // surface rotation, profile, vascularity byte + packed modes, eye seed low
} pc;

#include "anatomy.glsl"

layout(set = 0, binding = 0, std140) uniform FrameLighting {
    vec4 sun_direction_intensity;
    vec4 sun_tint_sky_intensity;
    vec4 sky_zenith_exposure;
    vec4 sky_horizon_scene_lum;
    vec4 filter_tint_transmission;
    vec4 eye_filter_misc;
    uvec4 modes;
} lighting;

vec2 prerotate_clip(vec2 clip_position, uint rotation_code) {
    if (rotation_code == 1u) return vec2(-clip_position.y, clip_position.x);
    if (rotation_code == 2u) return -clip_position;
    if (rotation_code == 3u) return vec2(clip_position.y, -clip_position.x);
    return clip_position;
}

vec2 logical_to_vulkan_clip(vec2 logical_clip, uint rotation_code) {
    return prerotate_clip(vec2(logical_clip.x, -logical_clip.y), rotation_code);
}

void main() {
    vec3 raw_centered_m = (in_position - pc.center_units.xyz) * pc.center_units.w;
    vec3 object_m = raw_centered_m;
    vec3 n_object = normalize(in_normal);

    // flags.z bits 14..15 carry the body's diagnostic mode (see human.vert): 1 and 2 show the raw mesh.
    uint mode = (pc.flags.z >> 14u) & 3u;
    if (mode == 0u || mode == 3u) {
        float body_y01 = raw_centered_m.y / 1.75 + 0.5;
        AnatomyField weights = anatomy_field(body_y01);
        vec2 xz_scale = anatomy_xz_scales(weights);

        object_m = lsg_apply_eye_socket_field(anatomy_position(raw_centered_m, weights),
                                              raw_centered_m, weights.head);

        float t = anatomy_idle_time(pc.render.z);
        object_m = apply_body_sway(apply_head_idle(object_m, weights.head, t), t);

        n_object = normalize(vec3(
            in_normal.x / max(xz_scale.x, 0.001),
            in_normal.y / max(pc.geometry0.x, 0.001),
            in_normal.z / max(xz_scale.y, 0.001)));
        n_object = apply_head_idle_normal(n_object, weights.head, t);
    }

    vec3 target_relative = object_m - vec3(0.0, pc.camera.w, 0.0);
    vec3 view = rotate_x(rotate_y(target_relative, -pc.camera.x), -pc.camera.y);
    view.z -= pc.camera.z;
    vec3 n = normalize(rotate_x(rotate_y(n_object, -pc.camera.x), -pc.camera.y));

    float aspect = max(pc.render.x, 0.01);
    float fov = max(pc.render.y, 0.10);
    const float near_z = 0.03;
    const float far_z = 30.0;
    vec4 clip;
    if (mode == 2u) {
        float half_height = max(0.08, pc.camera.z * tan(fov * 0.5));
        clip.x = view.x / max(half_height * aspect, 0.001);
        clip.y = view.y / max(half_height, 0.001);
        clip.z = ((-view.z) - near_z) / (far_z - near_z);
        clip.w = 1.0;
    } else {
        float f = 1.0 / tan(fov * 0.5);
        clip.x = view.x * f / aspect;
        clip.y = view.y * f;
        clip.z = (far_z / (near_z - far_z)) * view.z +
                 (far_z * near_z / (near_z - far_z));
        clip.w = -view.z;
    }
    clip.xy = logical_to_vulkan_clip(clip.xy, pc.flags.x);

    gl_Position = clip;
    view_normal = n;
    eye_uv = in_uv;
    component_id = in_component;
    view_position = view;
    object_position_m = object_m;
}
