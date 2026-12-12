#version 460 core

in vec3 v_position;
out vec4 frag_color;

uniform vec3 u_color;
uniform vec3 u_light_pos;

void main() {
    vec2 point_coord = gl_PointCoord * 2.0f - 1.0f;
    float radius_sqr = dot(point_coord, point_coord);
    if (radius_sqr > 1.0f) {
        discard;
    }

    vec3 normal = normalize(vec3(point_coord.x, -point_coord.y, sqrt(1.0f - radius_sqr)));
    float diffuse = max(dot(normal, normalize(u_light_pos - v_position)), 0.0f);
    frag_color = vec4(u_color * (0.2f + 0.8f * diffuse), 1.0f);
}
