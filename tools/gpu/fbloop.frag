#version 450
// Reads the band to the left of this one, in the image that is being drawn, and adds 16 to red.
layout(set = 0, binding = 0) uniform sampler2D t;
layout(location = 0) out vec4 o;
void main() { o = texelFetch(t, ivec2(gl_FragCoord.xy) - ivec2(60, 0), 0) + vec4(16.0 / 255.0, 0, 0, 0); }
