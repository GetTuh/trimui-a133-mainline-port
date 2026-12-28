#version 450
layout(location=0) in vec2 uv; layout(location=1) flat in vec4 fl; layout(location=2) in vec3 n; layout(location=0) out vec4 c;
layout(set=0,binding=0) uniform sampler2D tex; layout(set=0,binding=1) uniform U { vec4 u[16]; };
void main(){ if(n.x>0.2) discard; c=vec4(uv,n.y*0.5+0.5,0.5); }
