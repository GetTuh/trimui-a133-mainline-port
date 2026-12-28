#version 450
layout(location = 0) out vec2 uv;
layout(location = 1) flat out float vs_val;
layout(set = 0, binding = 0) uniform Dyn { vec4 a; vec4 pad[9]; vec4 b; } d;
void main() {
    vec2 p = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    uv = p;
    vs_val = d.b.y;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
