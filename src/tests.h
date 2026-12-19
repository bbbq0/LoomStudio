#pragma once
// --test exercises the same material code on CPU and the normal GPU passes.
void requireTest(bool ok,const char* msg){
    if(!ok)throw runtime_error(msg);
}
void opticsTests(ostream& report){
    auto eval=[](vec3 light,vec3 viewDir,float twist,float x=0,float y=0){
        return scattering(light,viewDir,x,y,.8f,1.f,.6f,0.f,twist,.045f,3.3f,.16f,.29f,0.f);
    };
    vec3 axis(0,0,1);
    // At normal incidence R+r = span/(2 sin(limit)), attenuation = 1/(8 pi).
    // These constants use a separate angular integration of the phase density.
    requireTest(fabs(eval(axis,axis,0)-.00410034244682f)<1.e-7f,"Filament normal incidence");
    requireTest(fabs(eval(axis,axis,.47f)-.00295784079773f)<1.e-7f,"Staple normal incidence");
    requireTest(eval(axis,axis,.47f,.4f)==0 && eval(axis,axis,0,0,.4f)==0,"Band clipping");
    requireTest(eval(axis,axis*(-1),.47f)==0,"Hemisphere rejection");
    for(float k:{-.75f,-.1f,0.f,.2f}){
        float radius=conicRadius(.33f,.6f,k,.8f,1.f);
        requireTest(isfinite(radius)&&radius>0,"Conic radius");
    }
    for(float psi:{0.f,.47f}){
        int nonzero=0;
        for(int i=0;i<1024;i++){
            vec3 a=unit({sinf(i*.012f),cosf(i*.054f),1});
            vec3 b=unit({sinf(i*.018f),cosf(i*.023f),1});
            float x=eval(a,b,psi);
            requireTest(isfinite(x)&&x>=0 && fabsf(x-eval(b,a,psi))<1.e-6f,"BRDF reciprocity");
            if(x>0)nonzero++;
        }
        requireTest(nonzero>0,"Missing highlights");
    }
    report<<"Both lobes: normal incidence, band clipping, domain, curvature and reciprocity passed"<<endl;
}
void cottonTests(ostream& report){
    vec3 out;
    const float m=cotton::index;
    float R=cotton::interfaceRay({0,0,-1},{0,0,1},1/m,out);
    requireTest(abs(R-(m-1)*(m-1)/((m+1)*(m+1)))<1.e-6f&&out.z<-.9999f,"Fresnel normal");
    cotton::interfaceRay({.6f,0,-.8f},{0,0,1},1/m,out);
    requireTest(fabsf(out.x*m-.6f)<1.e-6f,"Snell angle");
    requireTest(cotton::interfaceRay({.8f,0,-.6f},{0,0,1},m,out)==1,"Total internal reflection");
    vec3 c=cotton::attenuate({1,1,1},{2,1,0},.5f);
    requireTest(abs(c.x-expf(-1))<1.e-6f&&c.x<c.y&&c.z==1,"Spectral extinction");
    MicroWeave::Strand s={{0,0,0},{1,0,0},1,.025f,1,0,0};
    requireTest(abs(cotton::boundary(s,{.5f,0,.025f},{0,0,-1})-.05f)<1.e-6f,"Fiber diameter");
    requireTest(abs(cotton::boundary(s,{.5f,0,0},{1,0,0})-.525f)<1.e-6f,"Fiber end");
    // A ray crossing a seam between two coaxial pieces must emerge
    // parallel to its initial direction through the opposite wall.
    MicroWeave tube;tube.repeat=4;tube.pitch=1;tube.fibers.resize(48);
    s.id=1;tube.fibers[0]=s;s.start.x=1;tube.fibers[1]=s;
    struct Straight {float next(){return .99f;}} path;
    vec3 p(.995f,0,.025f),d(.6f,0,-.8f),flux(1,1,1);
    cotton::Counters audit;
    bool escaped=cotton::trace(tube,0,p,d,{0,0,1},{.18f,.47f,.88f},flux,path,audit);
    requireTest(escaped&&audit.entered==1&&audit.exited==1&&audit.through==1&&audit.scattered==0
        &&p.x>1&&p.z<-.025f&&abs(d.x-.6f)<.0001f&&flux.x<flux.y&&flux.y<flux.z&&flux.z<1,
        "Connected fiber refraction");
    TraceScene::Random rng{448238};
    float mean=0;
    for(int j=0;j<16000;j++)mean+=cotton::phase({0,0,1},rng).z;
    requireTest(abs(mean/16000-.46f)<.02f,"Scattering distribution");
    report<<"Cotton: Fresnel, refraction, TIR, extinction, connected fiber transmission and phase distribution passed"<<endl;
}
void sidebarPreview(){
    HDC g=CreateCompatibleDC(dc);
    HBITMAP bitmap=CreateCompatibleBitmap(dc,bar,h);
    auto previous=SelectObject(g,bitmap);
    panel(g);SelectObject(g,previous);DeleteDC(g);
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    {gp::Bitmap out(bitmap,nullptr);
     requireTest(out.Save(L"build/sidebar.png",&png)==gp::Ok,"Sidebar PNG");}
    DeleteObject(bitmap);
}
void comparisonTests(ostream& report){
    auto capture=[](){
        vector<unsigned> buf(w*h);
        glReadPixels(0,0,w,h,0x80E1,GL_UNSIGNED_BYTE,buf.data());
        requireTest(glGetError()==GL_NO_ERROR,"Frame readback");
        return buf;
    };
    auto original=capture();
    auto compare=[&](const char* name){
        render(false,L"",false);
        auto current=capture();
        size_t changed=0;
        for(int i=0;i<w*h;i++)if(current[i]!=original[i])++changed;
        requireTest(changed>100,name);
        report<<name<<": "<<changed<<" pixels changed"<<endl;
    };
    shadows=false;compare("Self shadows and contact");shadows=true;
    looseFibers=false;compare("Flyaways");looseFibers=true;
    auto state=fabric;
    fabric.advance(.18f);compare("Wind");fabric=state;fabric.changed=true;
    float old=yaw;yaw=.75f;compare("Orbit");yaw=old;
    modelOnly=true;compare("Model view");modelOnly=false;
}
void runTests(){
    ofstream report("build/test.txt");
    report<<glGetString(GL_RENDERER)<<endl;
    opticsTests(report);cottonTests(report);
    sidebarPreview();
    preset(4);pattern("build/denim.loom",true);preset(1);pattern("build/denim.loom",false);
    requireTest(mode==4&&cells[0][1]&&!cells[0][0],"Denim round trip");
    render(true,L"build/denim.png");
    param[0]=.087f;render(true,L"build/distance.png");
    param[0]=.53f;render(true,L"build/texture.png");
    param[0]=.239f;
    float peak=0,avg=0,peakShear=0,peakPinned=0;
    auto restState=fabric.particles;
    double start=chrono::duration<double>(chrono::steady_clock::now().time_since_epoch()).count();
    for(int frame=0;frame<180;frame++){
        fabric.advance(1.f/60);
        float sum=0;int edges=0;
        for(auto& link:fabric.links)if(link.rest<1.5f*fabric.spacing){
            vec3 delta=fabric.particles[link.a].p-fabric.particles[link.b].p;
            float strain=fabsf(length(delta)/link.rest-1);
            requireTest(isfinite(strain),"Non-finite cloth state");
            if(link.rest==fabric.spacing){peak=max(peak,strain);sum+=strain;edges++;}
            else peakShear=max(peakShear,strain);
        }
        avg=max(avg,sum/edges);
        for(int i=0;i<fabric.nodes;i++)if(!fabric.particles[i].inv)
            peakPinned=max(peakPinned,length(fabric.particles[i].p-restState[i].p));
        if(frame==85){param[0]=.16f;render(true,L"build/wind.png");param[0]=.239f;}
    }
    double end=chrono::duration<double>(chrono::steady_clock::now().time_since_epoch()).count();
    report<<"Cloth 3s: max mean absolute edge strain "<<avg*100<<"%, peak "<<peak*100
          <<"%, peak diagonal "<<peakShear*100<<"%, anchor drift "<<peakPinned
          <<", elapsed "<<end-start<<"s"<<endl;
    requireTest(avg<.005f&&peak<.05f&&peakPinned==0,"Excessive cloth strain");
    param[0]=.15f;render(true,L"build/denim-distance.png");
    {
        auto ray=make_unique<TraceScene>();
        ray->save(L"build/ray-denim.png",ray->exportStrata());
        auto totals=ray->totals;
        auto v=totals.optics;
        requireTest(v.scattered&&v.through&&v.exited+v.limited==v.entered&&v.limited*100<v.entered,"Internal transport");
        requireTest(totals.fiber>0&&totals.yarn>0,"No fiber or yarn transport");
        report<<"Denim paths: "<<totals.fiber<<" fiber transfers, "<<totals.yarn<<" yarn transfers"<<endl;
        ray->events=1;ray->width=216;ray->height=192;
        ray->save(L"build/ray-direct.png",2);
        requireTest(!ray->totals.fiber&&!ray->totals.yarn,"Direct-only transport leaked");
    }
    report<<"Denim ray trace passed"<<endl;
    fabric.drape=-1;
    colors[0]=RGB(48,103,113);colors[1]=RGB(237,195,143);param[4]=.62f;
    for(int i=0;i<4;i++){
        preset(i);
        pattern("build/test.loom",true);
        bool copyCells[32][32];
        memcpy(copyCells,cells,sizeof cells);
        preset(0);pattern("build/test.loom",false);
        requireTest(mode==i&&memcmp(copyCells,cells,sizeof cells)==0,"Round trip");
        render(true);report<<i<<" passed"<<endl;
    }
    report<<"MSAA "<<samples<<"x"<<endl;
    for(int k:{1,3}){
        preset(k);param[0]=.772f;
        render(true,L"build/detail"+to_wstring(k)+L".png");
        report<<"Mode "<<k<<": "<<triangles<<" triangles, "<<hairCount/14<<" fibers"<<endl;
        render(false,L"",false);
        comparisonTests(report);
        {
            auto ray=make_unique<TraceScene>();ray->width=320;ray->height=288;
            ray->save(L"build/ray-test"+to_wstring(k)+L".png",2);
            requireTest(ray->totals.surface>0&&ray->totals.fiber>0,"Missing mesh interreflection");
            report<<"Ray tracing mode "<<k<<" passed with "<<ray->totals.surface<<" extra hits including "
                  <<ray->totals.fiber<<" flyaway transfers"<<endl;
        }
        for(float zoomLevel:{.244f,.772f}){
            param[0]=zoomLevel;
            glFinish();auto start=chrono::steady_clock::now();
            for(int j=0;j<45;j++){fabric.advance(1.f/60);render();}
            glFinish();
            report<<w<<"x"<<h<<" zoom "<<zoomLevel<<" timed frames/sec (incl swap) "
                  <<45/chrono::duration<double>(chrono::steady_clock::now()-start).count()<<endl;
            fabric.drape=-1;
        }
    }
    param[3]=0;materialDirty=true;preset(2);render(true,L"build/filament.png");
    modelOnly=true;render(true,L"build/model.png");
    modelOnly=false;n=32;preset(1);param[0]=.35f;param[3]=1;param[5]=1;
    for(int j=0;j<n;j++)for(int i=0;i<n;i++)cells[i][j]=i==0||j==1;
    render(true,L"build/long-floats.png");
    report<<"32x32 grid and long floats passed"<<endl;
}
void verifyExample(){
    // Exercise the same snapshot and worker as J, from an unrelated setup.
    preset(3);yaw=.53f;param[0]=.8f;scatterEvents=1;looseFibers=false;shadows=false;
    startTrace(L"build/jeans-replay.png",jeansExample());
    traceResult.get();activeTrace.reset();KillTimer(win,2);
    ifstream a("build/denim-multiple.png",ios::binary),b("build/jeans-replay.png",ios::binary);
    requireTest(a&&b&&equal(istreambuf_iterator<char>(a),istreambuf_iterator<char>(),
                         istreambuf_iterator<char>(b),istreambuf_iterator<char>()),"J replay differs");
    ofstream("build/verify-example.txt")<<"J worker and --compare exported identical PNGs from different editor states."<<endl;
}
void verifyPhoto(){
    ofstream report("build/verify-photo.txt");
    // Load the preset, round-trip it through the editor, then use T's
    // normal asynchronous preview and export path. No special scene supplied.
    preset(3);modelOnly=true;scatterEvents=1;shadows=false;looseFibers=false;
    loadJeans();pattern("build/jeans-photo.loom",true);
    // P must preserve a custom design on the hanging mesh. Check pixels
    // after changing the lift plan and the warp color.
    togglePhoto();param[0]=.45f;param[4]=.19f;cells[0][0]=true;
    togglePhoto();render();
    requireTest(photoMode()&&!macroBend&&cells[0][0],"P replaced the design");
    auto reduced=[](){
        TraceScene sample;
        sample.width=240;sample.height=180;
        sample.save({},2,true);
        return sample.published;
    };
    auto first=reduced();
    colors[0]=RGB(155,38,19);cells[2][1]=!cells[2][1];dirty=true;sceneChanged();render();
    auto second=reduced();
    int changed=0;for(size_t i=0;i<first.size();i++)changed+=first[i]!=second[i];
    requireTest(changed>int(first.size()/4),"Ignored edits to hanging denim");
    report<<"Photo on custom drape changed "<<changed<<"/"<<first.size()<<" pixels after yarn and lift edits"<<endl;
    TraceScene::writePNG(L"build/jeans-edited.png",240,180,second);
    photo=macroBend=false;preset(0);yaw=.54f;px=.15f;param[3]=.025f;
    pattern("build/jeans-photo.loom",false);sceneChanged();
    requireTest(photoMode()&&macroBend&&scatterEvents==5&&yaw==Jeans::yaw&&px==0,"Photo round trip");
    render(true,L"build/jeans-live.png");
    sidebarPreview();
    // Check that live controls reach the renderer, including geometry.
    {
        TraceScene current;
        auto fixed=jeansExample();
        requireTest(current.photographic&&current.material.psi==fixed->material.psi&&current.width==960&&
            current.height==720&&current.lens==fixed->lens&&current.fuzz&&current.shadow&&
            length(current.world.front()-fixed->world.front())==0,"Photo scene mismatch");
        colors[0]=RGB(192,69,21);cells[0][0]=!cells[0][0];param[4]=.13f;param[1]=.19f;
        TraceScene edited;
        requireTest(edited.plan[0][0]!=current.plan[0][0]&&edited.dyes[0].x>current.dyes[0].x
            &&length(edited.light-current.light)>.1f&&length(edited.world.front()-current.world.front())>.01f,
            "Photo inputs ignored");
    }
    pattern("build/jeans-photo.loom",false);sceneChanged();
    report<<"Preset, file reload and editable geometry, light, color and plan passed"<<endl;
    idlePhoto();
    requireTest(showingCurrent(),"Idle photo did not start");
    startTrace(L"build/jeans-editor.png");
    requireTest(exporting()&&refining,"Export did not attach");
    int last=0;
    while(activeTrace){
        this_thread::sleep_for(chrono::milliseconds(100));traceStatus();
        if(photoStage>last){
            last=photoStage;render(false,L"",false);
            saveFrame(L"build/jeans-view-"+to_wstring(last)+L".png");
            report<<"Viewport pass "<<last<<" passed"<<endl;
        }
    }
    requireTest(photoStage==3,"Missing full photo");
    startTrace(L"build/jeans-cached.png");
    for(auto path:{"build/jeans-editor.png","build/jeans-cached.png"}){
        ifstream a("build/denim-multiple.png",ios::binary),b(path,ios::binary);
        requireTest(a&&b&&equal(istreambuf_iterator<char>(a),istreambuf_iterator<char>(),
                             istreambuf_iterator<char>(b),istreambuf_iterator<char>()),"Studio export differs");
    }
    sceneChanged();requireTest(!photoStage,"Stale photo");
    idlePhoto();sceneChanged();traceStatus(true);
    requireTest(!activeTrace&&!photoStage,"Preview cancellation");
    report<<"Normal T, cached T and --compare exported identical PNG files. Edit invalidation passed."<<endl;
}
