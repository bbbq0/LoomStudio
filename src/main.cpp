#define NOMINMAX
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <gl/gl.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <string>
#include <filesystem>
#include <stdexcept>
using namespace std;
namespace gp=Gdiplus;
constexpr int bar=312,grid=256;
HWND win,view;
HDC dc;
int n=8,mode=1,drag=-1,w,h;
bool cells[32][32],ink,dirty=true;
COLORREF colors[]={RGB(48,103,113),RGB(237,195,143)};
float param[]={.244f,.378f,.48f,.53f,.62f,.65f};
const wchar_t* labels[]={L"Zoom",L"Light direction",L"Luster",L"Fiber twist",L"Drape",L"Yarn width"};
float px=0,py=0;
int lastX,lastY;
void preset(int k){
 if(k==4){
  colors[0]=RGB(42,71,107);colors[1]=RGB(216,205,180);
  param[0]=.239f;param[1]=.422f;param[2]=.39f;param[3]=.48f;param[4]=.79f;param[5]=.81f;
  px=py=0;
 }
 mode=k;
 for(int y=0;y<n;y++)for(int x=0;x<n;x++)
 cells[y][x]=k==4?(x+y)%4!=0:k==0?(x+y)%2:k==1?(x-y+32)%4<2:k==2?(x+3*y)%8!=0:(x/2+y/2)%2;
 dirty=true;
}
#include "renderer.h"

constexpr int panelHeight=985;
void refresh();
void files(int key);
#include "trace.h"
#include "compare.h"
#include "gpu.h"
#include "preview.h"
void toggle(int i);
void loadJeans(){
 if(wind)toggle(0);
 n=8;preset(4);photo=true;macroBend=true;modelOnly=false;
 looseFibers=shadows=true;scatterEvents=5;
 colors[0]=Jeans::warp;colors[1]=Jeans::weft;
 for(int j=0;j<n;j++)for(int i=0;i<n;i++)cells[j][i]=Jeans::warpOnTop(i,j);
 param[0]=Jeans::magnification;param[1]=Jeans::azimuth;param[2]=Jeans::shine;
 param[3]=Jeans::twist;param[4]=Jeans::bend;param[5]=Jeans::bulk;
 yaw=Jeans::yaw;elevation=Jeans::elevation;px=py=0;
 sceneChanged();
}
void macroView(){
 if(wind)toggle(0);
 photo=macroBend=true;modelOnly=false;
 px=py=0;yaw=-.17f;elevation=-.31f;
 param[0]=mode==3?.566f:mode==4?.84f:.63f;
 param[4]=.5f;
 sceneChanged();
}
void togglePhoto(){
 photo=!photoMode();modelOnly=false;
 if(!photo)macroBend=false;
 sceneChanged();
}

