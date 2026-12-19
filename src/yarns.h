#pragma once
#include <random>
#include <array>
#include <cstdint>
#include <numeric>

struct vec3 {
    float x,y,z;
    vec3(float a=0,float b=0,float c=0):x(a),y(b),z(c){}
    vec3 operator+(vec3 a) const { return {x+a.x,y+a.y,z+a.z}; }
    vec3 operator-(vec3 a) const { return {x-a.x,y-a.y,z-a.z}; }
    vec3 operator*(float v) const { return {x*v,y*v,z*v}; }
};
float dot(vec3 a,vec3 b){ return a.x*b.x+a.y*b.y+a.z*b.z; }
vec3 cross(vec3 a,vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
float length(vec3 a){return sqrtf(dot(a,a));}
vec3 unit(vec3 a){return a*(1.f/max(1.e-8f,length(a)));}
float smoothstep(float a,float b,float x){
    float t=clamp((x-a)/(b-a),0.f,1.f);
    return t*t*(3.f-2.f*t);
}
#define atan(y,x) atan2f(y,x)
#include "../shaders/scatter.glsl"
#undef atan

struct Vertex {
    vec3 p,normal,tangent;
    float arc,along,span,dye;
    float azX,azZ,limit,opacity;
};
struct Mesh {
    vector<Vertex> vertices;
    vector<unsigned> indices,coarse;
    vector<Vertex> hairs;
};
constexpr float tau=2*PI;
constexpr int sides=16;
struct Segment { float count,offset,sign; };
struct Material {
    float width,tilt,kappa,alpha,beta,smoothing,bandWidth,psi,weight[2];
};
Material mat;
float yarnWidth(){return mode==3?.31f+.155f*param[5]:.71f+.34f*param[5];}
constexpr int knitCols=36, wovenCols=68;
float pitch(){return 2.f/(mode==3?knitCols:wovenCols);}
float inclination(float count){
    return mode==3?1.22f:clamp(.83f/sqrtf(count),.16f,.8f);
}
bool lifted(int row,int column){
    return cells[(row+128)%n][(column+128)%n];
}
// Floats can continue across either boundary of the repeat.
Segment run(int line,int i,bool warp){
    auto top=[&](int j){return warp?lifted(-j-1,line):!lifted(-line-1,j);};
    bool up=top(i);
    int a=0,b=0;
    while(a<n-1 && top(i-a-1)==up)++a;
    while(a+b<n-1 && top(i+b+1)==up)++b;
    if(a+b+1==n) a=(i+64)%n;
    return {float(a+b+1),float(a),up?1.f:-1.f};
}

// Integrate both cosine-weighted hemispheres and float coordinates.
// The resonant dimension integrates to 1 analytically; sample the other.
float reflectance(float span,float tilt){
    auto radical=[](int index,int base){
        float v=0,step=1.f/base;
        while(index){ v+=(index%base)*step; index/=base; step/=base; }
        return v;
    };
    auto hemi=[](float a,float b){
        float r=sqrtf(a);
        return vec3(r*cosf(tau*b),r*sinf(tau*b),sqrtf(1-a));
    };
    double total=0;
    constexpr int samples=8192;
    for(int i=1;i<=samples;i++){
        float p=radical(i,11)-.5f;
        total+=scattering(hemi(radical(i,2),radical(i,3)),hemi(radical(i,5),radical(i,7)),
            p,p,mat.width,span,tilt,mat.kappa,mat.psi,mat.alpha,mat.beta,mat.smoothing,mat.bandWidth,-1);
    }
    return float(PI*total/samples);
}
void calibrate(){
    mat={yarnWidth(),inclination(1),mode==2?.11f:.035f,.045f,3.3f,.16f,.29f,
         param[3]<.005f?0.f:.08f+.74f*param[3],{0,0}};
    if(mode==3){
        mat.weight[0]=mat.weight[1]=1.f/max(.000001f,reflectance(.88f,mat.tilt));
        return;
    }
    int count[2][33]={},area[2]={};
    for(int i=0;i<n;i++)for(int j=0;j<n;j++)for(int k=0;k<2;k++){
        auto s=run(i,j,k==0);
        if(s.sign>0){++count[k][int(s.count)];++area[k];}
    }
    float integral=0;
    for(int i=1;i<=n;i++){
        if(count[0][i]+count[1][i]==0)continue;
        float e=reflectance(float(i),inclination(float(i)));
        for(int k=0;k<2;k++)integral+=e*count[k][i]/max(1,area[k]);
    }
    for(int k=0;k<2;k++)mat.weight[k]=float(n*n)/max(1,area[k])/max(integral,1.e-6f);
}

struct Ring {
    vec3 c,t,across,up;
    float radius,depth,arc,along,span,limit,dye;
    Vertex at(float angle,float lift=0)const{
        float x=sinf(angle),z=cosf(angle);
        vec3 normal=unit(across*(x*depth)+up*(z*radius));
        vec3 p=c+across*(radius*x)+up*(depth*z)+normal*lift;
        return {p,normal,t,arc,along,span,dye,x,z,limit,1};
    }
};
Mesh weave(){
    const bool knit=mode==3;
    const int cols=knit?knitCols:wovenCols,rows=knit?42:64;
    const int steps=knit?40:8;
    const float cell=pitch();
    Mesh mesh;
    size_t rings=(knit?1:2)*rows*cols*(steps+1);
    mesh.vertices.reserve(rings*sides);
    mesh.indices.reserve(rings*sides*6);
    mesh.coarse.reserve(rings*sides*6/4);
    mesh.hairs.reserve((knit?24:8)*14*rows*cols);
    mt19937 rng(20917);
    auto rnd=[&](){return float(rng()>>8)*(1.f/16777216);};
    auto makeLine=[&](int line,bool warp,int count){
        float arc=rnd()*4.f,seed=rnd()*tau;
        const float course=.805f;
        auto center=[&](float s){
            float jitter=.021f*sinf(s*2.13f+seed)+.014f*cosf(s*4.36f-seed);
            if(knit){
                // Plain-knit sinusoidal course (Crane 2023), in stitch units.
                float v=tau*s;
                return vec3(s+.178f*sinf(2*v)+jitter,
                    (line+.5f)*course-.755f*cosf(v)+.018f*sinf(3*s+seed),
                    -.258f*cosf(2*v)+.014f*cosf(4*s+seed));
            }
            int j=int(floorf(s-.5f));
            float f=s-.5f-j;
            auto height=[&](int k){
                bool up=warp?lifted(-k-1,line):!lifted(-line-1,k);
                return up?.243f:-.243f;
            };
            float z=height(j)+(height(j+1)-height(j))*.5f*(1-cosf(PI*f))+.012f*sinf(s*2+seed);
            float lateral=line+.5f+jitter;
            return warp?vec3(lateral,s,z):vec3(s,lateral,z);
        };
        vec3 previous=center(0);
        for(int i=0;i<count;i++){
            Segment seg=knit?Segment{.88f,0,1}:run(line,i,warp);
            float tilt=inclination(seg.count);
            float dye=(knit?lifted(-line-1,i):warp)?0.f:1.f;
            unsigned base=unsigned(mesh.vertices.size());
            array<Ring,45> strip;
            for(int j=0;j<=steps;j++){
                float f=float(j)/steps,s=i+f;
                vec3 p=center(s);
                arc+=length(p-previous);previous=p;
                vec3 tangent=unit(center(s+.001f)-center(s-.001f));
                vec3 across=unit(cross(tangent,{0,0,1}));
                vec3 up=cross(across,tangent);
                float radius=.5f*yarnWidth()*(1+.024f*sinf(arc*6+seed)+.018f*sinf(arc*13-seed));
                float depth=knit?radius:.54f*radius;
                float along=seg.sign*((seg.offset+f)/seg.count-.5f);
                p=p-vec3(cols*.5f,rows*.5f*(knit?course:1.f),0);
                Ring r={p*cell,tangent,across,up,radius*cell,depth*cell,arc,along,seg.count,tilt,dye};
                strip[j]=r;
                for(int k=0;k<sides;k++){
                    mesh.vertices.push_back(r.at(tau*k/sides));
                    if(j==steps)continue;
                    auto quad=[&](vector<unsigned>& out,int step){
                        unsigned a=base+j*sides+k,b=base+j*sides+(k+step)%sides;
                        unsigned stride=step*sides;
                        out.insert(out.end(),{a,b,a+stride,b,b+stride,a+stride});
                    };
                    quad(mesh.indices,1);
                    if(!(j%2||k%2))quad(mesh.coarse,2);
                }
            }
            // Close both cut ends of every course or thread.
            for(int side=0;side<2;side++){
                if(side?i!=count-1:i!=0)continue;
                unsigned first=base+(side?steps*sides:0);
                auto cap=[&](vector<unsigned>& out,int step){
                    for(int j=step;j<sides-step;j+=step){
                        unsigned b=first+j,c=b+step;
                        if(!side)swap(b,c);
                        out.insert(out.end(),{first,b,c});
                    }
                };
                cap(mesh.indices,1);cap(mesh.coarse,2);
            }
            // A mixture of anchored loops and tapered free ends. These are
            // individual depth-tested curves, including at grazing silhouettes.
            int fibers=knit?24:4;
            for(int q=0;q<fibers;q++){
                bool loose=rnd()<.26f;
                int start=int(rnd()*(steps-1));
                float angle=tau*rnd(),phase=tau*rnd();
                float extent=(.12f+.82f*rnd())*(knit?.54f:1.f);
                float lift=(.035f+.15f*rnd())*(loose?2.2f:1.f);
                float bend=rnd()-.5f;
                int end=min(steps,start+int(steps*extent*(knit?.4f:1.f))+1);
                const Ring& root=strip[start];
                Vertex hair=root.at(angle);
                for(int j=0;j<=7;j++){
                    float u=j/7.f;
                    float curve=loose?u:sinf(PI*u);
                    float a=angle+bend*u*1.8f;
                    Vertex v;
                    if(loose){
                        v=root.at(a,cell*(lift*u-.015f));
                        v.p=v.p+root.t*(cell*extent*u)+root.across*(cell*(.035f*sinf(phase+u*6)*u+bend*u*u*.35f));
                    }else{
                        float f=start+(end-start)*u;
                        int k=min(steps-1,int(f));
                        float z=f-k;
                        v=strip[k].at(a,cell*(lift*curve-.016f));
                        v.p=v.p*(1-z)+strip[k+1].at(a,cell*(lift*curve-.016f)).p*z;
                    }
                    v.opacity=(loose?1.f-u*.84f:1.f)*.30f;
                    if(j){mesh.hairs.push_back(hair);mesh.hairs.push_back(v);}
                    hair=v;
                }
            }
        }
    };
    for(int j=0;j<rows;j++)makeLine(j,false,cols);
    if(!knit)for(int i=0;i<cols;i++)makeLine(i,true,rows);
    return mesh;
}
