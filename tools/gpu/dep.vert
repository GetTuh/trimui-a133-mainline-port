#version 450
// Draws the whole target with the colour that the vertex shader reads from a texture.
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(location = 0) flat out vec4 col;
void main()
{
	col = texelFetch(tex, ivec2(1000, 1000), 0);
	gl_Position = vec4(vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2) * 2.0 - 1.0, 0.0, 1.0);
}
