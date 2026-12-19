#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
using namespace std;
int mode,n;
float param[6];
bool cells[32][32];
#include "yarns.h"
#include "fabric.h"
int main(){
    for(float drape:{.79f,1.f}){
        fabric.reset(drape);
        for(int i=0;i<65;i++)fabric.step(false);
        float maxerr=0,avg=0,minerr=0,maxdiag=0,midpoint=0;int a=0,b=0,t=0;
        for(int i=0;i<360;i++){
            if(i)fabric.advance(1.f/60);
            float sum=0;int count=0;
            for(auto& l:fabric.links){
                float err=length(fabric.particles[l.a].p-fabric.particles[l.b].p)/l.rest-1;
                if(l.rest==fabric.spacing){
                    if(err>maxerr||err<minerr){
                        if(fabsf(err)>max(maxerr,-minerr)){a=l.a;b=l.b;t=i;}
                        maxerr=max(err,maxerr);minerr=min(err,minerr);
                    }
                    sum+=fabsf(err);count++;
                }else if(l.rest<fabric.spacing*1.5f)maxdiag=max(maxdiag,fabsf(err));
            }
            for(int y=0;y<40;y++)for(int x=0;x<40;x++){
                vec3 a=fabric.point(x,y),b=fabric.point(x+1,y),c=fabric.point(x,y+1),d=fabric.point(x+1,y+1);
                float u=length((b-a)+(d-c))/(2*fabric.spacing);
                float v=length((c-a)+(d-b))/(2*fabric.spacing);
                midpoint=max(midpoint,max(abs(1-u),abs(1-v)));
            }
            avg=max(avg,sum/count);
            if(i==0||i%60==59){
                printf("d %.2f frame %d [%+.2f, %+.2f] mean %.3f diag %.2f midpoint %.2f (peak idx %d,%d to %d,%d at %d)\n",drape,i,minerr*100,maxerr*100,avg*100,maxdiag*100,midpoint*100,a%41,a/41,b%41,b/41,t);
                maxerr=avg=minerr=maxdiag=midpoint=0;
            }
        }
    }
}
