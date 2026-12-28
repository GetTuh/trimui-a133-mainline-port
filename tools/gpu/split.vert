#version 450
layout(push_constant) uniform P { layout(offset = 16) vec4 v; }; // mode, depth, x0, x1
void main()
{
	int c = gl_VertexIndex % 3, t = gl_VertexIndex / 3;
	if (v.x == 0.0) {
		vec2 q = t == 0 ? vec2(c & 1, c >> 1) : vec2(1 - (c & 1), 1 - (c >> 1));
		gl_Position = vec4(mix(v.z, v.w, q.x), q.y * 2.0 - 1.0, v.y, 1.0);
	} else {
		// a grid of 2x2 pixel cells in the right half, layer by layer
		int cell = t % (120 * 136);
		vec2 p = vec2(240 + 2 * (cell % 120), 2 * (cell / 120)) + vec2(c == 1 ? 1.9 : 0.0, c == 2 ? 1.9 : 0.0);
		gl_Position = vec4(p / vec2(240.0, 136.0) - 1.0, v.y, 1.0);
	}
}
