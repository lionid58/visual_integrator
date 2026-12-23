#version 330 core
in vec2 uv;
out vec4 result;
uniform samplerBuffer nodes, vertices;
uniform usamplerBuffer faces;
uniform mat4 inverseMvp, mvp;
uniform vec3 eye, front, background, sun, lamp, lights[3], color;
uniform vec2 cone;
uniform float ambient, reflection, ior, transmission, absorption;
uniform int nodeCount, maxDepth, material;
uniform bool shadows, showGrid;
uniform mat4 model;
uniform vec3 planeColor, gridColor;
uniform vec2 ground;
uniform float pixelAngle;

const int METAL=0, GLASS=1;
const float INF=1e30;
struct Ray { vec3 origin, dir, weight; bool inside; int depth; };
struct Hit { float t; vec3 normal, geom; };
float bias;
float peak(vec3 v){return max(v.x,max(v.y,v.z));}
vec3 point(int i){return texelFetch(vertices,2*i).xyz;}
vec3 normal(int i){return texelFetch(vertices,2*i+1).xyz;}

// Stackless preorder BVH. A box miss skips both children.
bool intersect(vec3 o, vec3 d, float limit, bool anyHit, out Hit hit){
    vec3 inv = mix(vec3(-1),vec3(1),greaterThanEqual(d,vec3(0)))/max(abs(d),vec3(1e-25));
    hit.t=limit;
    ivec3 best=ivec3(-1);
    vec3 bary;
    for(int i=0;i<nodeCount;){
        vec4 a=texelFetch(nodes,i), b=texelFetch(nodes,i+1);
        vec3 t0=(a.xyz-bias-o)*inv, t1=(b.xyz+bias-o)*inv;
        if(max(0.,peak(min(t0,t1)))>min(hit.t,-peak(-max(t0,t1)))){
            i=int(a.w);
            continue;
        }
        int count=int(texelFetch(nodes,i+2).x);
        for(int j=0;j<count;j++){
            ivec3 f=ivec3(texelFetch(faces,int(b.w)+j).xyz);
            vec3 p=point(f.x), e=point(f.y)-p, g=point(f.z)-p;
            vec3 h=cross(d,g), s=o-p, q=cross(s,e);
            float det=dot(e,h);
            if(abs(det)<1e-20)continue;
            vec3 uvt=vec3(dot(s,h),dot(d,q),dot(g,q))/det;
            if(min(uvt.x,uvt.y)<-1e-6||uvt.x+uvt.y>1.000001||
               uvt.z<=bias*.25||uvt.z>=hit.t)continue;
            if(anyHit)return true;
            hit.t=uvt.z;
            best=f;
            bary=vec3(1.-uvt.x-uvt.y,uvt.xy);
        }
        i+=3;
    }
    if(best.x<0)return false;
    vec3 n=normal(best.x)*bary.x+normal(best.y)*bary.y+normal(best.z)*bary.z;
    vec3 p=point(best.x);
    hit.geom=normalize(cross(point(best.y)-p,point(best.z)-p));
    hit.normal=dot(n,n)>1e-12?normalize(n):hit.geom;
    return true;
}

vec3 lighting(vec3 p,vec3 n,vec3 ng,vec3 view){
    vec3 diffuse=color*(material==GLASS?1.-transmission:1.-reflection);
    vec3 value=ambient*diffuse;
    // The ambient source also lights the grazing edges of a polished surface.
    float rim=pow(1.-clamp(dot(n,view),0.,1.),4.);
    value+=ambient*reflection*rim*color;
    for(int i=0;i<3;i++){
        if(peak(lights[i])==0.)continue;
        vec3 delta=i==0?sun:(i==1?lamp:eye)-p;
        float dist=max(length(delta),1e-6);
        vec3 l=delta/dist;
        float cosine=dot(l,n);
        if(cosine<=0.)continue;
        float amount=i==0?1.:1./(1.+.09*dist+.032*dist*dist);
        if(i==2)amount*=clamp((dot(-front,l)-cone.y)/max(1e-6,cone.x-cone.y),0.,1.);
        Hit blocker;
        if(shadows&&intersect(p+ng*bias,l,i==0?INF:dist-bias,true,blocker))
            amount*=material==GLASS?transmission*transmission:0.;
        float spec=pow(max(0.,dot(reflect(-l,n),view)),material==METAL?36.:material==GLASS?96.:12.);
        vec3 tint=material==METAL?color:vec3(1.);
        value+=amount*lights[i]*(cosine*diffuse+spec*reflection*tint);
    }
    return value;
}

