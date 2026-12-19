#pragma once
struct Difference {
    double mean=0,blocks=0;
    Difference(string a,string b){
        gp::Bitmap x(wstring(a.begin(),a.end()).c_str()),y(wstring(b.begin(),b.end()).c_str());
        int w=x.GetWidth(),h=x.GetHeight();
        requireTest(w>0&&h>0&&w==y.GetWidth()&&h==y.GetHeight(),"Image dimensions");
        for(int j=0;j<h;j+=8)for(int i=0;i<w;i+=8){
            int delta[3]={};
            for(int v=j;v<min(h,j+8);v++)for(int u=i;u<min(w,i+8);u++){
                gp::Color p,q;x.GetPixel(u,v,&p);y.GetPixel(u,v,&q);
                int d[3]={p.GetR()-q.GetR(),p.GetG()-q.GetG(),p.GetB()-q.GetB()};
                for(int ch=0;ch<3;ch++){mean+=abs(d[ch]);delta[ch]+=d[ch];}
            }
            for(int z:delta)blocks+=abs(z);
        }
        mean/=3*w*h;blocks/=3*w*h;
    }
};
void studyPhoto(const string& task){
    ofstream report("build/"+task+".txt");
    report<<glGetString(GL_RENDERER)<<" / "<<glGetString(GL_VERSION)<<endl;
    if(task=="photo-ui"){
        for(int kind:{0,1,2,3,4}){
            n=8;preset(kind);photo=macroBend=false;
            cells[1][1]=!cells[1][1];
            bool cell=cells[1][1];auto color=colors[0];
            togglePhoto();
            requireTest(photoMode()&&cell==cells[1][1]&&color==colors[0],"P replaced user input");
            macroView();render(false,L"",false);
            TraceScene t;
            requireTest(t.photographic&&t.useGPU==(kind!=4)&&t.knitted==(kind==3)
                    &&t.plan[1][1]==cell&&t.events==5&&t.exportStrata()==6,"Material snapshot");
            toggleGPU();requireTest(gpuRequested()!=t.useGPU,"GPU toggle");computeChoice=-1;
            report<<"P, A, G and snapshot for mode "<<kind<<" passed"<<endl;
        }
        pattern("build/photo-knit.loom",false);
        sceneChanged();render(false,L"",false);sidebarPreview();idlePhoto();
        requireTest(showingCurrent(),"No preview job");
        while(activeTrace&&photoStage==0){
            this_thread::sleep_for(chrono::milliseconds(60));
            traceStatus();
        }
        requireTest(activeTrace&&activeTrace->backend==1&&photoStage>0,"Missing GPU preview");
        render(false,L"",false);saveFrame(L"build/knit-progress.png");
        cells[2][1]=!cells[2][1];sceneChanged();traceStatus(true);
        requireTest(!activeTrace&&photoStage==0,"Stale buffer");
        report<<"Hybrid progressive frame and cancellation passed"<<endl;
        return;
    }
    bool cpuTime=task=="time-cpu";
    bool full=task=="samples"||cpuTime,gpu=task=="gpu-check"||task=="hybrid-check"||task=="samples";
    string names[]={"plain","twill","satin","knit","denim"};
    COLORREF palette[][2]={{RGB(188,144,89),RGB(246,222,179)},
        {RGB(36,100,101),RGB(195,223,204)},{RGB(154,53,61),RGB(241,151,111)},
        {RGB(169,68,42),RGB(231,171,112)}};
    for(int kind:{3,0,1,2,4}){
        if(cpuTime&&kind!=3&&kind!=1)continue;
        if(kind==4){if(full)continue;loadJeans();}
        else{
            n=8;preset(kind);macroView();colors[0]=palette[kind][0];colors[1]=palette[kind][1];
            param[1]=.426f;param[2]=kind==2?.82f:.45f;param[3]=kind==2?.19f:.54f;param[5]=.72f;
            if(kind==3)for(int j=0;j<n;j++)for(int i=0;i<n;i++)
                cells[j][i]=(j!=1&&j!=6)||((i+j)%4==0);
        }
        string name=names[kind];
        pattern("build/photo-"+name+".loom",true);
        photo=macroBend=false;preset((kind+1)%5);
        pattern("build/photo-"+name+".loom",false);
        requireTest(photoMode()&&mode==kind&&macroBend,"Photo round trip");
        render(false,L"",false);
        auto scene=make_shared<TraceScene>();
        if(!full){scene->width=320;scene->height=240;}
        string out="build/"+task+"-"+name+".png";
        scene->useGPU=gpu;scene->hybrid=task!="gpu-check";
        auto start=chrono::steady_clock::now();
        auto job=async(launch::async,[&]{scene->save(wstring(out.begin(),out.end()),full?6:3);});
        job.get();
        report<<name<<" "<<chrono::duration<double>(chrono::steady_clock::now()-start).count()<<"s "
              <<scene->micro.fibers.size()<<" segments, GPU rows "<<scene->gpuRows<<"/"<<scene->height<<" "<<scene->gpuReport<<endl;
        if(cpuTime){
            Difference d("build/samples-"+name+".png",out);
            report<<"Hybrid vs CPU, mean absolute channel error at 1 and 8 px: "<<d.mean<<" "<<d.blocks<<endl;
            requireTest(d.blocks<2.,"Hybrid reference mismatch");
        }
        if(gpu&&!full){
            Difference d("build/studio-check-"+name+".png",out);
            report<<"Mean absolute channel error at 1 and 8 px: "<<d.mean<<" "<<d.blocks<<endl;
            requireTest(d.blocks<4.,"GPU mismatch");
        }
        if(gpu)requireTest(scene->backend==1,"GPU failed");
        else requireTest(scene->totals.optics.through&&scene->totals.optics.scattered&&scene->totals.fiber
            &&scene->totals.yarn,"Fiber transport missing");
    }
}
