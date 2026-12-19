#pragma once
#include <atomic>
#include <mutex>
#include <thread>
#include <future>
#include <memory>
#include "micro.h"
#include "cotton.h"

// The offline scene owns a frozen copy of all inputs. No GL calls from workers.
int scatterEvents=5;
struct TraceScene {
    struct Ray {vec3 origin,dir,inv;};
    struct Hit {float distance=20,u=0,v=0; int index=-1;};
    struct Tri {unsigned a,b,c; vec3 center;};
    struct Box {
        vec3 lo{100,100,100},hi{-100,-100,-100};
        int first=0,count=0;
        void grow(vec3 p){
            lo={min(lo.x,p.x),min(lo.y,p.y),min(lo.z,p.z)};
            hi={max(hi.x,p.x),max(hi.y,p.y),max(hi.z,p.z)};
        }
        bool intersects(const Ray& r,float limit)const{
            vec3 a=lo-r.origin,b=hi-r.origin;
            auto slab=[&](float x,float y,float inv,float& tNear){
                x*=inv;y*=inv;
                tNear=max(tNear,min(x,y));limit=min(limit,max(x,y));
            };
            float tNear=0;
            slab(a.x,b.x,r.inv.x,tNear);slab(a.y,b.y,r.inv.y,tNear);slab(a.z,b.z,r.inv.z,tNear);
            return tNear<=limit;
        }
    };
    int width=w,height=h,repeat=n;
    bool jeans=mode==4&&!modelOnly,knitted=mode==3,shadow=shadows,fuzz=looseFibers;
    bool useGPU=false,hybrid=true;
    int gpuRows=0;
    atomic<int> backend{0}; // 0 CPU, 1 GPU, -1 CPU after fallback
    string gpuReport;
    bool fibersEnabled()const{return jeans||photographic;}
    float density()const{return jeans?432.f:(knitted?18.f:34.f);}
    float rowShift()const{return jeans?0.f:(knitted?21.f*.805f-18.f:-2.f);}
    float lens=zoom(),shine=param[2],bulk=param[5];
    Material material=mat;
    vec3 forward{-sinf(yaw)*cosf(elevation),-sinf(elevation),-cosf(yaw)*cosf(elevation)};
    vec3 right=unit(cross(forward,{0,1,0})),up=cross(right,forward),camera=right*px+up*py-forward*3.15f;
    vec3 light=unit({cosf(tau*param[1]),sinf(tau*param[1]),.96f});
    vec3 dyes[2];
    bool plan[32][32];
    vector<Vertex> verts;
    vector<vec3> world,axis;
    vector<Tri> faces;
    vector<Box> tree;
    atomic<int> rows{0};
    atomic<bool> stop{false};

    // A running photo preview publishes only complete, immutable frames.
    mutex frameMutex;
    vector<unsigned> published;
    int stage=0;
    atomic<int> passNumber{0};
    void setPhotoCamera(float a,float b,float panX,float panY,float z,float azimuth){
        Jeans::Camera cameraFrame(a,b,panX,panY);
        forward=cameraFrame.forward;right=cameraFrame.right;up=cameraFrame.up;camera=cameraFrame.eye;
        photographic=true;aspect=jeans?Jeans::spacing:(knitted?.805f:1.f);light=Jeans::light(azimuth);lens=Jeans::lens(z);
        width=Jeans::width;height=Jeans::height;
    }
    // Bend the center while preserving arc length. Continue tangentially
    // beyond the macro patch so that far geometry cannot curl over it.
    void bendSample(float k){
        if(k<=0)return;
        for(size_t i=0;i<world.size();i++){
            float y=verts[i].p.y;
            float s=clamp(y,-.20f,.20f),theta=s*k;
            world[i].y=sinf(theta)/k+(y-s)*cosf(theta);
            world[i].z=(cosf(theta)-1)/k-(y-s)*sinf(theta);
            axis[i]={0,sinf(theta),cosf(theta)};
            verts[i].normal=axis[i];
            verts[i].tangent={0,cosf(theta),-sinf(theta)};
        }
    }