int panelY(int y){return h<panelHeight&&h>0?y*panelHeight/h:y;}
HFONT font,title;
void panel(HDC target){
 HDC g=CreateCompatibleDC(target);
 HBITMAP bm=CreateCompatibleBitmap(target,bar,panelHeight);
 auto old=SelectObject(g,bm);
 auto fill=[&](int x,int y,int a,int b,COLORREF c){
  RECT r{x,y,x+a,y+b};SetDCBrushColor(g,c);FillRect(g,&r,(HBRUSH)GetStockObject(DC_BRUSH));};
 auto label=[&](int x,int y,wstring s){
  TextOut(g,x,y,s.c_str(),int(s.size()));};
 COLORREF bg=RGB(249,247,241),fg=RGB(30,46,47),muted=RGB(221,223,214),accent=RGB(24,97,92);
 fill(0,0,bar,panelHeight,bg);SetBkMode(g,TRANSPARENT);SetTextColor(g,fg);
 SelectObject(g,title);label(26,15,L"Loom Studio");SelectObject(g,font);
 fill(198,19,86,28,modelOnly?accent:muted);
 SetTextColor(g,modelOnly?RGB(255,255,255):fg);
 label(207,23,modelOnly?L"Model [M]":L"Studio [M]");
 const wchar_t* names[]={L"Plain",L"Twill",L"Satin",L"Knit",L"Denim"};
 for(int i=0;i<5;i++){
  fill(28+i*51,62,50,32,i==mode?accent:muted);
  SetTextColor(g,i==mode?RGB(255,255,255):fg);label((i==4?30:35)+i*51,68,names[i]);
 }
 SetTextColor(g,fg);
 label(28,105,mode==3?L"Stitch color":L"Lift plan");
 label(164,105,to_wstring(n)+L" x "+to_wstring(n));
 fill(228,102,26,24,muted);fill(258,102,26,24,muted);label(236,103,L"-");label(265,103,L"+");
 int d=grid/n;
 for(int y=0;y<n;y++)for(int x=0;x<n;x++)
 fill(28+x*d,136+y*d,d-1,d-1,colors[!cells[y][x]]);
 for(int i=0;i<2;i++){
  fill(28+i*132,406,28,24,colors[i]);label(64+i*132,408,mode==3?(i?L"Yarn B":L"Yarn A"):(i?L"Weft":L"Warp"));
 }
 fill(28,444,122,32,muted);label(41,450,L"Import image");
 fill(158,444,126,32,muted);label(169,450,L"Invert pattern");
 for(int i=0;i<6;i++){
  int y=493+i*39;
  label(28,y,i==3?(param[3]<.005f?L"Fiber twist / Filament":L"Fiber twist / Staple"):(i==4&&photoMode()&&macroBend?L"Macro bend":labels[i]));label(244,y,to_wstring(int(param[i]*100+.5f)));
  fill(28,y+25,256,3,muted);
  int a=int(param[i]*256);fill(28,y+25,a,3,accent);fill(24+a,y+21,9,11,accent);
 }
 for(int i=0;i<3;i++){
  bool active=i==0?wind:i==1?looseFibers:shadows;
  if(i>0&&modelOnly)active=false;
  fill(28+87*i,734,82,29,active?accent:muted);
  SetTextColor(g,active?RGB(255,255,255):fg);
  label(39+i*87,739,i==0?L"Wind":i==1?L"Fibers":L"Shadows");
 }
 SetTextColor(g,fg);
 label(28,771,L"Drag: pan    Right drag: orbit");
 label(28,790,L"Wheel: zoom    R: fit    Space: wind");
 label(28,809,L"Ctrl+S save    Ctrl+O open    Ctrl+E PNG");
 bool busy=exporting();
 fill(28,836,busy?256:144,30,accent);SetTextColor(g,RGB(255,255,255));
 int percent=activeTrace?activeTrace->rows.load()*100/activeTrace->height:0;
 if(refining&&activeTrace){
  int pass=activeTrace->passNumber;
  percent=pass==3?12+percent*88/100:pass==2?2+percent/10:percent/50;
 }
 label(37,841,busy?L"Saving "+to_wstring(percent)+L"%   Esc to cancel":L"Ray trace PNG [T]");
 if(!busy){
  fill(176,836,108,30,muted);SetTextColor(g,fg);
  label(184,841,scatterEvents==1?L"Single [B]":L"Multiple [B]");
 }
 fill(28,873,110,30,photoMode()?accent:muted);
 SetTextColor(g,photoMode()?RGB(255,255,255):fg);
 label(46,878,L"Photo [P]");
 fill(142,873,142,30,muted);SetTextColor(g,fg);
 label(170,878,L"Macro [A]");
 if(!busy){
  fill(28,910,115,29,gpuRequested()?accent:muted);
  SetTextColor(g,gpuRequested()?RGB(255,255,255):fg);
  label(gpuRequested()?35:51,915,gpuRequested()?L"CPU + GPU [G]":L"CPU [G]");
  SetTextColor(g,fg);
  if(photoMode()){
   SetTextColor(g,accent);
   wstring status=gpuFallback?L"CPU fallback":wind?L"Pause to refine":photoStage==3?L"Ready  36 spp":
       showingCurrent()?L"Refining "+to_wstring(percent)+L"%":L"Live preview";
   label(153,915,status);
  }else label(151,915,L"Photo renderer");
 }
 fill(28,947,125,29,muted);fill(157,947,127,29,muted);SetTextColor(g,fg);
 label(42,952,L"Load jeans [L]");label(167,952,L"Example [J]");
 RECT back{0,0,bar,h};SetDCBrushColor(target,bg);FillRect(target,&back,(HBRUSH)GetStockObject(DC_BRUSH));
 SetStretchBltMode(target,HALFTONE);
 StretchBlt(target,0,0,bar,min(panelHeight,h),g,0,0,bar,panelHeight,SRCCOPY);
 SelectObject(g,old);DeleteObject(bm);DeleteDC(g);
}
void picture(){
 wchar_t file[4096]={};OPENFILENAME of={sizeof(of)};
 of.hwndOwner=win;of.lpstrFile=file;of.nMaxFile=4096;
 of.lpstrFilter=L"Pictures\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0";
 of.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
 if(!GetOpenFileName(&of))return;
 gp::Bitmap src(file),thumbnail(n,n);
 if(src.GetLastStatus()!=gp::Ok){MessageBox(win,L"Cannot decode image",L"Import",0);return;}
 {gp::Graphics g(&thumbnail);g.Clear(gp::Color::White);
 g.SetInterpolationMode(gp::InterpolationModeHighQualityBicubic);g.DrawImage(&src,0,0,n,n);}
 for(int y=0;y<n;y++)for(int x=0;x<n;x++){
  gp::Color c;thumbnail.GetPixel(x,y,&c);
  cells[y][x]=3*c.GetR()+6*c.GetG()+c.GetB()<1280;
 }
 dirty=true;
}
void refresh(){
 RECT r{0,0,bar,h};InvalidateRect(win,&r,FALSE);
}
void toggle(int i){
 if(i>0)modelOnly=false;
 if(i==0){
  if(!wind&&photoMode()&&macroBend)macroBend=false;
  wind=!wind;
  if(wind)SetTimer(win,1,16,nullptr);else KillTimer(win,1);
 }else if(i==1)looseFibers=!looseFibers;
 else shadows=!shadows;
}
void edit(int x,int y,bool start){
 if(start?x<bar:drag<7)y=panelY(y);
 if(start){
  if(x>=bar){drag=7;lastX=x;lastY=y;}
  else if(x<28||x>=284)return;
  else if(y>=19&&y<47&&x>=198)modelOnly=!modelOnly;
  else if(y>=62&&y<94){int next=min(4,(x-28)/51);preset(next);modelOnly=false;if(next==4)macroBend=false;}
  else if(y>=102&&y<127&&x>=228){
   int m=clamp(x<256?n/2:n*2,4,32);
   for(int j=0;j<m;j++)for(int i=0;i<m;i++)cells[j][i]=cells[j%n][i%n];
   n=m;dirty=true;
  }else if(y>=136&&y<392){drag=6;ink=!cells[(y-136)*n/256][(x-28)*n/256];}
  else if(y>=406&&y<431){
   int i=x>=156;static COLORREF custom[16]={};
   CHOOSECOLOR c={sizeof(c)};c.hwndOwner=win;c.lpCustColors=custom;c.rgbResult=colors[i];c.Flags=CC_RGBINIT|CC_FULLOPEN;
   if(!ChooseColor(&c)||c.rgbResult==colors[i])return;
   colors[i]=c.rgbResult;
  }else if(y>=444&&y<476){
   if(x<156)picture();
   else{for(auto& row:cells)for(bool& v:row)v=!v;dirty=true;}
  }else if(y>=493&&y<727)drag=(y-493)/39;
  else if(y>=734&&y<763)toggle((x-28)/87);
  else if(y>=836&&y<866&&!exporting()){
   if(x>=176)scatterEvents=6-scatterEvents;else{files('T');return;}
  }else if(y>=873&&y<903){if(x>=142)macroView();else togglePhoto();return;}
  else if(y>=910&&y<939&&x<143&&!exporting()){toggleGPU();}
  else if(y>=947&&y<976){if(x<155)loadJeans();else if(!exporting())files('J');return;}
  else return;
  if(drag>=0)SetCapture(win);
 }
 if(drag>=7&&x==lastX&&y==lastY)return;
 if(drag==8){
  yaw=clamp(yaw-(x-lastX)*.008f,-1.28f,1.28f);
  elevation=clamp(elevation+(y-lastY)*.008f,-1.05f,1.05f);
  lastX=x;lastY=y;
 }else if(drag==7){
  float k=6.3f/(zoom()*max(1,photoMode()?PhotoRect{}.height:h));
  px=clamp(px-(x-lastX)*k,-1.15f,1.15f);
  py=clamp(py+(y-lastY)*k,-1.15f,1.15f);
  lastX=x;lastY=y;
 }else if(drag==6){
  if(x>=28&&x<284&&y>=136&&y<392){
   cells[(y-136)*n/256][(x-28)*n/256]=ink;dirty=true;}
 }else if(drag>=0){
  param[drag]=clamp((x-28)/256.f,0.f,1.f);if(drag==5)dirty=true;if(drag==3)materialDirty=true;
 }
 sceneChanged();
}

