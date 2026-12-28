#version 450
/* Texture minified 16:1 in y only: anisotropic filtering has to average many texels. */
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 c;
layout(set = 0, binding = 0) uniform sampler2D t;
void main() { c = textureGrad(t, uv, vec2(1.0 / 256.0, 0.0), vec2(0.0, 16.0 / 256.0)); }
