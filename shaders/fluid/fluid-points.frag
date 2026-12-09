#version 460 core

out vec4 frag_color;

uniform vec3 u_color;

void main() {
    vec2 c = gl_PointCoord * 2.0 - 1.0;
    float r2 = dot(c, c);
    if (r2 > 1.0) discard;

    vec3 n = vec3(c.x, -c.y, sqrt(1.0 - r2));
    float diffuse = max(dot(n, normalize(vec3(0.3, 0.5, 1.0))), 0.0);
    frag_color = vec4(u_color * (0.2 + 0.8 * diffuse), 1.0f);
}
