#version 450
layout(location = 0) in vec2 pos;
layout(location = 0) out vec2 uv;
layout(set = 0, binding = 0) uniform Dyn { vec4 a; vec4 pad[9]; vec4 b; } d;
layout(push_constant) uniform P { vec4 off; vec4 col; mat4 m; } p;
void main() {
    uv = pos;
    gl_Position = p.m * vec4(pos * 0.1 + d.a.xy + p.off.xy, 0.0, 1.0);
}
