#version 450
layout(location=0) in vec2 uv; layout(location=0) out vec4 o;
layout(set=0,binding=1) uniform U { vec4 u[16]; };
// Comparisons of two variables where one choice is zero, conditions that several selects share,
// ties, NaN and infinity, products with common factors, clamped and constant outputs.
void main(){
 vec2 p=floor(gl_FragCoord.xy);
 float x=mod(p.x,64.0)*0.0625-2.0, y=mod(p.y,64.0)*0.0625-2.0;
 float z=mod(p.x,3.0)-1.0;
 float n=(p.y>640.0)?sqrt(z):x;
 float i=(p.x>360.0)?y/z:y;
 float r=0.0,g=0.0,b=0.0;
 r+=(x<y)?0.0:1.0*x;
 g+=(x<y)?6.0*y:0.0;
 b+=(x<=y)?0.0:11.0*x;
 r+=(x<=y)?3.0*y:0.0;
 g+=(x>y)?0.0:8.0*x;
 b+=(x>y)?13.0*y:0.0;
 r+=(x>=y)?0.0:5.0*x;
 g+=(x>=y)?10.0*y:0.0;
 b+=(n<y)?0.0:2.0*x;
 r+=(n<y)?7.0*y:0.0;
 g+=(n<=y)?0.0:12.0*x;
 b+=(n<=y)?4.0*y:0.0;
 r+=(n>y)?0.0:9.0*x;
 g+=(n>y)?1.0*y:0.0;
 b+=(n>=y)?0.0:6.0*x;
 r+=(n>=y)?11.0*y:0.0;
 g+=(i<x)?0.0:3.0*x;
 b+=(i<x)?8.0*y:0.0;
 r+=(i<=x)?0.0:13.0*x;
 g+=(i<=x)?5.0*y:0.0;
 b+=(i>x)?0.0:10.0*x;
 r+=(i>x)?2.0*y:0.0;
 g+=(i>=x)?0.0:7.0*x;
 b+=(i>=x)?12.0*y:0.0;
 r+=(n<i)?0.0:4.0*x;
 g+=(n<i)?9.0*y:0.0;
 b+=(n<=i)?0.0:1.0*x;
 r+=(n<=i)?6.0*y:0.0;
 g+=(n>i)?0.0:11.0*x;
 b+=(n>i)?3.0*y:0.0;
 r+=(n>=i)?0.0:8.0*x;
 g+=(n>=i)?13.0*y:0.0;
 { bool q=(x<0.5)&&(x>0.0); r+=q?5.0*y:x; g+=q?0.0:6.0*x; b+=q?7.0:y; }
 { bool q=(x<0.5)&&(n>0.0); r+=q?10.0*y:x; g+=q?0.0:11.0*x; b+=q?12.0:y; }
 { bool q=(x<0.5)&&(i>0.0); r+=q?2.0*y:x; g+=q?0.0:3.0*x; b+=q?4.0:y; }
 { bool q=(x>=0.5)&&(x>0.0); r+=q?7.0*y:x; g+=q?0.0:8.0*x; b+=q?9.0:y; }
 { bool q=(x>=0.5)&&(n>0.0); r+=q?12.0*y:x; g+=q?0.0:13.0*x; b+=q?14.0:y; }
 { bool q=(x>=0.5)&&(i>0.0); r+=q?4.0*y:x; g+=q?0.0:5.0*x; b+=q?6.0:y; }
 { bool q=(y<-0.25)&&(x>0.0); r+=q?9.0*y:x; g+=q?0.0:10.0*x; b+=q?11.0:y; }
 { bool q=(y<-0.25)&&(n>0.0); r+=q?1.0*y:x; g+=q?0.0:2.0*x; b+=q?3.0:y; }
 { bool q=(y<-0.25)&&(i>0.0); r+=q?6.0*y:x; g+=q?0.0:7.0*x; b+=q?8.0:y; }
 { bool q=(y>=-0.25)&&(x>0.0); r+=q?11.0*y:x; g+=q?0.0:12.0*x; b+=q?13.0:y; }
 { bool q=(y>=-0.25)&&(n>0.0); r+=q?3.0*y:x; g+=q?0.0:4.0*x; b+=q?5.0:y; }
 { bool q=(y>=-0.25)&&(i>0.0); r+=q?8.0*y:x; g+=q?0.0:9.0*x; b+=q?10.0:y; }
 { bool q=(n<0.5)&&(x>0.0); r+=q?13.0*y:x; g+=q?0.0:14.0*x; b+=q?15.0:y; }
 { bool q=(n<0.5)&&(n>0.0); r+=q?5.0*y:x; g+=q?0.0:6.0*x; b+=q?7.0:y; }
 { bool q=(n<0.5)&&(i>0.0); r+=q?10.0*y:x; g+=q?0.0:11.0*x; b+=q?12.0:y; }
 { bool q=(n>=0.5)&&(x>0.0); r+=q?2.0*y:x; g+=q?0.0:3.0*x; b+=q?4.0:y; }
 { bool q=(n>=0.5)&&(n>0.0); r+=q?7.0*y:x; g+=q?0.0:8.0*x; b+=q?9.0:y; }
 { bool q=(n>=0.5)&&(i>0.0); r+=q?12.0*y:x; g+=q?0.0:13.0*x; b+=q?14.0:y; }
 { bool q=(i<0.0)&&(x>0.0); r+=q?4.0*y:x; g+=q?0.0:5.0*x; b+=q?6.0:y; }
 { bool q=(i<0.0)&&(n>0.0); r+=q?9.0*y:x; g+=q?0.0:10.0*x; b+=q?11.0:y; }
 { bool q=(i<0.0)&&(i>0.0); r+=q?1.0*y:x; g+=q?0.0:2.0*x; b+=q?3.0:y; }
 { bool q=(i>=0.0)&&(x>0.0); r+=q?6.0*y:x; g+=q?0.0:7.0*x; b+=q?8.0:y; }
 { bool q=(i>=0.0)&&(n>0.0); r+=q?11.0*y:x; g+=q?0.0:12.0*x; b+=q?13.0:y; }
 { bool q=(i>=0.0)&&(i>0.0); r+=q?3.0*y:x; g+=q?0.0:4.0*x; b+=q?5.0:y; }
 vec3 l=u[3].xyz*u[5].w*(x+2.0)+u[1].xyz*(y+2.0)*u[5].w;
 vec3 a=fract(vec3(r,g,b)*0.03125+l*0.0625);
 if(p.x<240.0) o=vec4(a,1.0);
 else if(p.x<480.0) o=vec4((x*y>0.5&&y>0.0)?0.75:0.0, r*0.1, 0.25, g*0.1);
 else o=vec4(l*0.1, (x>y)?1.0:0.5);
}
