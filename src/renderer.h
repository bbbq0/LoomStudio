#pragma once
#include <chrono>
#include <sstream>
#include "yarns.h"
#include "fabric.h"

template<class R=void,class... Args> R glcall(const char* name,Args... a){
    auto p=wglGetProcAddress(name);
    if(!p||uintptr_t(p)<4||intptr_t(p)==-1)throw runtime_error(name);
    return reinterpret_cast<R(APIENTRY*)(Args...)>(p)(a...);
}
string readSource(string path){
#ifdef LOOM_EMBED_SHADERS
    const int id=path=="cloth.vert"?101:path=="cloth.frag"?102:
                 path=="scatter.glsl"?103:path=="photo.comp"?104:0;
    auto module=GetModuleHandleW(nullptr);
    auto entry=FindResourceW(module,MAKEINTRESOURCEW(id),RT_RCDATA);
    auto resource=entry?LoadResource(module,entry):nullptr;
    auto text=resource?static_cast<const char*>(LockResource(resource)):nullptr;
    if(!text)throw runtime_error("Missing bundled shader "+path);
    return string(text,SizeofResource(module,entry));
#else
    // Standalone capture tools load editable shaders from the source tree.
    ifstream file("shaders/"+path);
    if(!file)throw runtime_error("Missing "+path);
    return string(istreambuf_iterator<char>(file),{});
#endif
}
unsigned program,depthBuffer,shadowMap,geometry,element,hairBuffer,screen,colorSamples,depthSamples;
unsigned distant;
int triangles,distantCount,hairCount,oldW,oldH;
float yaw=-.23f,elevation=.104f;
bool modelOnly=false,wind=false,looseFibers=true,shadows=true,materialDirty=true;
#include "photo.h"
constexpr unsigned FBO=0x8D40,RBO=0x8D41,depthSlot=0x8D00,colorSlot=0x8CE0;
constexpr int shadowSize=3072;
int samples=4;
unsigned resolved,flatColor,flatDepth;
void textureUnit(int unit){glcall("glActiveTexture",0x84C0+unit);}

unsigned stateMap[3],twillMap;
void updateFabric(){
    if(fabric.drape!=param[4]){
        fabric.reset(param[4]);
        // Allow the unsupported parts of the top edge to settle.
        if(param[4]>0)for(int i=0;i<65;i++)fabric.step(false);
    }
    if(!fabric.changed)return;
    constexpr int dim=Fabric::side+4;
    vec3 fields[3][dim*dim];
    for(int y=-2;y<=Fabric::divisions+2;y++)for(int x=-2;x<=Fabric::divisions+2;x++){
        int i=(y+2)*dim+x+2;
        fields[0][i]=fabric.point(x,y);
        fields[1][i]=unit(fabric.point(x+1,y)-fabric.point(x-1,y));
        fields[2][i]=unit(fabric.point(x,y+1)-fabric.point(x,y-1));
    }
    for(int k=0;k<3;k++){
        textureUnit(3+k);
        glBindTexture(GL_TEXTURE_2D,stateMap[k]);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
        glTexImage2D(GL_TEXTURE_2D,0,0x8815,dim,dim,0,GL_RGB,GL_FLOAT,fields[k]);
    }
    textureUnit(0);
    fabric.changed=false;
}

// One tile of the actual lift plan, with prefiltered pale weft coverage,
// local normal slopes and crevice shading. Mips average over unresolved
// thread footprints without changing the repeat in material coordinates.
Mesh denimMesh(bool geometryOnly=false){
    if(!geometryOnly){
    constexpr int res=24;
    int m=res*n;
    vector<unsigned char> atlas(m*m*4);
    for(int y=0;y<m;y++)for(int x=0;x<m;x++){
        int i=x/res,j=y/res;
        float u=(x%res+.5f)/res-.5f,v=(y%res+.5f)/res-.5f;
        bool warp=lifted(-j-1,i);
        float width=.74f+.24f*param[5];
        float a=warp?u:v,b=warp?v:u;
        float crest=cosf(PI*a);
        float pale=warp?0.f:powf(cosf(PI*b),3.f)*powf(max(0.f,cosf(PI*a)),2.f)*(.87f-param[5]*.32f);
        float edge=smoothstep(.33f*width,.52f*width,abs(a));
        float cavity=.75f+.25f*crest-.30f*edge;
        auto set=[&](int c,float f){atlas[4*(x+y*m)+c]=(unsigned char)(255*clamp(f,0.f,1.f));};
        set(0,pale);set(1,.5f+(warp?.83f*u:.12f*u));set(2,.5f+(warp?.14f*v:.74f*v));set(3,cavity);
    }
    textureUnit(6);glBindTexture(GL_TEXTURE_2D,twillMap);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,m,m,0,GL_RGBA,GL_UNSIGNED_BYTE,atlas.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glcall("glGenerateMipmap",GL_TEXTURE_2D);textureUnit(0);
    }
    Mesh mesh;
    constexpr unsigned d=Fabric::divisions*3;
    for(unsigned j=0;j<=d;j++)for(unsigned i=0;i<=d;i++){
        vec3 p={2.f*i/d-1,2.f*j/d-1,0};
        mesh.vertices.push_back({p,{0,0,1},{0,1,0},0,0,1,0,0,1,1,1});
        unsigned a=j*(d+1)+i;
        if(i<d&&j<d)mesh.indices.insert(mesh.indices.end(),{a,a+1,a+d+1,a+d+1,a+1,a+d+2});
    }
    mesh.coarse=mesh.indices;
    return mesh;
}

