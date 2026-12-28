#version 450
// 60x90 grid with uneven triangles, see vkfs mesh=60x90
layout(location=0) out vec2 uv; layout(location=1) flat out vec4 fl; layout(location=2) out vec3 n;
void main(){
int c=gl_VertexIndex%61, r=gl_VertexIndex/61; vec2 p=vec2(c,r)/vec2(60,90);
vec2 j=(fract(sin(vec2(gl_VertexIndex*12.9898,gl_VertexIndex*78.233))*43758.5453)-0.5)*vec2(0.9/60,0.9/90);
if(c>0&&c<60&&r>0&&r<90) p+=j;
gl_Position=vec4(p*2.0-1.0,0.5,1.0+0.3*p.x); gl_Position.xyz*=gl_Position.w; uv=p;
fl=fract(vec4(gl_VertexIndex*0.137,gl_VertexIndex*0.317,gl_VertexIndex*0.713,1.0)); n=normalize(vec3(j*60.0,0.5));
}
