#version 460 core

layout(location = 0) in vec3 a_pos;

out vec3 v_position;

uniform mat4 u_view;
uniform mat4 u_proj;
uniform float u_radius;
uniform int u_viewport_height;

void main() {
    vec4 vp = u_view * vec4(a_pos, 1.0f);
    gl_Position = u_proj * vp;
    gl_PointSize = u_radius * u_viewport_height * u_proj[1][1] / gl_Position.w;
    v_position = a_pos;
}
