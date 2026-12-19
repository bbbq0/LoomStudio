#define NOMINMAX
#include <windows.h>
#include <gdiplus.h>
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cmath>
using namespace std;
int wmain(int argc,wchar_t**argv){
 Gdiplus::GdiplusStartupInput in;ULONG_PTR token;Gdiplus::GdiplusStartup(&token,&in,nullptr);
 for(int arg=1;arg<argc;arg++){
 Gdiplus::Bitmap img(argv[arg]); int w=img.GetWidth(),h=img.GetHeight();
 if(w<300)return 1;
 printf("%ls  %d x %d\n",argv[arg],w,h);
 vector<float> p(w*h);double r=0,g=0,b=0,z=0,s=0;
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   Gdiplus::Color c;img.GetPixel(i,j,&c);
   r+=c.GetR();g+=c.GetG();b+=c.GetB();
   double y=.2126*c.GetR()+.7152*c.GetG()+.0722*c.GetB();
   p[i+j*w]=float(y);z+=y;s+=y*y;
 }
 double a=w*h;
 printf("RGB %.2f %.2f %.2f   luma %.2f   SD %.2f\n",r/a,g/a,b/a,z/a,sqrt(s/a-z*z/(a*a)));
 // Correlation at a one-repeat offset, without requiring pixel registration
 // between real and synthetic cloth. Use the same sharp center crop for all.
 for(auto shift: {pair<int,int>{24,3},pair<int,int>{-5,11}}){
   double x=0,y=0,xx=0,yy=0,xy=0,m=0;
   for(int j=h/3;j<2*h/3;j++)for(int i=w/3;i<2*w/3;i++){
      double l=p[j*w+i],r=p[(j+shift.second)*w+i+shift.first];
      x+=l;y+=r;xx+=l*l;yy+=r*r;xy+=l*r;m++;
   }
   printf("Central correlation (%d,%d) %.4f\n",shift.first,shift.second,(xy-x*y/m)/sqrt((xx-x*x/m)*(yy-y*y/m)));
 }
 for(int region=0;region<3;region++){
  int x=w*(2+region*3)/10,y=h*45/100;
  double q[71][71]={};
  for(int v=0;v<=35;v++)for(int u=-35;u<=35;u++){
   double sum=0;
   for(int j=y-h/8;j<y+h/8;j++)for(int i=x-w/10;i<x+w/10;i++){
     float d=p[j*w+i]-p[(j+v)*w+i+u];sum+=d*d;
   }q[v][u+35]=sum;
  }
  vector<pair<double,pair<int,int>>> list;
  for(int v=1;v<35;v++)for(int u=1;u<70;u++){
   double k=q[v][u];if(k<min(min(q[v-1][u],q[v+1][u]),min(q[v][u-1],q[v][u+1])))list.push_back({k,{u-35,v}});
  }
  sort(list.begin(),list.end());
  printf("x=%d periodic offsets:",x);
  for(int k=0;k<min(int(list.size()),6);k++)printf(" (%d,%d)",list[k].second.first,list[k].second.second);
  printf("\n");
 }
 }
}
