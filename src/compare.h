#pragma once
// This setup is independent of the photo files. The reference is used
// only by the comparison viewer and the separate measurement tool.
shared_ptr<TraceScene> jeansExample(){
    auto scene=make_shared<TraceScene>(true);
    auto& c=*scene;
    c.repeat=8;c.events=5;c.bulk=Jeans::bulk;c.shine=Jeans::shine;
    c.material.psi=.08f+.74f*Jeans::twist;
    for(int j=0;j<c.repeat;j++)for(int i=0;i<c.repeat;i++)c.plan[j][i]=Jeans::warpOnTop(i,j);
    auto lin=[](int s){return powf(s/255.f,2.2f);};
    int i=0;
    for(auto color:{Jeans::warp,Jeans::weft})
        c.dyes[i++]={lin(GetRValue(color)),lin(GetGValue(color)),lin(GetBValue(color))};
    c.setPhotoCamera(Jeans::yaw,Jeans::elevation,0,0,Jeans::magnification,Jeans::azimuth);
    c.bendSample(2.74f*Jeans::bend);
    return scene;
}
void comparePhoto(bool preview){
    auto scene=jeansExample();auto& c=*scene;

    ofstream out(preview?"build/draft.txt":"build/compare.txt");
    for(int count:{5,1}){
        c.events=count;
        auto start=chrono::steady_clock::now();
        c.save(preview?L"build/draft.png":count==5?L"build/denim-multiple.png":L"build/denim-single.png",preview?4:c.exportStrata());
        auto t=c.totals;
        out<<count<<" events, "<<t.primary<<" primary rays, "<<t.fiber<<" same-yarn fiber transfers, "
           <<t.yarn<<" yarn transfers, "<<chrono::duration<double>(chrono::steady_clock::now()-start).count()<<"s"<<endl;
        auto v=t.optics;
        out<<"Fiber entries "<<v.entered<<", exits "<<v.exited<<", far-side exits "<<v.through
           <<", internal scattering events "<<v.scattered<<", reflections "<<v.reflected
           <<", capped paths "<<v.limited<<endl;
        if(!v.entered||!v.through||!v.scattered||v.exited+v.limited!=v.entered)throw runtime_error("Optics audit");
        if((count==5&&(!t.fiber||!t.yarn))||(count==1&&(t.fiber||t.yarn)))throw runtime_error("Scattering audit");
        if(preview)break;
    }
}