void pattern(filesystem::path path,bool save){
 if(save){
  ofstream out(path);
  if(photoMode())out<<setprecision(9);
  out<<(photoMode()?"LOOM2 ":"LOOM1 ")<<n<<' '<<mode<<' '<<colors[0]<<' '<<colors[1]<<'\n';
  for(int i=0;i<6;i++)out<<(i?" ":"")<<param[i];
  out<<'\n';
  for(int j=0;j<n;j++){
   for(int i=0;i<n;i++)out<<cells[j][i];
   out<<'\n';
  }
  if(photoMode())out<<yaw<<' '<<elevation<<' '<<px<<' '<<py<<' '<<macroBend<<' '<<looseFibers<<' '<<shadows<<' '<<scatterEvents<<'\n';
  out.close();if(!out)throw runtime_error("Could not write pattern");
 }else{
  ifstream in(path);string tag;int m,k;COLORREF a,b;float values[6];char data[1024];
  runtime_error error("Invalid pattern");
  if(!(in>>tag>>m>>k>>a>>b)||(tag!="LOOM1"&&tag!="LOOM2")||(m!=4&&m!=8&&m!=16&&m!=32)||k<0||k>4)throw error;
  for(float& v:values)if(!(in>>v)||!(v>=0&&v<=1))throw error;
  for(int i=0;i<m*m;i++)if(!(in>>data[i])||(data[i]!='0'&&data[i]!='1'))throw error;
  float a0=0,a1=0,x=0,y=0;bool bent=false,lint=true,castShadow=true;int depth=5;
  if(tag=="LOOM2"&&(!(in>>a0>>a1>>x>>y>>bent>>lint>>castShadow>>depth)
       ||!(abs(a0)<=1.281f&&abs(a1)<=1.051f&&abs(x)<=1.151f&&abs(y)<=1.151f)
       ||(depth!=1&&depth!=5)))throw error;
  photo=tag=="LOOM2";macroBend=bent;
  if(photo){
    if(wind)toggle(0);
    yaw=a0;elevation=a1;modelOnly=false;looseFibers=lint;shadows=castShadow;scatterEvents=depth;
    fabric.drape=-1;
  }
  n=m;mode=k;colors[0]=a;colors[1]=b;copy(values,values+6,param);
  for(int i=0;i<n*n;i++)cells[i/n][i%n]=data[i]=='1';
  dirty=true;px=x;py=y;
 }
}
void files(int key){
 wchar_t file[4096]={};OPENFILENAME of={sizeof(of)};
 of.hwndOwner=win;of.lpstrFile=file;of.nMaxFile=4096;
 of.lpstrFilter=(key=='E'||key=='T'||key=='J')?L"PNG image\0*.png\0":L"Loom pattern\0*.loom\0";
 of.lpstrDefExt=(key=='E'||key=='T'||key=='J')?L"png":L"loom";
 of.Flags=OFN_NOCHANGEDIR|(key=='O'?OFN_FILEMUSTEXIST:OFN_OVERWRITEPROMPT);
 if(key=='J'){wcscpy_s(file,L"Jeans example.png");of.lpstrTitle=L"Render jeans example - 960 x 720";}
 if(!(key=='O'?GetOpenFileName(&of):GetSaveFileName(&of)))return;
 try{
  if(key=='J')startTrace(file,jeansExample());
  else if(key=='T')startTrace(file);
  else if(key=='E'){
   if(photoMode()&&photoStage)TraceScene::writePNG(file,Jeans::width,Jeans::height,photoPixels);
   else render(true,file);
  }else{pattern(file,key=='S');if(key=='O')sceneChanged();}
  refresh();
 }catch(exception& e){MessageBoxA(win,e.what(),"Loom Studio",MB_ICONERROR);}
}

