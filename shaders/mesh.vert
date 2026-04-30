#version 330

layout(location = 0) in vec3 vertex;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 texCoord;

out vec3 vertex_es;       // position in eye space
out vec3 normal_es;       // normal  in eye space

out vec3 local_vertex;    // position in object/local space (pre-model)

uniform mat4 projection;
uniform mat4 view;
uniform mat4 model;
uniform mat3 normal_matrix;

void main() {
    vec4 pos_world = model * vec4(vertex, 1.0);
    vec4 pos_es = view * pos_world;

    // Eye-space quantities for Phong
    vertex_es = pos_es.xyz;
    normal_es = normalize(normal_matrix * normal);

    // Object-space position for cube ray-marching
    local_vertex = vertex;

    gl_Position = projection * pos_es;
}
