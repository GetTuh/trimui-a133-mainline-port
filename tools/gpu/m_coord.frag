#version 450
layout(location=0) in vec2 uv; layout(location=1) flat in vec4 fl; layout(location=2) in vec3 n; layout(location=0) out vec4 c;
layout(set=0,binding=0) uniform sampler2D tex; layout(set=0,binding=1) uniform U { vec4 u[16]; };
void main(){ c=vec4(fract(gl_FragCoord.xy/16.0),gl_FrontFacing?1.0:0.0,0.5); }
