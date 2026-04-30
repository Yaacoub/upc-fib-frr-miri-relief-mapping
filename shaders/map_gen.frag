#version 330 core

in vec3 normal_view_space;
in vec3 position_view_space;
in vec2 texcoord_frag;

layout (location = 0) out float out_height;
layout (location = 1) out vec3 out_normal;
layout (location = 2) out vec4 out_color;

uniform float near_plane;
uniform float far_plane;
uniform float depth_scale;

void main() {
    // View-space z is negative (looking down -Z) so negate it and remap to [0, 1] over [near, far].
    float linear_depth = (-position_view_space.z - near_plane) / (far_plane - near_plane);
    out_height = clamp(linear_depth * depth_scale, 0.0, 1.0);
    
    // Convert normals from [-1, 1] range to [0, 1] range to be safely stored in textures
    out_normal = normalize(normal_view_space) * 0.5 + 0.5;
    
    // Standard ambient object baseline color asset (RGB)
    out_color = vec4(0.75, 0.75, 0.75, 1.0);
}