#version 450
// Slow on purpose, ends up as the pushed colour.
layout(push_constant) uniform P { vec4 c; } p;
layout(location = 0) out vec4 o;
void main()
{
	vec2 v = gl_FragCoord.xy * 0.001;
	for (int i = 0; i < 40; i++) v = sin(v * 1.7 + v.yx);
	o = p.c + vec4(clamp(v.x, 0.0, 1.0)) * 1e-6;
}
