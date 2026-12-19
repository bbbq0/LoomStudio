#pragma once
// The fixed example and the editable photo workspace share one recipe.
namespace Jeans {
constexpr int width=960,height=720;
constexpr COLORREF warp=RGB(16,55,112),weft=RGB(238,247,255);
constexpr float magnification=.84f,azimuth=.51323234f,shine=.52f,twist=.48f,bend=.50f,bulk=.68f;
constexpr float yaw=-.37f,elevation=-.525f,roll=-.087f,spacing=2.09f;
inline bool warpOnTop(int x,int y){return (x+y)%4!=0;}
inline float lens(float z){return 24.1f*exp2f(5.52f*(z-magnification));}
inline vec3 light(float angle){
    float a=(angle-azimuth)*tau;
    return unit({-.72f*cosf(a)+.06f*sinf(a),-.72f*sinf(a)-.06f*cosf(a),1});
}
struct Camera {
    vec3 forward,right,up,eye;
    Camera(float a,float b,float panX,float panY){
        forward={-sinf(a)*cosf(b),-sinf(b),-cosf(a)*cosf(b)};
        vec3 r=unit(cross(forward,{0,1,0})),u=cross(r,forward);
        right=r*cosf(roll)+u*sinf(roll);up=u*cosf(roll)-r*sinf(roll);
        eye=right*panX+up*panY-forward*3.15f;
    }
};
}
bool photo=false,macroBend=false;
bool photoMode(){return photo&&!modelOnly;}
// Keep the original jeans reference byte-reproducible unless the user
// explicitly requests acceleration. Other Photo materials use both devices.
int computeChoice=-1;
bool gpuFallback=false;
bool gpuRequested(){return computeChoice<0?mode!=4:computeChoice!=0;}
void toggleGPU(){computeChoice=gpuRequested()?0:1;gpuFallback=false;}
float curvature(){return photoMode()&&macroBend?2.74f*param[4]:0.f;}