void main(){
    vec4 nearP=inverseMvp*vec4(uv*2.-1.,-1.,1.);
    vec4 farP=inverseMvp*vec4(uv*2.-1.,1.,1.);
    vec3 start=nearP.xyz/nearP.w;
    float limit=length(farP.xyz/farP.w-start);
    bias=nodeCount==0?1e-5:max(1e-6,peak(texelFetch(nodes,1).xyz-texelFetch(nodes,0).xyz)*2e-6);
    // The background is specified in display RGB. Accumulate in linear space.
    vec3 sky=pow(background,vec3(2.2));
    // Depth-first traversal stores at most one sibling per bounce.
    Ray pending[10];
    pending[0]=Ray(start,normalize(start-eye),vec3(1),false,0);
    int size=1;
    vec3 sum=vec3(0);
    gl_FragDepth=1.;
    while(size>0){
        Ray ray=pending[--size];
        Hit hit;
        float farT=ray.depth==0?limit:INF;
        vec3 world=mat3(model)*ray.origin, dir=mat3(model)*ray.dir;
        float planeT=showGrid&&abs(dir.y)>1e-6?(ground.x-world.y)/dir.y:INF;
        if(planeT<=bias)planeT=INF;
        if(!intersect(ray.origin,ray.dir,min(farT,planeT),false,hit)){
            if(planeT<farT){
                vec3 pos=ray.origin+planeT*ray.dir;
                vec2 cell=(world+planeT*dir).xz/ground.y;
                vec2 edge=abs(fract(cell+.5)-.5);
                // Project the pixel footprint onto each grid axis at grazing angles.
                vec2 width=pixelAngle*planeT/ground.y*sqrt(1.+dir.xz*dir.xz/(dir.y*dir.y));
                width=clamp(width,.008,.5);
                vec2 coverage=(1.-smoothstep(.017-width,.017+width,edge))*min(vec2(1),.034/width);
                float line=max(coverage.x,coverage.y);
                float fade=smoothstep(12.,40.,length(cell));
                vec3 base=pow(mix(planeColor,gridColor,line),vec3(2.2));
                vec3 up=transpose(mat3(model))[1];
                float total=0.,blocked=0.;
                for(int i=0;i<3&&shadows;i++){
                    if(peak(lights[i])==0.)continue;
                    vec3 delta=i==0?sun:(i==1?lamp:eye)-pos;
                    float dist=max(length(delta),1e-6);
                    vec3 l=delta/dist;
                    float weight=peak(lights[i])*max(dot(up,l),0.);
                    if(i>0)weight/=1.+.09*dist+.032*dist*dist;
                    if(i==2)weight*=clamp((dot(-front,l)-cone.y)/max(1e-6,cone.x-cone.y),0.,1.);
                    total+=weight;
                    if(weight>0.&&intersect(pos+up*bias,l,i==0?INF:dist-bias,true,hit))
                        blocked+=weight*(material==GLASS?1.-transmission*transmission:1.);
                }
                base*=1.-.8*blocked/(total+ambient+.001);
                sum+=ray.weight*mix(base,sky,fade);
                if(ray.depth==0){
                    vec4 clip=mvp*vec4(pos,1);
                    gl_FragDepth=.5+.5*clip.z/clip.w;
                }
            }else sum+=ray.weight*sky;
            continue;
        }
        vec3 p=ray.origin+ray.dir*hit.t;
        if(ray.depth==0){
            vec4 clip=mvp*vec4(p,1);
            gl_FragDepth=.5+.5*clip.z/clip.w;
            // The graph and its base can have reversed winding below zero.
            // Check both sides along the local height axis for a camera inside the solid.
            if(material==GLASS && all(greaterThan(start,texelFetch(nodes,0).xyz))
               && all(lessThan(start,texelFetch(nodes,1).xyz))){
                Hit test;
                ray.inside=intersect(start,vec3(0,1,0),INF,true,test)
                        && intersect(start,vec3(0,-1,0),INF,true,test);
            }
        }
        vec3 ng=faceforward(hit.geom,ray.dir,hit.geom);
        vec3 n=faceforward(hit.normal,ray.dir,hit.normal);
        vec3 r=reflect(ray.dir,n);
        if(dot(r,ng)<=0.){n=ng;r=reflect(ray.dir,n);}
        if(ray.inside)ray.weight*=exp(-absorption*(1.-color)*hit.t);
        sum+=ray.weight*lighting(p,n,ng,-ray.dir);
        vec3 rw=ray.weight*reflection*color;
        if(material==GLASS){
            float eta=ray.inside?ior:1./ior;
            vec3 t=refract(ray.dir,n,eta);
            if(dot(t,ng)>0.)t=refract(ray.dir,ng,eta);
            float f0=(ior-1.)/(ior+1.);
            float fresnel=dot(t,t)<.5?1.:reflection*mix(f0*f0,1.,pow(clamp(1.+dot(n,ray.dir),0.,1.),5.));
            rw=ray.weight*fresnel;
            vec3 tw=ray.weight*(1.-fresnel)*transmission;
            if(ray.depth>=maxDepth)sum+=tw*sky;
            else if(peak(tw)>.001)pending[size++]=Ray(p-ng*bias,t,tw,!ray.inside,ray.depth+1);
        }
        if(ray.depth>=maxDepth)sum+=rw*sky;
        else if(peak(rw)>.001)pending[size++]=Ray(p+ng*bias,r,rw,ray.inside,ray.depth+1);
    }
    result=vec4(pow(max(sum,vec3(0)),vec3(1./2.2)),1);
}
