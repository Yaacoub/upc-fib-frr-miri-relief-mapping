#version 330

in vec3 vertex_es;      // Fragment position in eye space
in vec3 normal_es;      // Fragment normal in eye space
in vec3 local_vertex;   // Fragment position in object/local space

out vec4 fragColor;

uniform mat4 projection;
uniform mat4 view;
uniform mat4 model;
uniform mat3 normal_matrix;
uniform bool show_original;

uniform vec3 light_world;

uniform vec3 cam_pos_obj;

uniform vec3 box_center;
uniform float box_half_size;
uniform int linear_steps;
uniform int binary_steps;
uniform int search_mode;
uniform bool show_error;

uniform sampler2DArray relief_color_array;
uniform sampler2DArray relief_normal_array;
uniform sampler2DArray relief_height_array;

vec4 phong(vec3 pos_es, vec3 n_es, vec3 base_color) {
    float Ka = 1.0;
    float Kd = 1.0;
    float Ks = 0.5;
    float shininess = 16.0;

    vec3 ambientLight = vec3(0.1);
    vec3 lightColor   = vec3(1.0);

    // Transform light to eye space
    vec3 L = normalize((view * vec4(light_world, 1.0)).xyz - pos_es);
    vec3 N = normalize(n_es);
    vec3 V = normalize(-pos_es);
    vec3 R = reflect(-L, N);

    vec3 A = Ka * ambientLight * base_color;
    vec3 D = Kd * max(dot(N, L), 0.0) * lightColor * base_color;
    vec3 S = Ks * pow(max(dot(V, R), 0.0), shininess) * lightColor;

    vec3 linear_color = A + D + S;
    // Gamma correction
    vec3 out_color = pow(max(linear_color, vec3(0.0)), vec3(1.0 / 2.2));
    return vec4(out_color, 1.0);
}

