#version 330 compatibility
layout(location=0) in vec3 point;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 tangent;
layout(location=3) in vec4 info;
layout(location=4) in vec4 fiber;

uniform int pass;
uniform bool macroBend;
uniform float curvature;
uniform float aspect, zoom;
uniform sampler2D positions,axesX,axesY;
out vec2 rest;
uniform vec3 eye, rightDir, upDir, forwardDir, sun, sunX, sunY;
out vec3 pos, N, T, baseN;
out vec4 data, section;
out vec2 screenCoord;

// Immutable material coordinates look up the same deformed material
// particle positions in the shadow, yarn, denim and free-fiber passes.
void main() {
    if(pass==2||pass==4||pass==5){
        screenCoord=vec2((gl_VertexID==1)?3.:-1.,(gl_VertexID==2)?3.:-1.);
        gl_Position=vec4(screenCoord,1,1);
        return;
    }
    rest=point.xy*.5+.5;
    float side=float(textureSize(positions,0).x);
    vec2 lookup=(rest*(side-5.)+2.5)/side;
    vec3 center=textureLod(positions,lookup,0.).xyz;
    vec3 dx=textureLod(axesX,lookup,0.).xyz;
    vec3 dy=textureLod(axesY,lookup,0.).xyz;
    if(macroBend){
        float s=clamp(point.y,-.2,.2),a=s*curvature;
        dx=vec3(1,0,0);dy=vec3(0,cos(a),-sin(a));
        center=point;
        if(curvature>0.)center=vec3(point.x,sin(a)/curvature,(cos(a)-1.)/curvature)+dy*(point.y-s);
    }
    baseN=normalize(cross(dx,dy));
    vec3 basisX=normalize(dx);
    mat3 basis=mat3(basisX,cross(baseN,basisX),baseN);
    pos=center+baseN*point.z;
    if(pass==0){
        gl_Position=vec4(dot(pos,sunX)/1.53,dot(pos,sunY)/1.53,-dot(pos,sun)*.5,1.);
        return;
    }
    N=basis*normal;
    T=basis*tangent;
    data=info;
    section=fiber;
    vec3 delta=pos-eye;
    float z=dot(delta,forwardDir);
    // Symmetric perspective frustum, near .03, far 12.
    gl_Position=vec4(zoom*dot(delta,rightDir)/aspect,zoom*dot(delta,upDir),
                     (12.03*z-.72)/11.97,z);
}
