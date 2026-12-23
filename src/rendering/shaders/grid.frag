#version 330 core
in vec2 uv;
out vec4 result;
uniform mat4 inverseMvp, mvp, model;
uniform vec3 background, planeColor, gridColor;
uniform vec2 ground;
void main(){
    vec4 a=inverseMvp*vec4(uv*2.-1.,-1.,1.);
    vec4 b=inverseMvp*vec4(uv*2.-1.,1.,1.);
    vec3 origin=a.xyz/a.w, d=b.xyz/b.w-origin;
    vec3 world=(model*vec4(origin,1.)).xyz, dir=mat3(model)*d;
    if(abs(dir.y)<1e-6)discard;
    float t=(ground.x-world.y)/dir.y;
    if(t<=0.||t>=1.)discard;
    vec3 p=world+t*dir;
    vec2 cell=p.xz/ground.y;
    vec2 edge=abs(fract(cell+.5)-.5);
    vec2 width=clamp(fwidth(cell)*.5,.008,.5);
    vec2 coverage=(1.-smoothstep(.017-width,.017+width,edge))*min(vec2(1),.034/width);
    float line=max(coverage.x,coverage.y);
    float fade=smoothstep(12.,40.,length(cell));
    result=vec4(mix(mix(planeColor,gridColor,line),background,fade),1.);
    vec4 clip=mvp*vec4(origin+t*d,1.);
    gl_FragDepth=.5+.5*clip.z/clip.w;
}