void main() {
    if (show_original) {
        // Linearize the raw color so it matches the gamma pipeline
        vec3 base_color = pow(vec3(0.75, 0.75, 0.75), vec3(2.2));
        fragColor = phong(vertex_es, normal_es, base_color);
        gl_FragDepth = gl_FragCoord.z; // Assign standard depth to stop flickering noise
        return;
    }
    
    
    // Reconstruct ray in object/local space
    // ========================================
    vec3 local_pos = local_vertex - box_center;
    vec3 local_cam = cam_pos_obj  - box_center;

    vec3 view_dir  = normalize(local_pos - local_cam);
    vec3 abs_dir = abs(local_pos / box_half_size);


    // Dominant cube face + UV + tangent-space ray direction
    // ========================================
    int face_index = 0;
    vec2 uv = vec2(0.0);
    vec3 vdt = vec3(0.0); // ray direction in (U, V, depth) face space

    if (abs_dir.x >= abs_dir.y && abs_dir.x >= abs_dir.z) {
        if (local_pos.x > 0.0) {
            // face 0 (+X): right=-Z, up=+Y, depth=+X (looking -X from +X)
            face_index = 0;
            uv  = vec2(-local_pos.z,  local_pos.y);
            vdt = vec3(-view_dir.z,   view_dir.y, -view_dir.x);
        } else {
            // face 1 (-X): right=+Z, up=+Y, depth=-X (looking +X from -X)
            face_index = 1;
            uv  = vec2( local_pos.z,  local_pos.y);
            vdt = vec3( view_dir.z,   view_dir.y,  view_dir.x);
        }
    } else if (abs_dir.y >= abs_dir.x && abs_dir.y >= abs_dir.z) {
        if (local_pos.y > 0.0) {
            // face 2 (+Y): right=+X, up=-Z, depth=+Y (looking -Y from +Y, worldUp=(0,0,-1))
            face_index = 2;
            uv  = vec2( local_pos.x, -local_pos.z);
            vdt = vec3( view_dir.x,  -view_dir.z, -view_dir.y);
        } else {
            // face 3 (-Y): right=+X, up=+Z, depth=-Y (looking +Y from -Y, worldUp=(0,0,1))
            face_index = 3;
            uv  = vec2( local_pos.x,  local_pos.z);
            vdt = vec3( view_dir.x,   view_dir.z,  view_dir.y);
        }
    } else {
        if (local_pos.z > 0.0) {
            // face 4 (+Z): right=+X, up=+Y, depth=+Z (looking -Z from +Z)
            face_index = 4;
            uv  = vec2( local_pos.x,  local_pos.y);
            vdt = vec3( view_dir.x,   view_dir.y, -view_dir.z);
        } else {
            // face 5 (-Z): right=-X, up=+Y, depth=-Z (looking +Z from -Z)
            face_index = 5;
            uv  = vec2(-local_pos.x,  local_pos.y);
            vdt = vec3(-view_dir.x,   view_dir.y,  view_dir.z);
        }
    }

    // Discard if ray goes away from the face
    if (vdt.z <= 0.0) discard;

    // Normalize UVs to [0, 1]
    uv = (uv / box_half_size) * 0.5 + 0.5;


    // Ray-march
    // ========================================
    // search_vector.xy = UV shift per unit depth, search_vector.z = depth step
    vec3 search_vector = vdt / vdt.z; // Normalise so depth step = 1/N
    vec3 step_size = search_vector / float(linear_steps);
    vec3 current_ray = vec3(uv, 0.0);

    float map_depth = 1.0;

    // Status flags for error visualisation
    bool out_of_bounds = false;
    bool no_hit = true;

    // Linear search
    // ========================================
    for (int i = 0; i < linear_steps; i++) {
        current_ray += step_size;

        if (current_ray.x < 0.0 || current_ray.x > 1.0 ||
            current_ray.y < 0.0 || current_ray.y > 1.0 ||
            current_ray.z >= 1.0) {
            out_of_bounds = true;
            break;
        }

        map_depth = texture(relief_height_array, vec3(current_ray.xy, float(face_index))).r;
        if (current_ray.z >= map_depth) {
            no_hit = false;
            break;
        }
    }

    // Binary search
    // ========================================
    if (search_mode == 1 && !out_of_bounds && !no_hit) {
        vec3 prev_ray = current_ray - step_size;
        for (int b = 0; b < binary_steps; b++) {
            vec3  mid_ray   = (prev_ray + current_ray) * 0.5;
            float mid_depth = texture(relief_height_array, vec3(mid_ray.xy, float(face_index))).r;
            if (mid_ray.z < mid_depth) prev_ray    = mid_ray;
            else                       current_ray = mid_ray;
        }
    }


    // Sample colour and process visibility flags
    // ========================================
    vec3 uvw = vec3(current_ray.xy, float(face_index));
    vec4 tex_color = texture(relief_color_array, uvw);
    bool alpha_miss = (tex_color.a <= 0.99);


    // Discard invalid / empty space fragments cleanly
    // ========================================
    if (out_of_bounds || no_hit || alpha_miss) {
        discard;
    }


    // Correct gl_FragDepth so depth-buffer / silhouette is accurate
    // ========================================
    float hit_dist = current_ray.z * (2.0 * box_half_size) / vdt.z;
    vec3 hit_obj = local_vertex + view_dir * hit_dist;
    vec4 hit_clip = projection * view * model * vec4(hit_obj, 1.0);
    gl_FragDepth = (hit_clip.z / hit_clip.w) * 0.5 + 0.5;


    // Error visualisation mode (excess overshoot error)
    // ========================================
    if (show_error) {
        float overshoot = max(current_ray.z - map_depth, 0.0);
        float t = clamp(overshoot * float(linear_steps), 0.0, 1.0);
        fragColor = vec4(t, 1.0 - t, 0.0, 1.0); // red = excess overshoot, green = clean
        return;
    }


    // Reconstruct positions and normals for shading
    // ========================================
    vec3 hit_es = (view * model * vec4(hit_obj, 1.0)).xyz;


    // Reconstruct normal in eye space
    // ========================================
    vec3 sn = texture(relief_normal_array, uvw).rgb * 2.0 - 1.0;

    vec3 obj_normal;
    if      (face_index == 0) obj_normal = vec3( sn.z,  sn.y, -sn.x);
    else if (face_index == 1) obj_normal = vec3(-sn.z,  sn.y,  sn.x);
    else if (face_index == 2) obj_normal = vec3( sn.x,  sn.z, -sn.y);
    else if (face_index == 3) obj_normal = vec3( sn.x, -sn.z,  sn.y);
    else if (face_index == 4) obj_normal = vec3( sn.x,  sn.y,  sn.z);
    else                      obj_normal = vec3(-sn.x,  sn.y, -sn.z);

    vec3 n_es = normalize(normal_matrix * obj_normal);


    // Phong shading
    // ========================================
    vec3 base_color = pow(tex_color.rgb, vec3(2.2));
    fragColor = phong(hit_es, n_es, base_color);
}