LRESULT CALLBACK proc(HWND a,UINT m,WPARAM b,LPARAM l){
 switch(m){
 case WM_TIMER:{
  if(b==2){traceStatus();return 0;}
  if(b==3){idlePhoto();return 0;}
  static ULONGLONG last=0;
  auto now=GetTickCount64();
  if(wind&&!IsIconic(a)){fabric.advance(last?min(.066f,float(now-last)*.001f):.016f);render();}
  last=now;return 0;
 }
 case WM_RBUTTONDOWN:
  if(short(LOWORD(l))>=bar){drag=8;lastX=short(LOWORD(l));lastY=short(HIWORD(l));SetCapture(win);}
  return 0;
 case WM_KEYDOWN:
  if(b=='G'&&!exporting()&&!(l&(1<<30))){toggleGPU();sceneChanged();}
  if(b=='A'&&!(l&(1<<30)))macroView();
  if(b=='P'&&!(l&(1<<30)))togglePhoto();
  if(b=='L'&&!(l&(1<<30)))loadJeans();
  if(b=='B'&&!exporting()&&!(l&(1<<30))){scatterEvents=6-scatterEvents;sceneChanged();}
  if(b=='J'&&!exporting()&&!(l&(1<<30)))files('J');
  if(b=='T'&&!exporting()&&!(l&(1<<30)))files('T');
  if(b==VK_ESCAPE)cancelTrace();
  if(b=='M'&&!(l&(1<<30))){modelOnly=!modelOnly;sceneChanged();}
  if(b==VK_HOME){if(wind)toggle(0);fabric.drape=-1;sceneChanged();}
  if(b=='R'){px=py=yaw=elevation=0;param[0]=.244f;sceneChanged();}
  if(b==VK_SPACE&&!(l&(1<<30))){toggle(0);sceneChanged();}
  if((GetKeyState(VK_CONTROL)&0x8000)&&(b=='O'||b=='E'||b=='S'))files(int(b));return 0;
 case WM_SIZE:
  w=LOWORD(l)-bar;h=HIWORD(l);
  if(view&&w>0&&h>0){MoveWindow(view,bar,0,w,h,TRUE);refresh();}
  return 0;
 case WM_GETMINMAXINFO:((MINMAXINFO*)l)->ptMinTrackSize={760,640};return 0;
 case WM_LBUTTONDOWN:edit(short(LOWORD(l)),short(HIWORD(l)),true);return 0;
 case WM_MOUSEMOVE:if(drag>=0)edit(short(LOWORD(l)),short(HIWORD(l)),false);return 0;
 case WM_RBUTTONUP:case WM_LBUTTONUP:ReleaseCapture();drag=-1;return 0;
 case WM_CAPTURECHANGED:drag=-1;return 0;
 case WM_MOUSEWHEEL:param[0]=clamp(param[0]+short(HIWORD(b))/3000.f,0.f,1.f);sceneChanged();return 0;
 case WM_PAINT:{PAINTSTRUCT ps;auto g=BeginPaint(a,&ps);panel(g);render();EndPaint(a,&ps);return 0;}
 case WM_DESTROY:traceStatus(true);PostQuitMessage(0);return 0;
 }
 return DefWindowProc(a,m,b,l);
}
#include "tests.h"
#include "photo-tests.h"
#ifdef MAKE_MOVIE
#include "movie.h"
#endif
int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR arg,int){
 wchar_t exe[32768]={};
 GetModuleFileNameW(nullptr,exe,32768);
 auto folder=filesystem::path(exe).parent_path();
 // Preserve the source build's report paths while allowing a portable EXE.
 if(folder.filename()==L"build")folder=folder.parent_path();
 bool compare=string(arg)=="--compare"||string(arg)=="--draft";
 bool study=string(arg)=="--time-cpu"||string(arg)=="--photo-ui"||string(arg)=="--hybrid-check"||string(arg)=="--studio-check"||string(arg)=="--gpu-check"||string(arg)=="--samples";
 bool test=study||string(arg)=="--verify-photo"||string(arg)=="--test"||string(arg)=="--verify-example"||compare;
 try{
 filesystem::current_path(folder);
 if(test)filesystem::create_directories("build");
 gp::GdiplusStartupInput input;ULONG_PTR token;gp::GdiplusStartup(&token,&input,nullptr);
 font=CreateFont(-15,0,0,0,500,0,0,0,1,0,0,5,0,L"Segoe UI");
 title=CreateFont(-25,0,0,0,650,0,0,0,1,0,0,5,0,L"Segoe UI");
 WNDCLASS wc={};wc.lpfnWndProc=proc;wc.hInstance=instance;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
 wc.lpszClassName=L"LoomStudio";RegisterClass(&wc);
 wc.style=CS_OWNDC;wc.lpszClassName=L"LoomGL";
 wc.lpfnWndProc=[](HWND a,UINT m,WPARAM b,LPARAM l)->LRESULT{
  if(m==WM_NCHITTEST)return HTTRANSPARENT;
  if(m==WM_PAINT){ValidateRect(a,nullptr);render();return 0;}
  return DefWindowProc(a,m,b,l);};
 RegisterClass(&wc);
 preset(4);
 win=CreateWindow(L"LoomStudio",L"Loom Studio  /  3D textile editor",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN, CW_USEDEFAULT,0,1280,min(906,GetSystemMetrics(SM_CYSCREEN)-65),nullptr,nullptr,instance,nullptr);
 RECT r;GetClientRect(win,&r);w=r.right-bar;h=r.bottom;
 view=CreateWindow(L"LoomGL",nullptr,WS_VISIBLE|WS_CHILD,bar,0,w,h,win,nullptr,instance,nullptr);
 init();
#ifdef MAKE_MOVIE
 try{movie();return 0;}catch(exception& e){ofstream("build/movie.txt")<<e.what();return 1;}
#endif
 if(study){studyPhoto(string(arg).substr(2));return 0;}
 if(compare){comparePhoto(string(arg)=="--draft");return 0;}
 if(string(arg)=="--verify-example"){verifyExample();return 0;}
 if(string(arg)=="--verify-photo"){verifyPhoto();return 0;}
 if(test){runTests();return 0;}
 ShowWindow(win,SW_SHOW);
 MSG msg;while(GetMessage(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessage(&msg);}
 }catch(exception& e){if(test)ofstream("build/test.txt",ios::app)<<e.what();else MessageBoxA(nullptr,e.what(),"Loom Studio",MB_ICONERROR);return 1;}
 return 0;
}
