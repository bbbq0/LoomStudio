#pragma once
// A private WGL context on the render worker keeps the UI's context free.
// All buffers and the program belong to this context and die with it.
namespace compute {
struct Context {
    HDC target=nullptr;
    HWND surface=nullptr;
    HDC oldDC=wglGetCurrentDC();
    HGLRC oldRC=wglGetCurrentContext(),rc=nullptr;
    void init(){
        surface=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
        if(!surface)throw runtime_error("GPU surface creation failed");
        target=GetDC(surface);
        PIXELFORMATDESCRIPTOR fmt={};int format=GetPixelFormat(dc);
        if(!DescribePixelFormat(target,format,sizeof(fmt),&fmt)||!SetPixelFormat(target,format,&fmt)
           ||!(rc=wglCreateContext(target))||!wglMakeCurrent(target,rc))
            throw runtime_error("GPU context unavailable");
        int major=0,minor=0;glGetIntegerv(0x821B,&major);glGetIntegerv(0x821C,&minor);
        if(major*10+minor<43)throw runtime_error("Photo compute needs OpenGL 4.3");
    }
    ~Context(){
        if(rc){wglMakeCurrent(oldDC,oldRC);wglDeleteContext(rc);}
        if(surface){if(target)ReleaseDC(surface,target);DestroyWindow(surface);}
    }
};
struct Node {vec3 lo;int next;vec3 hi;int head;int count;int pad[3];};
struct Point {vec3 world;float u;vec3 up;float v;vec3 tangent;float pad;};
struct Face {unsigned a,b,c,pad;};
struct Fiber {vec3 start;float extent;vec3 axis;float radius;float fade;int yarn,id,dye;};
struct Pixel {float r,g,b,alpha;};
static_assert(sizeof(Node)==48&&sizeof(Point)==48&&sizeof(Fiber)==48&&sizeof(Face)==16);
constexpr unsigned storage=0x90D2;
struct Tracer {
    TraceScene& s;
    unsigned program=0,buffers[7]={};
    int blockLimit=0;
    explicit Tracer(TraceScene& scene):s(scene){}
    void check(const char* where){
        auto e=glGetError();
        if(e)throw runtime_error(string(where)+" GL error "+to_string(e));
    }
    void upload(int slot,const void* data,size_t bytes){
        if(bytes>size_t(blockLimit))throw runtime_error("Scene exceeds GPU buffer limit");
        glcall("glBindBuffer",storage,buffers[slot]);
        glcall("glBufferData",storage,ptrdiff_t(bytes),data,slot?0x88E4:0x88E1);
        glcall("glBindBufferBase",storage,unsigned(slot),buffers[slot]);
        check("Upload");
    }
    template<class T>void send(int slot,const vector<T>& data){
        upload(slot,data.data(),data.size()*sizeof(T));
    }
    int loc(const char* name){return glcall<int>("glGetUniformLocation",program,name);}
    void i(const char* name,int v){glcall("glUniform1i",loc(name),v);}
    void f(const char* name,float v){glcall("glUniform1f",loc(name),v);}
    void v(const char* name,vec3 x){glcall("glUniform3f",loc(name),x.x,x.y,x.z);}
    void packTree(vector<Node>& nodes,int id,int skip){
        const auto& b=s.tree[id];
        nodes[id]={b.lo,skip,b.hi,b.first,b.count,{}};
        if(!b.count){packTree(nodes,b.first,b.first+1);packTree(nodes,b.first+1,skip);}
    }
    void init(){
        string srcText=readSource("photo.comp");
        const char* src=srcText.c_str();
        unsigned shader=glcall<unsigned>("glCreateShader",0x91B9);
        glcall("glShaderSource",shader,1,&src,(int*)nullptr);
        glcall("glCompileShader",shader);
        int ok=0;char log[8192]={};
        glcall("glGetShaderiv",shader,0x8B81,&ok);
        if(!ok){glcall("glGetShaderInfoLog",shader,8191,(int*)nullptr,log);throw runtime_error(log);}
        program=glcall<unsigned>("glCreateProgram");
        glcall("glAttachShader",program,shader);glcall("glLinkProgram",program);
        glcall("glGetProgramiv",program,0x8B82,&ok);
        if(!ok){glcall("glGetProgramInfoLog",program,8191,(int*)nullptr,log);throw runtime_error(log);}
        glcall("glUseProgram",program);check("Compute program");
        glGetIntegerv(0x90DE,&blockLimit);
        glcall("glGenBuffers",7,buffers);
        upload(0,nullptr,sizeof(Pixel)*s.width*s.height);
        vector<Node> nodes(s.tree.size());packTree(nodes,0,-1);send(1,nodes);
        vector<Face> faces;for(auto& t:s.faces)faces.push_back({t.a,t.b,t.c,0});send(2,faces);
        vector<Point> points;
        for(size_t j=0;j<s.verts.size();j++){
            auto& a=s.verts[j];points.push_back({s.world[j],a.p.x,s.axis[j],a.p.y,a.tangent,0});
        }
        send(3,points);
        auto& m=s.micro;
        vector<Fiber> fib;fib.reserve(m.fibers.size());
        for(auto& t:m.fibers)fib.push_back({t.start,t.extent,t.tangent,t.radius,t.fade,t.yarn,t.id,t.dye});
        send(4,fib);send(5,m.offsets);send(6,m.indices);
        i("width",s.width);i("height",s.height);i("events",s.events);i("shadows",s.shadow);
        i("denim",s.jeans);i("knit",s.knitted);i("repeatN",m.repeat);
        i("courseSteps",m.courseSteps);
        glcall("glUniform3i",loc("grid"),m.nx,m.ny,m.sz);
        f("zRange",m.height);f("pitch",s.aspect);f("lens",s.lens);f("shine",s.shine);
        f("density",s.density());f("rowShift",s.rowShift());
        v("cam",s.camera);v("F",s.forward);v("R",s.right);v("U",s.up);v("sun",s.light);
        v("colorA",s.dyes[0]);v("colorB",s.dyes[1]);
        check("Settings");
    }
    void draw(const wstring& path,int strata,int step,int pass){
        s.passNumber=pass;s.rows=0;
        int w=(s.width+step-1)/step,h=(s.height+step-1)/step;
        i("stepSize",step);i("strata",strata);
        // Bound every dispatch and wait between strips, so dragging an
        // editor control doesn't leave a whole image queued on the device.
        int stride=2*max(1,32768/(w*2*strata*strata));
        vector<unsigned> pixels(s.width*s.height);
        vector<unsigned char> owner(h,0);
        s.gpuRows=0;
        // First claim belongs to the GPU. Workers take disjoint, whole
        // sample rows from the same queue, so no blending seams are needed.
        atomic<int> next{stride};
        vector<future<void>> workers;
        auto cpu=[&]{
            TraceScene::Stats counters;
            for(;;){
                int row=next.fetch_add(1);
                if(row>=h||s.stop)return;
                s.traceRow(row*step,strata,step,pixels,counters);
                s.rows+=step;
            }
        };
        if(s.hybrid){
            unsigned threads=clamp(thread::hardware_concurrency(),2u,24u);
            for(unsigned j=0;j<threads;j++)workers.push_back(async(launch::async,cpu));
        }
        for(int start=0;start<h&&!s.stop;start=next.fetch_add(stride)){
            int size=min(h-start,stride);
            fill(owner.begin()+start,owner.begin()+start+size,1);
            i("firstRow",start);
            glcall("glDispatchCompute",unsigned((w+31)/32),unsigned((size+1)/2),1u);
            glcall("glMemoryBarrier",0x00000200u|0x2000u);
            // Sleep on the host between polls. A spinning driver wait
            // would compete with the CPU workers on smaller processors.
            void* fence=glcall<void*>("glFenceSync",0x9117u,0u);
            glFlush();
            if(!fence)throw runtime_error("GPU fence unavailable");
            unsigned status;
            while((status=glcall<unsigned>("glClientWaitSync",fence,0u,uint64_t(0)))==0x911Bu)
                this_thread::sleep_for(chrono::milliseconds(1));
            glcall("glDeleteSync",fence);
            if(status==0x911Du)throw runtime_error("GPU wait failed");
            check("Trace rays");s.gpuRows+=size;s.rows+=size*step;
        }
        for(auto& worker:workers)worker.get();
        if(s.stop)return;
        vector<Pixel> data(w*h);
        glcall("glBindBuffer",storage,buffers[0]);
        glcall("glGetBufferSubData",storage,ptrdiff_t(0),ptrdiff_t(data.size()*sizeof(Pixel)),data.data());
        check("Readback");
        auto channel=[&](float c){
            c=max(0.f,c);
            return unsigned(255*powf(min(1.f,c*(1+.24f*c)/(1+.79f*c)),s.jeans?.76f:.56f)+.5f);
        };
        for(int y=0;y<s.height;y++)if(owner[y/step])for(int x=0;x<s.width;x++){
            auto c=data[(y/step)*w+x/step];
            if(!isfinite(c.r+c.g+c.b)||c.alpha!=1.f)throw runtime_error("Incomplete GPU frame");
            pixels[y*s.width+x]=0xff000000u|(channel(c.r)<<16)|(channel(c.g)<<8)|channel(c.b);
        }
        if(pass){lock_guard<mutex> lock(s.frameMutex);s.published=move(pixels);s.stage=pass;}
        else s.writePNG(path,s.width,s.height,pixels);
    }
};
}
bool TraceScene::renderGPU(const wstring& path,int strata,bool refine){
    try{
        compute::Context context;context.init();
        compute::Tracer tracer(*this);tracer.init();
        gpuReport=string((const char*)glGetString(GL_RENDERER))+" / "+(const char*)glGetString(GL_VERSION);
        backend=1;
        if(refine&&!stop)tracer.draw({},2,2,1);
        if(refine&&!stop)tracer.draw({},2,1,2);
        if(!stop)tracer.draw(path,strata,1,refine?3:0);
        return true;
    }catch(const exception& e){
        gpuReport=e.what();backend=-1;
        ofstream("build/gpu-fallback.txt")<<gpuReport<<endl;
        return false;
    }
}
