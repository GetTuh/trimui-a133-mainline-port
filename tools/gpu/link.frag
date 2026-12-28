#version 450
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 c;
layout(set = 0, binding = 0) uniform sampler2D t;
layout(set = 0, binding = 1) uniform U { vec4 off; } u;
void main()
{
	c = texture(t, uv * 0.25 + u.off.xy);
}