    // Add the sampled flyaway curves to the same acceleration structure
    // as the tubes. Narrow ribbons keep the cost bounded on large swatches.
    void addFlyaways(Mesh& mesh){
        const float radius=pitch()*(knitted?.0026f:.0045f);
        const size_t count=mesh.hairs.size()/14;
        mesh.vertices.reserve(mesh.vertices.size()+count*16);
        mesh.indices.reserve(mesh.indices.size()+count*42);
        for(size_t i=0;i<count;i++){
            unsigned first=unsigned(mesh.vertices.size());
            auto point=[&](int k){return mesh.hairs[14*i+(k==0?0:2*k-1)];};
            vec3 prev;
            for(int j=0;j<8;j++){
                Vertex v=point(j);
                vec3 tangent=unit(point(min(7,j+1)).p-point(max(0,j-1)).p);
                vec3 side=unit(cross(tangent,v.normal));
                if(j&&dot(side,prev)<0)side=side*(-1);
                prev=side;
                v.tangent=tangent;v.span=-1;
                float r=radius*(v.opacity/.3f);
                v.p=v.p-side*r;mesh.vertices.push_back(v);
                v.p=v.p+side*(2*r);mesh.vertices.push_back(v);
                unsigned a=first+2*j;
                if(j)mesh.indices.insert(mesh.indices.end(),{a-2,a-1,a,a,a-1,a+1});
            }
        }
    }
    explicit TraceScene(bool flatDenim=false){
        if(flatDenim){jeans=true;knitted=false;shadow=true;fuzz=true;}
        memcpy(plan,cells,sizeof plan);
        for(int i=0;i<2;i++){
            auto c=colors[i];
            auto lin=[](int s){return powf(s/255.f,2.2f);};
            dyes[i]={lin(GetRValue(c)),lin(GetGValue(c)),lin(GetBValue(c))};
        }
        bool sheet=jeans||photoMode();
        Mesh mesh=sheet?denimMesh(true):weave();
        if(!sheet&&fuzz)addFlyaways(mesh);
        if(sheet&&!jeans){
            float halfHeight=knitted?21.f*.805f/18.f:32.f/34.f;
            for(auto& v:mesh.vertices)v.p.y*=halfHeight;
        }
        verts=move(mesh.vertices);
        world.reserve(verts.size());axis.reserve(verts.size());
        for(auto& vert:verts){
            vec3 p=vert.p;
            if(flatDenim||(photoMode()&&macroBend)){world.push_back(p);axis.push_back({0,0,1});continue;}
            float u=(p.x+1)*20,v=(p.y+1)*20;
            int i=int(floorf(u)),j=int(floorf(v));u-=i;v-=j;
            auto sample=[&](int a,int b){
                int x=i+a,y=j+b;
                return (fabric.point(x,y)*(1-u)+fabric.point(x+1,y)*u)*(1-v)
                     + (fabric.point(x,y+1)*(1-u)+fabric.point(x+1,y+1)*u)*v;
            };
            vec3 x=unit(sample(1,0)-sample(-1,0)),z=unit(cross(x,sample(0,1)-sample(0,-1))),y=cross(z,x);
            auto rotate=[&](vec3 d){return x*d.x+y*d.y+z*d.z;};
            vert.normal=rotate(vert.normal);vert.tangent=rotate(vert.tangent);
            world.push_back(sample(0,0)+z*p.z);axis.push_back(z);
        }
        if(!flatDenim&&photoMode()){
            useGPU=gpuRequested();
            setPhotoCamera(yaw,elevation,px,py,param[0],param[1]);
            if(macroBend)bendSample(curvature());
        }
        faces.reserve(mesh.indices.size()/3);
        for(size_t i=0;i<mesh.indices.size();i+=3){
            unsigned a=mesh.indices[i],b=mesh.indices[i+1],c=mesh.indices[i+2];
            faces.push_back({a,b,c,(world[a]+world[b]+world[c])*(1.f/3)});
        }
    }
    void build(int index,int begin,int end){
        Box box;
        for(int i=begin;i<end;i++){
            auto& t=faces[i];box.grow(world[t.a]);box.grow(world[t.b]);box.grow(world[t.c]);
        }
        if(end-begin<=6){
            box.first=begin;box.count=end-begin;
        }else{
            vec3 e=box.hi-box.lo;
            auto key=[&](vec3 c){return e.z>max(e.x,e.y)?c.z:e.y>e.x?c.y:c.x;};
            int mid=(begin+end)/2;
            nth_element(faces.begin()+begin,faces.begin()+mid,faces.begin()+end,
                [&](const Tri& a,const Tri& b){return key(a.center)<key(b.center);});
            box.first=int(tree.size());tree.resize(tree.size()+2);
            build(box.first,begin,mid);build(box.first+1,mid,end);
        }
        tree[index]=box;
    }
    Hit cast(vec3 p,vec3 d,bool any=false,float range=20)const{
        auto inv=[](float x){return 1.f/(fabsf(x)<1.e-12f?1.e-12f:x);};
        Ray ray{p,d,{inv(d.x),inv(d.y),inv(d.z)}};
        Hit hit;hit.distance=range;
        int stack[64]={},top=1;
        while(top){
            auto& node=tree[stack[--top]];
            if(!node.intersects(ray,hit.distance))continue;
            if(!node.count){stack[top++]=node.first;stack[top++]=node.first+1;continue;}
            for(int i=node.first;i<node.first+node.count;i++){
                auto& f=faces[i];
                vec3 a=world[f.a],e=world[f.b]-a,g=world[f.c]-a;
                vec3 h=cross(d,g),s=p-a;
                float det=dot(e,h);
                if(abs(det)<1.e-12f)continue;
                float u=dot(s,h)/det;
                if(u<0||u>1)continue;
                vec3 q=cross(s,e);
                float v=dot(d,q)/det;
                if(v<0||u+v>1)continue;
                float t=dot(g,q)/det;
                if(t>.000012f&&t<hit.distance){
                    hit={t,u,v,i};if(any)return hit;
                }
            }
        }
        return hit;
    }
    struct Random {
        unsigned state;
        float next(){
            state^=state<<13;state^=state>>17;state^=state<<5;
            return float(state>>8)*(1.f/16777216);
        }
        vec3 disk(vec3 z){
            vec3 x=unit(cross(z,abs(z.y)<.9f?vec3(0,1,0):vec3(1,0,0)));
            float a=next()*tau,r=sqrtf(next());
            return x*(r*cosf(a))+cross(z,x)*(r*sinf(a));
        }
    };
    struct Stats {
        cotton::Counters optics;
        uint64_t primary=0,fiber=0,yarn=0,surface=0;
    };
    MicroWeave micro;
    int events=scatterEvents;
    float aspect=864.f/672;
    bool photographic=false;
    Stats totals;
    static vec3 product(vec3 a,vec3 b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
    static vec3 cosineSample(vec3 normal,Random& rng){
        vec3 disk=rng.disk(normal);
        return disk+normal*sqrtf(max(0.f,1-dot(disk,disk)));
    }
    static vec3 bounded(vec3 a){
        return {clamp(a.x,.002f,.94f),clamp(a.y,.002f,.94f),clamp(a.z,.002f,.94f)};
    }
    // Approximate unscattered key-light transmittance over short straight
    // shadow connections. The continuation ray uses full dielectric tracking.
    vec3 keyFilter(vec3 o,vec3 lightDir,vec3 blue) const{
        vec3 tr{1,1,1};
        if(!shadow)return tr;
        for(int k=0;k<=2;k++){
            auto block=micro.cast(o,lightDir);
            if(block.index<0)return tr;
            if(k==2)return {};
            auto& f=micro.fibers[block.index];
            o=o+lightDir*block.t;
            float path=cotton::boundary(f,micro.segmentLocal(f,o),lightDir);
            float u=path/(2*f.radius);
            vec3 rho=bounded((jeans?(f.yarn<micro.repeat?blue:dyes[1]):dyes[f.dye])*f.fade);
            vec3 r;
            float T=1-cotton::interfaceRay(lightDir,unit(block.normal),1/cotton::index,r);
            tr=cotton::attenuate(tr*T*T,{.88f-.68f*logf(rho.x),.88f-.68f*logf(rho.y),.88f-.68f*logf(rho.z)},u);
            o=o+lightDir*(path+.00016f);
        }
        return {};
    }
    // A finite-volume yarn tile in the local tangent plane, with the front
    // and back faces sharing one geometry. The macro mesh still occludes
    // the key light. All local intersections are in warp-spacing units.
    vec3 textileDye(const MicroWeave::Strand& f,vec3 pos)const{
        auto noise=Fabric::noise;
        float pool=noise(pos.x*.16f,pos.y*.23f);
        float nap=noise(pos.x*5.7f,pos.y*4.3f);
        float streak=f.dye&&!knitted?noise(pos.x*.11f,pos.y*1.9f):noise(pos.x*1.9f,pos.y*.11f);
        vec3 dye=dyes[f.dye]*(f.fade*(.95f+.26f*pool+.25f*nap+.18f*streak));
        float scuff=smoothstep(.16f,.85f,nap*.55f+pool*.33f+pos.z*.35f+f.fade-1);
        return bounded(dye+vec3(.065f,.062f,.055f)*scuff);
    }
    vec3 fiberLight(vec3 p,vec3 uv,vec3 X,vec3 Y,vec3 Z,vec3 dir,vec3 L,Random& rng,Stats& stats)const{
        auto local=[&](vec3 v){return vec3(dot(v,X),dot(v,Y),dot(v,Z));};
        vec3 d=local(dir),key=local(L);
        float x=(uv.x+1)*density(),y=(uv.y+1)*density()+rowShift();
        auto noise=Fabric::noise;
        float wash=noise(x*.008f+5.26f,y*.009f)+.58f*noise(x*.016f,y*.016f+1.5f);
        float slub=noise(x*.28f,y*.011f)+.6f*noise(x*.91f,y*.076f);
        float wear=clamp(.18f+.22f*wash+.18f*slub,0.f,1.f);
        vec3 base=dyes[0]*(.75f+1.29f*wear+.35f*slub)+vec3(.028f,.045f,.060f)*(wear*wear);
        if(!jeans)base=(dyes[0]+dyes[1])*.5f;
        if(abs(d.z)<.001f)return base*.32f;
        // Translate only the geometric query to a nearby copy of the tile.
        // Wear and absorption retain continuous, non-repeating coordinates.
        vec3 offset{micro.repeat*floorf(x/micro.repeat),micro.repeat*aspect*floorf(y/(micro.repeat*aspect)),0};
        vec3 o=vec3(x,y,0)-offset-d*((MicroWeave::height-.004f)/abs(d.z));
        vec3 throughput{1,1,1},radiance;
        float intensity=!jeans?2.85f:(photographic?5.24f:2.21f);
        if(shadow&&cast(p+Z*copysignf(.00014f,key.z),L,true).index>=0)intensity=0;
        int prev=-1;
        for(int depth=0;depth<=events;depth++){
            auto hit=micro.cast(o,d);
            if(hit.index<0){
                // The hemisphere sample reaches the environment. The first
                // camera miss instead sees the dark backing between threads.
                if(!depth)return base*.12f;
                if(abs(d.z)>.01f){
                    vec3 sky=X*d.x+Y*d.y+Z*d.z;
                    float fill=(!jeans?.42f:(photographic?.27f:.58f))+.14f*sky.y;
                    if(d.z*local(dir).z>0)fill*=.13f;
                    if(shadow&&cast(p+Z*copysignf(.00015f,d.z),sky,true,.75f).index>=0)fill*=.16f;
                    radiance=radiance+product(throughput,vec3(.92f,.96f,1))*fill;
                }
                break;
            }
            if(depth==events)break;
            auto& strand=micro.fibers[hit.index];
            if(prev>=0){
                auto& last=micro.fibers[prev];
                if(last.yarn!=strand.yarn)++stats.yarn;
                else if(last.id!=strand.id)++stats.fiber;
            }
            prev=hit.index;
            vec3 normal=unit(hit.normal);
            o=o+d*hit.t;
            vec3 pos=o+offset;
            vec3 rho;
            if(!jeans)rho=textileDye(strand,pos);
            else {
            bool warp=strand.yarn<micro.repeat;
            float pigment=strand.fade*(.93f+.55f*noise(pos.x*3.4f,pos.y*2.7f));
            vec3 dye=warp?base:dyes[1]*(photographic?.85f:.32f);
            if(warp){
                // Dye pickup varies along each yarn. The higher surfaces
                // are rubbed lighter, with patches of exposed pale cores.
                float leak=noise(pos.x*.045f+6.8f,pos.y*.094f+1.7f);
                float rub=noise(pos.x*.81f,pos.y*.21f)+.6f*noise(pos.x*.37f,pos.y*.072f);
                float pickup=.24f*noise(pos.x*.6f,pos.y*.025f)+.17f*leak;
                float worn=.70f*rub+.28f*slub+.56f*(strand.fade-1.f)
                          +.43f*noise(pos.x*3.5f,pos.y*2.7f)+.21f*leak+.35f*(pos.z-.28f);
                dye=dye*(1+pickup)+vec3(.35f,.52f,.61f)*smoothstep(.09f,.62f,worn)*(photographic?1.f:.30f);
            }else{
                float speck=.13f*wash+noise(pos.x*.61f,pos.y*1.73f)+.76f*noise(pos.x*.093f,pos.y*.27f)+.45f*(1-strand.fade);
                dye=dye*(1.04f-.94f*smoothstep(-.035f,.56f,speck));
            }
            if(strand.radius<.016f)dye=dye*.71f+vec3(.095f,.12f,.15f);
            rho=bounded(dye*pigment);
            }
            float k=max(0.f,dot(normal,key));
            constexpr float transmission=.34f;
            if(k>0&&intensity>0){
                vec3 filter=keyFilter(o+normal*.00016f,key,base);
                // Direct fiber sheen is evaluated separately from the diffuse
                // continuation, which is sampled with pdf cos(theta)/pi.
                vec3 H=unit(key-d);
                float along=dot(strand.tangent,H);
                float spec=.47f*shine*expf(-80*along*along)*powf(max(0.f,dot(normal,H)),9);
                radiance=radiance+product(product(throughput,filter),rho*(1-transmission)+vec3(.9f,.94f,1)*spec)*(k*intensity);
            }
            // Sample one of the surface and dielectric lobes in proportion
            // to its weight. Their mixture weights cancel the selection PDF.
            if(rng.next()<transmission){
                if(!cotton::trace(micro,hit.index,o,d,normal,rho,throughput,rng,stats.optics))break;
            }else{
                throughput=product(throughput,rho);
                o=o+normal*.00016f;d=cosineSample(normal,rng);
            }
        }
        return radiance;
    }
    vec3 shade(vec3 origin,vec3 dir,Hit hit,Random& rng,Stats& stats,int depth)const{
        vec3 L=unit(light+rng.disk(light)*(photographic?.52f:.235f));
        auto& f=faces[hit.index];
        auto &a=verts[f.a],&b=verts[f.b],&c=verts[f.c];
        auto mix=[&](auto a,auto b,auto c){return a*(1-hit.u-hit.v)+b*hit.u+c*hit.v;};
        vec3 p=origin+dir*hit.distance,uv=mix(a.p,b.p,c.p);
        vec3 N=unit(mix(a.normal,b.normal,c.normal)),T=unit(mix(a.tangent,b.tangent,c.tangent));
        vec3 Z=unit(mix(axis[f.a],axis[f.b],axis[f.c]));
        vec3 face=unit(cross(world[f.b]-world[f.a],world[f.c]-world[f.a]));
        if(dot(dir,face)>0)face=face*(-1);
        if(dot(dir,N)>0)N=N*(-1);
        vec3 X=unit(cross(T,Z)),Y=cross(Z,X);
        vec3 dye=dyes[a.dye>.5f];
        float extra=0;
        if(fibersEnabled())return fiberLight(p,uv,X,Y,Z,dir,L,rng,stats);
        if(a.span<0){
            N=face;
            dye=dye*.64f+vec3(.16f,.17f,.18f);
            float u=dot(T,unit(L-dir));
            extra=shine*.46f*expf(-48*u*u);
        }else{
            float arc=mix(a.arc,b.arc,c.arc),az=mix(a.azX,b.azX,c.azX);
            float phase=atan2f(az,mix(a.azZ,b.azZ,c.azZ))+arc*tanf(material.psi)*2/material.width;
            float strand=sinf(3*phase)+.42f*sinf(27*phase+arc*2);
            N=unit(N+cross(T,N)*(.22f*strand));
            dye=dye*(.91f+.1f*strand+.21f*Fabric::noise(uv.x*6,uv.y*6));
            auto local=[&](vec3 w){return vec3(dot(X,w),dot(Y,w),dot(Z,w));};
            float along=knitted?-asinf(clamp(dot(T,Z),-.999f,.999f))/(2*a.limit):mix(a.along,b.along,c.along);
            extra=PI*.095f*shine*material.weight[int(a.dye)]*scattering(local(L),local(dir*(-1)),az*.5f,along,
                material.width,a.span,a.limit,material.kappa,material.psi,material.alpha,material.beta,
                material.smoothing,material.bandWidth,.13f)*max(0.f,dot(Z,L));
        }
        vec3 start=p+face*.000055f;
        float direct=max(0.f,dot(N,L));
        if(dot(face,L)<=0||(shadow&&cast(start,L,true).index>=0))direct=extra=0;
        vec3 bounce=cosineSample(face,rng);
        Hit next=cast(start,bounce);
        vec3 incoming;
        if(next.index<0)incoming=vec3(.92f,.96f,1)*(.41f+.15f*bounce.y);
        else if(depth+1<events){
            ++stats.surface;
            if(a.span<0||verts[faces[next.index].a].span<0)++stats.fiber;
            incoming=shade(start,bounce,next,rng,stats,depth+1);
        }
        float rim=powf(clamp(1+dot(N,dir),0.f,1.f),3.f);
        return product(bounded(dye),incoming+vec3(1,1,1)*(direct*1.52f))
            +vec3(.89f,.94f,1)*(extra+rim*(fuzz?.036f:.009f));
    }
    vec3 sample(float sx,float sy,Random& rng,Stats& stats)const{
        ++stats.primary;
        vec3 dir=unit(forward+(right*sx+up*sy)*(1/lens)),origin=camera;
        if(photographic){
            // Thin lens with focal plane near the center of the swatch.
            vec3 aperture=rng.disk(forward)*.033f;
            origin=origin+aperture;dir=unit(dir*((3.142f+.035f*sx)/dot(dir,forward))-aperture);
        }
        Hit hit=cast(origin,dir);
        if(hit.index<0){
            vec3 wall=origin+dir*((-.64f-origin.z)/min(-.0001f,dir.z));
            bool shade=shadow&&cast(wall,unit(light+rng.disk(light)*.235f),true).index>=0;
            return vec3(.20f,.219f,.235f)*(max(.11f,.37f+.18f*sy-.1f*(sx*sx+sy*sy))*(shade?.56f:1.f));
        }
        vec3 value=shade(origin,dir,hit,rng,stats,0);
        if(photographic){
            float falloff=clamp(1.07f-.21f*sx-.085f*sy*sy,.55f,1.5f);
            value=jeans?product(value,vec3(1.035f,1.06f,1.01f))*falloff:value*(.85f+.15f*falloff);
        }
        return value;
    }
    // Sample more densely where one pixel can cover several crossings.
    int exportStrata() const {
        return photographic?6:(jeans&&lens*height<3700.f?8:4);
    }
    static void writePNG(const wstring& path,int width,int height,vector<unsigned>& pixels){
        gp::Bitmap output(width,height,4*width,PixelFormat32bppRGB,(BYTE*)pixels.data());
        CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        if(output.Save(path.c_str(),&png)!=gp::Ok)throw runtime_error("Could not write ray-traced PNG");
    }
    bool renderGPU(const wstring& path,int strata,bool refine);
    void save(wstring path,int strata,bool refine=false){
        tree.clear();
        if(fibersEnabled()&&micro.fibers.empty())micro.generate(plan,repeat,bulk,material.psi,aspect,fuzz,knitted,jeans);
        tree.reserve(faces.size());tree.resize(1);build(0,0,int(faces.size()));
        if(useGPU&&photographic&&!stop&&renderGPU(path,strata,refine))return;
        if(refine){
            renderPixels({},2,2,1);
            if(!stop)renderPixels({},2,1,2);
        }
        if(!stop)renderPixels(path,strata,1,refine?3:0);
    }
    void traceRow(int y,int strata,int step,vector<unsigned>& pixels,Stats& counters)const{
        for(int x=0;x<width;x+=step){
            Random rng{0x925ae123u^(unsigned(y*width+x)*0x846ca68bu)};
            vec3 color;
            for(int i=0;i<strata;i++)for(int j=0;j<strata;j++){
                float sx=(2*(x+step*(i+rng.next())/strata)-width)/height;
                float sy=(height-2*(y+step*(j+rng.next())/strata))/height;
                Random path{rng.state^0x4e428bcfu};
                color=color+sample(sx,sy,path,counters);
            }
            auto channel=[&](float c){
                c=max(0.f,c/(strata*strata));
                return unsigned(255*powf(min(1.f,c*(1+.24f*c)/(1+.79f*c)),photographic?(jeans?.76f:.56f):1/2.2f)+.5f);
            };
            unsigned rgba=0xff000000u|(channel(color.x)<<16)|(channel(color.y)<<8)|channel(color.z);
            pixels[y*width+x]=rgba;
            if(step==2){
                if(x+1<width)pixels[y*width+x+1]=rgba;
                if(y+1<height){
                    pixels[(y+1)*width+x]=rgba;
                    if(x+1<width)pixels[(y+1)*width+x+1]=rgba;
                }
            }
        }
    }
    void renderPixels(const wstring& path,int strata,int step,int pass){
        totals={};rows=0;passNumber=pass;
        vector<unsigned> pixels(width*height);
        atomic<int> job{0};
        vector<Stats> log(height);
        auto task=[&]{
            for(;;){
                int y=job.fetch_add(step);
                if(y>=height||stop)return;
                traceRow(y,strata,step,pixels,log[y]);
                rows+=step;
            }
        };
        vector<future<void>> workers;
        for(unsigned i=0;i<clamp(thread::hardware_concurrency(),2u,24u)-1;i++)workers.push_back(async(launch::async,task));
        task();for(auto& f:workers)f.get();
        if(stop)return;
        for(auto r:log){
            totals.optics.add(r.optics);totals.primary+=r.primary;totals.fiber+=r.fiber;totals.yarn+=r.yarn;totals.surface+=r.surface;
        }
        if(pass){
            lock_guard<mutex> lock(frameMutex);
            published=move(pixels);stage=pass;
        }else writePNG(path,width,height,pixels);
    }
};
