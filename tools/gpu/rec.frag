#version 450
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;
layout(set = 0, binding = 0) uniform Dyn { vec4 a; vec4 pad[9]; vec4 b; } d;
layout(set = 1, binding = 0) uniform sampler2D t;
layout(push_constant) uniform P { vec4 off; vec4 col; mat4 m; } p;
void main() { color = texture(t, uv) * d.b + p.col; }