void checkTarget(){
    if(glcall<unsigned>("glCheckFramebufferStatus",FBO)!=0x8CD5)
        throw runtime_error("Incomplete OpenGL render target");
}
void init(){
    dc=GetDC(view);
    PIXELFORMATDESCRIPTOR f={};
    f.nSize=sizeof(f);f.nVersion=1;f.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
    f.cColorBits=32;f.cDepthBits=24;
    int format=ChoosePixelFormat(dc,&f);
    if(!SetPixelFormat(dc,format,&f)||!wglMakeCurrent(dc,wglCreateContext(dc)))throw runtime_error("OpenGL context");
    program=glcall<unsigned>("glCreateProgram");
    char log[8192]={};
    int ok=0;
    for(unsigned type:{0x8B31u,0x8B30u}){
        string source=readSource(type==0x8B31?"cloth.vert":"cloth.frag");
        if(type==0x8B30)source.replace(source.find("// SCATTER"),10,readSource("scatter.glsl"));
        const char* src=source.c_str();
        unsigned shader=glcall<unsigned>("glCreateShader",type);
        glcall("glShaderSource",shader,1,&src,(int*)nullptr);
        glcall("glCompileShader",shader);
        glcall("glGetShaderiv",shader,0x8B81,&ok);
        if(!ok){glcall("glGetShaderInfoLog",shader,8192,(int*)nullptr,log);throw runtime_error(log);}
        glcall("glAttachShader",program,shader);
        glcall("glDeleteShader",shader);
    }
    glcall("glLinkProgram",program);
    glcall("glGetProgramiv",program,0x8B82,&ok);
    if(!ok){glcall("glGetProgramInfoLog",program,8192,(int*)nullptr,log);throw runtime_error(log);}
    glcall("glUseProgram",program);
    glcall("glGenBuffers",1,&geometry);
    glcall("glGenBuffers",1,&element);
    glcall("glGenBuffers",1,&distant);
    glcall("glGenBuffers",1,&hairBuffer);
    glGenTextures(3,stateMap);glGenTextures(1,&twillMap);
    glGenTextures(1,&shadowMap);
    glBindTexture(GL_TEXTURE_2D,shadowMap);
    glTexImage2D(GL_TEXTURE_2D,0,0x81A6,shadowSize,shadowSize,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
    glTexParameteri(GL_TEXTURE_2D,0x884C,0x884E);
    glTexParameteri(GL_TEXTURE_2D,0x884D,GL_LEQUAL);
    glcall("glGenFramebuffers",1,&depthBuffer);
    glcall("glBindFramebuffer",FBO,depthBuffer);
    glcall("glFramebufferTexture2D",FBO,depthSlot,GL_TEXTURE_2D,shadowMap,0);
    glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);checkTarget();
    glcall("glGenFramebuffers",1,&screen);
    glcall("glGenFramebuffers",1,&resolved);
    glGenTextures(1,&flatDepth);glGenTextures(1,&flatColor);
    glcall("glGenRenderbuffers",1,&colorSamples);
    glcall("glGenRenderbuffers",1,&depthSamples);
    glcall("glBindFramebuffer",FBO,0);
    int maxSamples=1;glGetIntegerv(0x8D57,&maxSamples);
    samples=min(samples,maxSamples);
    glEnable(GL_DEPTH_TEST);
    glEnable(0x809D);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
}

