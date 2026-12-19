#pragma once
// Only the UI thread owns the editor, GL context, job handles and cache.
// The worker samples a frozen TraceScene and publishes complete frames.
shared_ptr<TraceScene> activeTrace;
future<void> traceResult;
bool refining=false;
wstring photoExport;
unsigned editID=0,traceID=0;
bool exporting(){return activeTrace&&(!refining||!photoExport.empty());}
bool showingCurrent(){return refining&&activeTrace&&traceID==editID&&!activeTrace->stop;}
void requestPhoto(){
    KillTimer(win,3);
    if(photoMode()&&!wind&&photoStage!=3)SetTimer(win,3,550,nullptr);
}
void sceneChanged(){
    ++editID;photoStage=0;
    if(refining&&activeTrace&&photoExport.empty())activeTrace->stop=true;
    requestPhoto();refresh();
}
void traceStatus(bool closing=false){
    if(!activeTrace)return;
    auto& t=*activeTrace;
    if(closing)t.stop=true;
    if(traceID==editID&&t.backend==-1&&!closing){
        computeChoice=0;gpuFallback=true;
    }
    bool done=closing||traceResult.wait_for(chrono::milliseconds(0))==future_status::ready;
    if(showingCurrent()){
        lock_guard<mutex> guard(t.frameMutex);
        if(t.stage>photoStage){
            photoPixels=t.published;photoStage=t.stage;uploadPhoto();
        }
    }
    if(!done){refresh();return;}
    KillTimer(win,2);
    try{
        traceResult.get();
        if(!closing&&!t.stop&&!photoExport.empty())
            TraceScene::writePNG(photoExport,t.width,t.height,t.published);
    }catch(exception& e){if(!closing)MessageBoxA(win,e.what(),"Ray trace",MB_ICONERROR);}
    bool needPreview=traceID!=editID||!refining;
    activeTrace.reset();photoExport.clear();refining=false;
    if(!closing){if(needPreview)requestPhoto();refresh();}
}
void startTrace(wstring path,shared_ptr<TraceScene> scene={}){
    if(exporting())return;
    bool progressive=!scene&&photoMode()&&!wind;
    if(progressive&&photoStage==3){
        if(!path.empty())TraceScene::writePNG(path,Jeans::width,Jeans::height,photoPixels);
        return;
    }
    if(progressive&&showingCurrent()){
        if(!path.empty())photoExport=path;
        refresh();return;
    }
    if(activeTrace)traceStatus(true);
    KillTimer(win,3);
    if(!scene){render();scene=make_shared<TraceScene>();}
    traceResult=async(launch::async,[scene,path,progressive]{
        scene->save(path,scene->exportStrata(),progressive);
    });
    activeTrace=scene;refining=progressive;traceID=editID;
    if(progressive)photoExport=path;
    SetTimer(win,2,220,nullptr);refresh();
}
void idlePhoto(){
    if(drag>=0||activeTrace||IsIconic(win))return;
    KillTimer(win,3);
    if(photoMode()&&!wind&&photoStage!=3){
        try{startTrace(L"");}
        catch(exception& e){MessageBoxA(win,e.what(),"Photo preview",MB_ICONERROR);}
    }
}
void cancelTrace(){
    KillTimer(win,3);
    if(activeTrace)activeTrace->stop=true;
}
