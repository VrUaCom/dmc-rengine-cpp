#version 450

#include "face_field.glsl"

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;
layout(location = 3) in uint in_region;

layout(location = 0) out vec3 surface_position_m;
layout(location = 1) out vec3 view_normal;
layout(location = 2) flat out uint body_region;
layout(location = 3) out vec3 view_position_m;

layout(push_constant) uniform LsgPush {
    vec4 center_units; // source-space center.xyz, metres-per-source-unit
    vec4 camera;       // yaw, pitch, distance metres, target Y metres
    vec4 geometry0;    // height, shoulders, pelvis, chest depth
    vec4 geometry1;    // waist, muscle, body fat, head
    vec4 render;       // logical aspect, vertical FOV radians, time, surface seed bits
    uvec4 flags;       // profile, detail, surface rotation, packed pass/mode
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

// flags.w bit 0: UI/environment pass.
// flags.w bits 1..2: diagnostic render mode.
//   0 = genome + perspective
//   1 = raw mesh + perspective
//   2 = raw mesh + orthographic
//   3 = genome + MakeHuman joint debug geometry
uint diagnostic_mode() { return (pc.flags.w >> 1u) & 3u; }
bool ui_environment_pass() { return (pc.flags.w & 1u) != 0u; }
bool shadow_pass() { return (pc.flags.w & (1u << 17u)) != 0u; }
bool ground_pass() { return (pc.flags.w & (1u << 18u)) != 0u; }
bool focused_self_shadow_pass() { return (pc.flags.w & (1u << 19u)) != 0u; }
uint close_shadow_level() { return (pc.flags.w >> 23u) & 3u; }

float focused_shadow_half_extent() {
    uint level = close_shadow_level();
    return level == 2u ? 0.55 : level == 1u ? 0.85 : 1.20;
}

float focused_shadow_depth_half_extent() {
    uint level = close_shadow_level();
    return level == 2u ? 1.10 : level == 1u ? 1.50 : 2.00;
}

float snap_shadow_axis(float value, float texel_size) {
    return floor(value / max(texel_size, 1e-7) + 0.5) * texel_size;
}

vec2 prerotate_clip(vec2 clip_position, uint rotation_code) {
    if (rotation_code == 1u) return vec2(-clip_position.y, clip_position.x);
    if (rotation_code == 2u) return -clip_position;
    if (rotation_code == 3u) return vec2(clip_position.y, -clip_position.x);
    return clip_position;
}

vec2 logical_to_vulkan_clip(vec2 logical_clip, uint rotation_code) {
    return prerotate_clip(vec2(logical_clip.x, -logical_clip.y), rotation_code);
}

// Rest shape of the skin: body anatomy followed by Face DNA.
vec3 skin_rest_position(vec3 raw_p) {
    AnatomyField w = anatomy_field(raw_p.y / 1.75 + 0.5);
    return lsg_apply_face_field(anatomy_position(raw_p, w), raw_p, w.head);
}

// Unnormalised normal of the deformed skin. The cofactor matrix of the deformation Jacobian
// carries normals exactly, so noses, lips and cheeks shaped by DNA are lit by their new form.
vec3 skin_rest_normal(vec3 raw_p, vec3 raw_normal) {
    const float h = 0.0005;
    const vec3 dx = vec3(h, 0.0, 0.0), dy = vec3(0.0, h, 0.0), dz = vec3(0.0, 0.0, h);
    vec3 a = (skin_rest_position(raw_p + dx) - skin_rest_position(raw_p - dx)) / (2.0 * h);
    vec3 b = (skin_rest_position(raw_p + dy) - skin_rest_position(raw_p - dy)) / (2.0 * h);
    vec3 c = (skin_rest_position(raw_p + dz) - skin_rest_position(raw_p - dz)) / (2.0 * h);
    return cross(b, c) * raw_normal.x + cross(c, a) * raw_normal.y + cross(a, b) * raw_normal.z;
}

// One far-depth procedural environment triangle plus a compact extensible R&D list.
// Rows: Character 0, Character 1, Detail, Skeleton, Camera, Diagnostics, Reset View, Physiology, Eyes, Time, Filter, Test.
// Holding either character row opens a registry-driven selector (up to 8 visible profiles); other rows expose tooltips.
void emit_ui_environment_vertex() {
    const vec2 full_triangle[3] = vec2[](
        vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
    const vec2 quad[6] = vec2[](
        vec2(-1.0, -1.0), vec2( 1.0, -1.0), vec2( 1.0,  1.0),
        vec2(-1.0, -1.0), vec2( 1.0,  1.0), vec2(-1.0,  1.0));
    uint vertex = uint(gl_VertexIndex);

    if (vertex < 3u) {
        vec2 logical_clip = full_triangle[vertex];
        gl_Position = vec4(logical_to_vulkan_clip(logical_clip, pc.flags.z), 0.999, 1.0);
        surface_position_m = vec3(logical_clip, 0.0);
        view_normal = vec3(0.0, 1.0, 0.0);
        body_region = 200u;
        view_position_m = vec3(0.0, 0.0, -1.0);
        return;
    }

    if (vertex < 9u) {
        vec2 corner = quad[vertex - 3u];
        vec2 logical_clip = vec2(-0.81, 0.11) + corner * vec2(0.17, 0.85);
        gl_Position = vec4(logical_to_vulkan_clip(logical_clip, pc.flags.z), 0.012, 1.0);
        surface_position_m = vec3(corner * 0.5 + 0.5, 0.0);
        view_normal = vec3(0.0, 0.0, 1.0);
        body_region = 190u;
        view_position_m = vec3(0.0, 0.0, -1.0);
        return;
    }

    uint local_vertex = vertex - 9u;
    uint row = local_vertex / 6u;
    if (row < 12u) {
        vec2 corner = quad[local_vertex % 6u];
        float center_y = 0.86 - float(row) * 0.14;
        vec2 logical_clip = vec2(-0.81, center_y) + corner * vec2(0.13, 0.050);
        gl_Position = vec4(logical_to_vulkan_clip(logical_clip, pc.flags.z), 0.010, 1.0);
        surface_position_m = vec3(corner * 0.5 + 0.5, 0.0);
        view_normal = vec3(0.0, 0.0, 1.0);
        body_region = 100u + row;
        view_position_m = vec3(0.0, 0.0, -1.0);
        return;
    }

    uint tooltip = (pc.flags.w >> 5u) & 15u;
    if (vertex < 87u && tooltip < 12u) {
        vec2 corner = quad[vertex - 81u];
        vec2 logical_clip = vec2(0.08, -0.82) + corner * vec2(0.74, 0.075);
        gl_Position = vec4(logical_to_vulkan_clip(logical_clip, pc.flags.z), 0.008, 1.0);
        surface_position_m = vec3(corner * 0.5 + 0.5, 0.0);
        view_normal = vec3(0.0, 0.0, 1.0);
        body_region = 180u;
        view_position_m = vec3(0.0, 0.0, -1.0);
        return;
    }

    bool character_menu = (pc.flags.w & (1u << 26u)) != 0u;
    uint profile_count = min((pc.flags.y >> 8u) & 255u, 8u);
    if (vertex < 135u && character_menu) {
        uint menu_vertex = vertex - 87u;
        uint menu_row = menu_vertex / 6u;
        if (menu_row < profile_count) {
            vec2 corner = quad[menu_vertex % 6u];
            float center_y = 0.86 - float(menu_row) * 0.14;
            vec2 logical_clip = vec2(-0.39, center_y) + corner * vec2(0.21, 0.055);
            gl_Position = vec4(logical_to_vulkan_clip(logical_clip, pc.flags.z), 0.006, 1.0);
            surface_position_m = vec3(corner * 0.5 + 0.5, 0.0);
            view_normal = vec3(0.0, 0.0, 1.0);
            body_region = 210u + menu_row;
            view_position_m = vec3(0.0, 0.0, -1.0);
            return;
        }
    }

    gl_Position = vec4(2.0, 2.0, 1.0, 1.0);
    surface_position_m = vec3(2.0);
    view_normal = vec3(0.0, 1.0, 0.0);
    body_region = 255u;
    view_position_m = vec3(0.0, 0.0, -1.0);
}

vec4 shadow_clip_from_world(vec3 world_position, vec3 sun_direction,
                            bool focused) {
    vec3 forward = normalize(-sun_direction);
    vec3 reference_up = abs(forward.y) > 0.95 ? vec3(0.0, 0.0, 1.0)
                                              : vec3(0.0, 1.0, 0.0);
    vec3 right = normalize(cross(reference_up, forward));
    vec3 up = normalize(cross(forward, right));

    float half_extent = focused ? focused_shadow_half_extent() : 5.50;
    float depth_half_extent =
        focused ? focused_shadow_depth_half_extent() : 6.00;

    vec3 focus_center = focused ? vec3(0.0, pc.camera.w, 0.0) : vec3(0.0);
    float center_right = dot(focus_center, right);
    float center_up = dot(focus_center, up);
    float center_forward = dot(focus_center, forward);

    if (focused) {
        const float shadow_map_size = 2048.0;
        float world_texel = (2.0 * half_extent) / shadow_map_size;
        center_right = snap_shadow_axis(center_right, world_texel);
        center_up = snap_shadow_axis(center_up, world_texel);
    }

    return vec4((dot(world_position, right) - center_right) / half_extent,
                (dot(world_position, up) - center_up) / half_extent,
                ((dot(world_position, forward) - center_forward) +
                 depth_half_extent) / (2.0 * depth_half_extent),
                1.0);
}

void emit_diagnostic_ground_vertex() {
    const vec2 corners[6] = vec2[](
        vec2(-1.0, -1.0), vec2( 1.0, -1.0), vec2( 1.0,  1.0),
        vec2(-1.0, -1.0), vec2( 1.0,  1.0), vec2(-1.0,  1.0));
    vec2 xz = corners[uint(gl_VertexIndex) % 6u] * 5.0;
    float ground_y = -0.875 * pc.geometry0.x;
    vec3 object_m = vec3(xz.x, ground_y, xz.y);
    vec3 target_relative = object_m - vec3(0.0, pc.camera.w, 0.0);
    vec3 view = rotate_x(rotate_y(target_relative, -pc.camera.x), -pc.camera.y);
    view.z -= pc.camera.z;
    vec3 n = normalize(rotate_x(rotate_y(vec3(0.0, 1.0, 0.0), -pc.camera.x),
                                -pc.camera.y));
    float aspect = max(pc.render.x, 0.01);
    float fov = max(pc.render.y, 0.10);
    const float near_z = 0.03;
    const float far_z = 30.0;
    float f = 1.0 / tan(fov * 0.5);
    vec4 clip;
    clip.x = view.x * f / aspect;
    clip.y = view.y * f;
    clip.z = (far_z / (near_z - far_z)) * view.z +
             (far_z * near_z / (near_z - far_z));
    clip.w = -view.z;
    clip.xy = logical_to_vulkan_clip(clip.xy, pc.flags.z);
    gl_Position = clip;
    surface_position_m = object_m;
    view_normal = n;
    body_region = 201u;
    view_position_m = view;
}

void main() {
    if (ui_environment_pass()) {
        emit_ui_environment_vertex();
        return;
    }
    if (ground_pass()) {
        emit_diagnostic_ground_vertex();
        return;
    }

    uint mode = diagnostic_mode();
    bool joint_debug_mode = mode == 3u;

    // Region 255 is reserved by the debug merge tool for MakeHuman joint markers.
    // Hide those vertices before projection unless the explicit Skeleton toggle is active.
    if (in_region == 255u && !joint_debug_mode) {
        gl_Position = vec4(2.0, 2.0, 1.0, 1.0);
        surface_position_m = vec3(0.0);
        view_normal = vec3(0.0, 1.0, 0.0);
        body_region = 255u;
        view_position_m = vec3(0.0, 0.0, -1.0);
        return;
    }

    bool genome_mode = mode == 0u || joint_debug_mode;
    bool orthographic_mode = mode == 2u;

    vec3 raw_centered_m = (in_position - pc.center_units.xyz) * pc.center_units.w;
    vec3 object_m = raw_centered_m;
    vec3 n_object = normalize(in_normal);

    if (genome_mode) {
        float body_y01 = raw_centered_m.y / 1.75 + 0.5;
        AnatomyField weights = anatomy_field(body_y01);
        object_m = lsg_apply_face_field(anatomy_position(raw_centered_m, weights),
                                        raw_centered_m, weights.head);
        n_object = skin_rest_normal(raw_centered_m, in_normal);

        float t = anatomy_idle_time(pc.render.z);
        float breath = sin(character_state.body.z + 0.16 * sin(t * 0.31));
        float abdomen_weight = smooth_band(body_y01, 0.38, 0.45, 0.56, 0.64);
        float breath_width = 1.0 + breath * (weights.chest * 0.0035 + abdomen_weight * 0.0018);
        float breath_depth = 1.0 + breath * (weights.chest * 0.0070 + abdomen_weight * 0.0040);
        object_m.x *= breath_width;
        object_m.z *= breath_depth;
        n_object = normalize(n_object / vec3(breath_width, 1.0, breath_depth));

        object_m = apply_body_sway(apply_head_idle(object_m, weights.head, t), t);
        n_object = apply_head_idle_normal(n_object, weights.head, t);
    }

    if (shadow_pass()) {
        vec3 sun_direction = normalize(pc.camera.xyz);
        gl_Position = shadow_clip_from_world(
            object_m, sun_direction, focused_self_shadow_pass());
        surface_position_m = object_m;
        view_normal = n_object;
        body_region = in_region;
        view_position_m = object_m;
        return;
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

    if (orthographic_mode) {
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

    clip.xy = logical_to_vulkan_clip(clip.xy, pc.flags.z);
    gl_Position = clip;

    surface_position_m = object_m;
    view_normal = n;
    body_region = in_region;
    view_position_m = view;
}
