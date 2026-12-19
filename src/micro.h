#pragma once
// A periodic micro-scene in units of one warp spacing. Each capsule is a
// segment of one identifiable cotton filament. The spatial grid wraps
// only at tile boundaries. Rays keep their continuous unwrapped coordinates.
struct MicroWeave {
    struct Strand {vec3 start,tangent;float extent,radius,fade;int yarn,id;int dye=0;};
    struct Contact {
        int index=-1;vec3 normal;float t=1e6f;
    };
    static constexpr int sx=11,sy=17,sz=23;
    static constexpr float height=1.30f;
    int repeat,nx,ny;
    float pitch;
    static constexpr int courseSteps=40;
    bool loops=false;
    vector<Strand> fibers;
    vector<int> offsets,indices;
    static int wrap(int i,int count){int k=i%count;return k<0?k+count:k;}
    int cell(int x,int y,int z)const{return (z*ny+wrap(y,ny))*nx+wrap(x,nx);}
    // Periodic stockinette. Transport a twisted fiber bundle along the same
    // course as the live mesh. Displace entire stitches before adding hairs.
    void courses(const bool (&plan)[32][32],int n,float bulk,float twist,bool lint){
        const int outer=32,count=46;
        for(int line=0;line<repeat;line++){
            mt19937 g(89521+line*157);
            auto rnd=[&](){return float(g()>>8)/16777216.f;};
            float seed=tau*rnd(),tone=.88f+.23f*rnd();
            float radius=.5f*(.31f+.155f*bulk);
            auto center=[&](float u){
                float a=tau*u/repeat,v=tau*u;
                float w=.028f*sinf(5*a+seed)+.012f*cosf(13*a-seed);
                return vec3(u+.178f*sinf(2*v)+w,
                    (line+.5f)*pitch-(.755f+.028f*cosf(3*a+seed))*cosf(v)+.027f*sinf(7*a+seed),
                    -.258f*cosf(2*v)+.034f*cosf(6*a+seed));
            };
            const int num=repeat*courseSteps;
            struct Frame{vec3 p,x,z;float arc;};
            vector<Frame> frames(num+1);
            float arc=0;
            for(int j=0;j<=num;j++){
                float u=float(j)/courseSteps;
                vec3 p=center(u),t=unit(center(u+.001f)-center(u-.001f));
                vec3 x=unit(cross(t,{0,0,1}));
                if(j)arc+=length(p-frames[j-1].p);
                frames[j]={p,x,cross(x,t),arc};
            }
            float turns=roundf(arc*twist*.87f);
            for(int k=0;k<count+(lint?6:0);k++){
                bool hair=k>=count,inner=k>=outer&&!hair;
                float phase=tau*((k+.45f*rnd())/(inner?count-outer:outer))+seed;
                float rad=radius*(.083f+.03f*rnd())*(hair?.55f:1);
                float fade=tone*(.73f+.52f*rnd()),r0=tau*rnd(),r1=tau*rnd();
                vec3 prev;
                for(int i=0;i<=num;i++){
                    auto& f=frames[i];
                    float s=tau*f.arc/arc;
                    float spin=phase+turns*s+.16f*sinf(11*s+r0)+.09f*cosf(49*s+r1);
                    float r=(inner?.51f:.92f)+.08f*cosf(12*s+seed)+.07f*sinf(31*s+r0)+.044f*cosf(74*s+r1);
                    if(hair)r+=.76f*powf(.5f+.5f*sinf(17*s+r0),4.f);
                    vec3 p=f.p+(f.x*sinf(spin)+f.z*cosf(spin))*(radius*r);
                    if(i){
                        int dye=plan[n-1-line%n][((i-1)/courseSteps)%n]?0:1;
                        vec3 d=p-prev;
                        fibers.push_back({prev,unit(d),length(d),rad,fade,line,128*line+k,dye});
                    }
                    prev=p;
                }
            }
        }
    }
    int strandLength(const Strand& f)const{
        return (loops?courseSteps:(f.yarn<repeat?12:9))*repeat;
    }
    void generate(const bool (&plan)[32][32],int n,float bulk,float twist,float aspect,bool lint,bool knit=false,bool denim=true){
        fibers.clear();loops=knit;
        repeat=n<=8?(loops?16:24):n;pitch=aspect;nx=repeat*sx;ny=repeat*sy;
        mt19937 g(134092);
        auto rand01=[&](){return float(g()>>8)/16777216.f;};
        auto liftedHere=[&](int x,int y){return plan[n-1-wrap(y,n)][wrap(x,n)];};
        // Shared crossing offsets keep the two yarn systems in register.
        // Use material coordinates for all variation, including motion.
        struct Crossing {float x,y,z,packing;};
        Crossing knots[32][32];
        for(int i=0;i<repeat;i++)for(int j=0;j<repeat;j++)
            knots[i][j]={.49f*(rand01()-.5f),.45f*(rand01()-.5f),.206f*(rand01()-.5f),.4f*(rand01()-.5f)};
        if(loops)courses(plan,n,bulk,twist,lint);
        else for(int type=0;type<2;type++)for(int line=0;line<repeat;line++){
            bool warp=type==0;
            int yarn=type*repeat+line;
            // The lint toggle should leave the rest of the yarns identical.
            g.seed(134092+179*yarn);
            auto knot=[&](int t){
                int q=wrap(t,repeat);
                return warp?knots[line][q]:knots[q][line];
            };
            float phase=tau*rand01();
            // Yarn-level irregularity is shared by its filaments. Slubs
            // extend along a yarn, and local packing displaces the lift.
            float wave=.052f+.080f*rand01();
            int turns=int(roundf(repeat*twist*(warp?.41f:.28f)));
            float lateral=(warp?.455f:.422f*pitch)*(.82f+.22f*bulk)*(.93f+.14f*rand01());
            float tone=.75f+.46f*rand01();
            if(!denim){lateral=(.348f+.168f*bulk)*(.97f+.06f*rand01());wave*=.38f;}
            int outer=warp?49:68, count=outer+(warp?26:35);
            const int steps=warp?12:9;
            float thick=rand01()*tau, thin=rand01()*tau;
            for(int k=0;k<count+(lint?9:0);k++){
                bool loose=k>=count,inner=k>=outer&&!loose;
                int layer=inner?count-outer:outer;
                float base=tau*(k+.48f*rand01())/layer+phase;
                // Warp pitch is the length unit. At a 350 um pitch these
                // radii give fibers about 13-24 um across.
                float radius=(warp?.026f:.028f)*(.78f+.24f*bulk)*(.78f+.48f*rand01());
                if(loose)radius*=.66f;
                float shade=tone*(.70f+.55f*rand01());
                float rough=tau*rand01(),migration=tau*rand01();
                auto path=[&](float u){
                    float a=tau*u/repeat;
                    float s=u-.5f+.033f*sinf(7*a+thin)+.055f*sinf(3*a+phase)+.10f*sinf(13*a+migration)+.056f*cosf(5*a+rough);
                    int j=int(floorf(s));float f=s-j;
                    auto lift=[&](int t){return (warp?liftedHere(line,t):!liftedHere(t,line))?.292f:-.292f;};
                    Crossing c=knot(j),d=knot(j+1);
                    float t=.5f*(1-cosf(PI*f));
                    auto mix=[&](float x,float y){return x+(y-x)*t;};
                    float dx=mix(c.x,d.x),dy=mix(c.y,d.y);
                    if(!denim){dx*=.38f;dy*=.38f;}
                    float z=mix(lift(j)+c.z,lift(j+1)+d.z);
                    float compression=mix(c.packing,d.packing)*(warp?1:-1);
                    if(!denim){z*=.84f;compression*=.6f;}
                    float shift=wave*sinf(3*a+phase)+.059f*sinf(9*a-phase)+.027f*sinf(13*a+thick);
                    float spin=base+(loose?turns+4:turns)*a+.28f*sinf(5*a+phase)
                                    +.15f*sinf(9*a+rough)+.094f*sinf(16*a+migration)+.04f*sinf(37*a+rough);
                    float fray=loose?.32f*powf(.5f+.5f*cosf(8*a+rough),2):0;
                    float slub=powf(.5f+.5f*sinf(5*a+thick),6);
                    float r=(inner?.54f:1.f)+.09f*sinf(4*a+phase)+.055f*cosf(16*a+rough)
                            +.14f*slub+.085f*cosf(5*a+migration)+.083f*cosf(27*a+rough);
                    float crossPos=shift+(lateral*r*(1+compression)+fray)*sinf(spin);
                    z+=(.267f*r*(1-.65f*compression)+fray)*cosf(spin)+.043f*sinf(11*a+phase);
                    return warp?vec3(line+.5f+dx+crossPos,(u+dy)*pitch,z):vec3(u+dx,(line+.5f+dy)*pitch+crossPos,z);
                };
                vec3 prev=path(0);
                for(int i=1;i<=steps*repeat;i++){
                    float u=float(i)/steps;
                    vec3 next=path(u),d=next-prev;
                    fibers.push_back({prev,unit(d),length(d),radius,shade,yarn,yarn*128+k,type});
                    prev=next;
                }
            }
        }
        // Compressed cell lists, sorted by cell, immutable while tracing.
        offsets.assign(nx*ny*sz+1,0);
        auto bin=[&](auto emit){
            for(int i=0;i<int(fibers.size());i++){
                auto& s=fibers[i];vec3 a=s.start,b=a+s.tangent*s.extent;
                float r=s.radius;
                int x0=int(floorf((min(a.x,b.x)-r)*sx)),x1=int(floorf((max(a.x,b.x)+r)*sx));
                int y0=int(floorf((min(a.y,b.y)-r)*sy/pitch)),y1=int(floorf((max(a.y,b.y)+r)*sy/pitch));
                int z0=max(0,int((min(a.z,b.z)-r+height)*sz/(2*height)));
                int z1=min(sz-1,int((max(a.z,b.z)+r+height)*sz/(2*height)));
                for(int z=z0;z<=z1;z++)for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++)
                    emit(cell(x,y,z),i);
            }
        };
        bin([&](int c,int){++offsets[c+1];});
        partial_sum(offsets.begin(),offsets.end(),offsets.begin());
        indices.resize(offsets.back());
        auto head=offsets;bin([&](int c,int i){indices[head[c]++]=i;});
    }
    vec3 segmentLocal(const Strand& f,vec3 p) const {
        vec3 d=p-f.start;
        d.x-=repeat*roundf(d.x/repeat);
        d.y-=repeat*pitch*roundf(d.y/(repeat*pitch));
        return d;
    }
    // Exact intersections against a finite cylinder and its spherical ends.
    static void intersect(const Strand& s,int id,vec3 origin,vec3 d,Contact& hit){
        vec3 p=origin-s.start;
        float x=dot(p,s.tangent),a=dot(d,s.tangent);
        float b=dot(p,d),c=dot(p,p)-s.radius*s.radius;
        float A=1-a*a,B=b-a*x,C=c-x*x;
        float disc=B*B-A*C;
        if(disc<0)return;
        float t=A>1.e-7f?(-B-sqrtf(disc))/A:-1;
        float q=x+a*t;
        if(A<=1.e-7f||q<0||q>s.extent){
            q=A<=1.e-7f?(a>0?0:s.extent):(q<0?0:s.extent);
            float h=b-q*a;
            float D=h*h-(c+q*(q-2*x));
            if(D<0)return;
            t=-h-sqrtf(D);
        }
        if(t>.00002f&&t<hit.t){
            hit.index=id;hit.t=t;hit.normal=(p+d*t-s.tangent*q)*(1/s.radius);
        }
    }
    Contact cast(vec3 o,vec3 d,bool any=false)const{
        Contact hit;
        if(abs(o.z)>height){
            if(o.z*d.z>=0)return hit;
            float enter=(copysignf(height-.00001f,o.z)-o.z)/d.z;
            o=o+d*enter;auto inner=cast(o,d,any);
            inner.t+=enter;return inner;
        }
        struct Axis {
            int bin,step;float next,delta;
            Axis(float p,float d){
                bin=int(floorf(p));step=d<0?-1:1;
                delta=1/max(1.e-10f,abs(d));
                next=(step>0?bin+1-p:p-bin)*delta;
            }
            void advance(){bin+=step;next+=delta;}
        };
        Axis x(o.x*sx,d.x*sx),y(o.y*sy/pitch,d.y*sy/pitch),z((o.z+height)*sz/(2*height),d.z*sz/(2*height));
        float inv=1.f/repeat;
        for(int steps=0;steps<120&&z.bin>=0&&z.bin<sz;steps++){
            int c=cell(x.bin,y.bin,z.bin);
            for(int j=offsets[c];j<offsets[c+1];j++){
                int id=indices[j];auto& f=fibers[id];
                vec3 origin=o;
                origin.x+=repeat*roundf((f.start.x-(x.bin+.5f)/sx)*inv);
                origin.y+=repeat*pitch*roundf((f.start.y-(y.bin+.5f)*pitch/sy)*inv/pitch);
                intersect(f,id,origin,d,hit);
                if(any&&hit.index>=0)return hit;
            }
            float step=min(x.next,min(y.next,z.next));
            if(hit.t<=step)return hit;
            if(step==x.next)x.advance();else if(step==y.next)y.advance();else z.advance();
        }
        return hit;
    }
};