void target(){
    glcall("glBindFramebuffer",FBO,screen);
    if(w==oldW&&h==oldH)return;
    auto attach=[](unsigned id,unsigned slot,unsigned type){
        glcall("glBindRenderbuffer",RBO,id);
        glcall("glRenderbufferStorageMultisample",RBO,samples,type,w,h);
        glcall("glFramebufferRenderbuffer",FBO,slot,RBO,id);
    };
    attach(colorSamples,colorSlot,GL_RGBA8);
    attach(depthSamples,depthSlot,0x81A6);
    checkTarget();
    glcall("glBindFramebuffer",FBO,resolved);
    auto texture=[](unsigned slot,unsigned id,int unit,GLenum fmt,GLenum components){
        textureUnit(unit);
        glBindTexture(GL_TEXTURE_2D,id);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
        glTexImage2D(GL_TEXTURE_2D,0,fmt,w,h,0,components,GL_UNSIGNED_INT,nullptr);
        glcall("glFramebufferTexture2D",FBO,slot,GL_TEXTURE_2D,id,0);
    };
    texture(colorSlot,flatColor,1,GL_RGBA8,GL_RGBA);
    texture(depthSlot,flatDepth,2,0x81A6,GL_DEPTH_COMPONENT);
    textureUnit(0);
    checkTarget();
    glcall("glBindFramebuffer",FBO,screen);
    oldW=w;oldH=h;
}
void bindMesh(unsigned buffer){
    glcall("glBindBuffer",0x8892,buffer);
    int offset=0;
    for(unsigned i=0;i<5;i++){
        int size=i<3?3:4;
        glcall("glEnableVertexAttribArray",i);
        glcall("glVertexAttribPointer",i,size,GL_FLOAT,0,int(sizeof(Vertex)),(void*)(uintptr_t(offset)*sizeof(float)));
        offset+=size;
    }
}
void upload(){
    auto mesh=mode==4&&!modelOnly?denimMesh():weave();
    auto send=[](unsigned target,unsigned buffer,auto& v){
        glcall("glBindBuffer",target,buffer);
        glcall("glBufferData",target,ptrdiff_t(v.size()*sizeof(v[0])),v.data(),0x88E4);
    };
    send(0x8892,geometry,mesh.vertices);
    send(0x8892,hairBuffer,mesh.hairs);
    send(0x8893,element,mesh.indices);
    send(0x8893,distant,mesh.coarse);
    distantCount=int(mesh.coarse.size());
    triangles=int(mesh.indices.size()/3);
    hairCount=int(mesh.hairs.size());
}
void saveFrame(const wstring& path){
    vector<unsigned> buf(w*h);
    glReadPixels(0,0,w,h,0x80E1,GL_UNSIGNED_BYTE,buf.data());
    if(glGetError()!=GL_NO_ERROR||all_of(buf.begin(),buf.end(),[&](unsigned a){return a==buf.front();}))throw runtime_error("Invalid frame");
    gp::Bitmap bmp(w,h,-4*w,PixelFormat32bppRGB,(BYTE*)&buf[(h-1)*w]);
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    if(bmp.Save(path.c_str(),&png)!=gp::Ok)throw runtime_error("PNG export failed");
}

