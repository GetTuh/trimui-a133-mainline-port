#version 450
#extension GL_EXT_samplerless_texture_functions : enable
layout(location = 0) in vec2 uv; layout(location = 0) out vec4 c; layout(set = 0, binding = 0) uniform sampler2D t; layout(set = 0, binding = 1) uniform U { vec4 v[16]; };
void main() { c = textureLod(t, uv, mod(floor(gl_FragCoord.x), 2.0) * 3.0 + mod(floor(gl_FragCoord.y), 2.0)); }
