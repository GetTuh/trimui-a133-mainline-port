#version 450
layout(location = 0) in vec2 uv;
layout(location = 1) flat in float vs_val;
layout(location = 0) out vec4 color;
layout(set = 0, binding = 0) uniform Dyn { vec4 a; vec4 pad[9]; vec4 b; vec4 pad2[245]; vec4 far; } d;
layout(set = 0, binding = 1) uniform Stat { vec4 a; vec4 pad[9]; vec4 b; } s;
void main() {
    color = vec4(d.a.x, d.b.y, s.a.x, vs_val);
    if (uv.x > 5.0) /* never true; reads past the bound range */
        color = d.far;
}