// Preserve the 4:3 photo crop on any window shape.
struct PhotoRect {
    int width=min(w,h*4/3),height=min(h,w*3/4);
    int left=(w-width)/2,bottom=(h-height)/2;
    void apply()const{
        glClearColor(.058f,.082f,.094f,1);
        glClear(GL_COLOR_BUFFER_BIT);glViewport(left,bottom,width,height);
    }
};
unsigned photoTexture;
vector<unsigned> photoPixels;
int photoStage=0;
void uploadPhoto(){
    if(!photoTexture)glGenTextures(1,&photoTexture);
    textureUnit(7);glBindTexture(GL_TEXTURE_2D,photoTexture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,Jeans::width,Jeans::height,0,0x80E1,GL_UNSIGNED_BYTE,photoPixels.data());
    textureUnit(0);
}
float zoom(){return photoMode()?Jeans::lens(param[0]):.98f*min(1.f,float(w)/max(1,h))*exp2f(5.52f*param[0]);}
void render(bool save=false,wstring dest=L"",bool present=true){
    if(!program||w<1||h<1)return;
    if(photoMode()&&photoStage&&!save){
        glcall("glBindFramebuffer",FBO,0);PhotoRect{}.apply();
        glDisable(GL_DEPTH_TEST);
        glcall("glUniform1i",glcall<int>("glGetUniformLocation",program,"surfaceColor"),7);
        glcall("glUniform1i",glcall<int>("glGetUniformLocation",program,"pass"),5);
        glDrawArrays(GL_TRIANGLES,0,3);
        glEnable(GL_DEPTH_TEST);
        if(present)SwapBuffers(dc);
        return;
    }
    static bool dense=false;
    if(dense!=(mode==4&&!modelOnly)){dense=!dense;dirty=true;}
    updateFabric();
    if(dirty){upload();dirty=false;materialDirty=true;}
    if(materialDirty){calibrate();materialDirty=false;}
    auto loc=[](const char* key){return glcall<int>("glGetUniformLocation",program,key);};
    auto scalar=[&](const char* key,float x){glcall("glUniform1f",loc(key),x);};
    auto flag=[&](const char* key,int x){glcall("glUniform1i",loc(key),x);};
    auto vector3=[&](const char* key,vec3 x){glcall("glUniform3f",loc(key),x.x,x.y,x.z);};
    vec3 F={-sinf(yaw)*cosf(elevation),-sinf(elevation),-cosf(yaw)*cosf(elevation)};
    vec3 R=unit(cross(F,{0,1,0})),U=cross(R,F);
    if(photoMode()){
        Jeans::Camera c(yaw,elevation,px,py);
        F=c.forward;R=c.right;U=c.up;
    }
    vector3("rightDir",R);vector3("upDir",U);vector3("forwardDir",F);
    vector3("eye",R*px+U*py-F*3.15f);
    float angle=param[1]*tau;
    vec3 sun=photoMode()?Jeans::light(param[1]):unit({cosf(angle),sinf(angle),.96f});
    vec3 sx=unit(cross({0,1,0},sun));
    vector3("sun",sun);vector3("sunX",sx);vector3("sunY",cross(sun,sx));
    scalar("zoom",zoom());scalar("aspect",photoMode()?4.f/3:float(w)/h);
    flag("photoMode",photoMode());flag("macroBend",photoMode()&&macroBend);scalar("curvature",curvature());
    scalar("pickCount",photoMode()?864.f/Jeans::spacing:672.f);
    flag("positions",3);flag("axesX",4);flag("axesY",5);flag("atlas",6);
    flag("denim",dense);flag("fluff",looseFibers);scalar("repeatSize",float(n));
    flag("knit",mode==3);flag("shadows",shadows&&!modelOnly);flag("modelOnly",modelOnly);
    scalar("shine",param[2]);scalar("psi",mat.psi);scalar("diameter",mat.width);
    scalar("alpha",mat.alpha);scalar("beta",mat.beta);scalar("kappa",mat.kappa);
    scalar("smoothing",mat.smoothing);scalar("bandWidth",mat.bandWidth);
    glcall("glUniform2f",loc("weights"),mat.weight[0],mat.weight[1]);
    for(int i=0;i<2;i++){
        auto c=colors[i];
        auto linear=[](int s){return powf(s/255.f,2.2f);};
        vector3(i?"B":"A",{linear(GetRValue(c)),linear(GetGValue(c)),linear(GetBValue(c))});
    }
    flag("surfaceColor",1);flag("surfaceDepth",2);
    // Reduced topology for subpixel details. Same positions, curve frames
    // and float coordinates in both passes, no rebuild when orbiting.
    bool farView=zoom()*h<4550.f;
    glcall("glBindBuffer",0x8893,farView?distant:element);
    int count=farView?distantCount:triangles*3;
    bindMesh(geometry);
    if(shadows&&!modelOnly){
        glBindTexture(GL_TEXTURE_2D,0);
        glcall("glBindFramebuffer",FBO,depthBuffer);
        glViewport(0,0,shadowSize,shadowSize);
        glClear(GL_DEPTH_BUFFER_BIT);
        flag("pass",0);
        glDrawElements(GL_TRIANGLES,count,GL_UNSIGNED_INT,nullptr);
    }
    target();
    glBindTexture(GL_TEXTURE_2D,shadowMap);
    glViewport(0,0,w,h);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    flag("pass",2);glDrawArrays(GL_TRIANGLES,0,3);
    glEnable(GL_DEPTH_TEST);
    if(!dense)glEnable(GL_CULL_FACE);
    flag("pass",1);
    glDrawElements(GL_TRIANGLES,count,GL_UNSIGNED_INT,nullptr);
    glDisable(GL_CULL_FACE);
    if(looseFibers&&!modelOnly&&!dense){
        flag("pass",3);
        glDepthMask(GL_FALSE);glEnable(GL_BLEND);
        bindMesh(hairBuffer);
        glDrawArrays(GL_LINES,0,hairCount);
        glDisable(GL_BLEND);glDepthMask(GL_TRUE);
    }
    glcall("glBindFramebuffer",0x8CA9,resolved);
    glcall("glBlitFramebuffer",0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT,GL_NEAREST);
    glcall("glBindFramebuffer",FBO,0);
    glDisable(GL_DEPTH_TEST);
    if(photoMode())PhotoRect{}.apply();
    flag("pass",4);
    glDrawArrays(GL_TRIANGLES,0,3);
    glEnable(GL_DEPTH_TEST);
    if(save)saveFrame(dest.empty()?L"build/test"+to_wstring(mode)+L".png":dest);
    if(present)SwapBuffers(dc);
}
