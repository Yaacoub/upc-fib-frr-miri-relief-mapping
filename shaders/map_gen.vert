#version 330

layout(location = 0) in vec3 vertex;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 texCoord;

out vec3 position_view_space;
out vec3 normal_view_space;
out vec2 texcoord_frag;

uniform mat4 projection;
uniform mat4 view;
uniform mat4 model;
uniform mat3 normal_matrix;

void main() {
    vec4 position = view * model * vec4(vertex, 1.0);
    position_view_space = position.xyz;
    normal_view_space = normalize(normal_matrix * normal);
    texcoord_frag = texCoord;
    gl_Position = projection * position;
}
