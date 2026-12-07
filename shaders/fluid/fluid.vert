/***************************************************************************************************
 * @file  position_and_normal.vert
 * @brief Vertex shader that handles 2 vertex attributes: positions and normals
 **************************************************************************************************/

#version 460 core

layout(location = 0) in vec3 a_position;

layout(location = 1) in vec3 a_pos;
layout(location = 2) in vec3 a_vel;
layout(location = 3) in vec3 a_vel_half;
layout(location = 4) in vec3 a_force;
layout(location = 5) in vec3 a_acceleration;
layout(location = 6) in float a_mass;
layout(location = 7) in float a_density;

out vec3 v_position;
out vec3 v_normal;
out vec3 v_color;

uniform mat4 u_vp_matrix;
uniform float u_radius;

void main() {
    vec4 pos = vec4(u_radius * a_position + a_pos, 1.0f);

    gl_Position = u_vp_matrix * pos;

    v_position = pos.xyz;
    v_normal = normalize(a_position);
    // v_color = vec3((a_density - 988.0f) / (1030.0f - 988.0f), 0.0f, 1.0f);
    v_color = vec3(0, 0, 1);
}
