#version 330 compatibility
// SCATTER
uniform sampler2DShadow shadowMap;
uniform int pass;
uniform sampler2D surfaceColor,surfaceDepth;
in vec2 rest;
uniform bool denim,fluff;
uniform sampler2D atlas;
uniform bool photoMode;
uniform float pickCount;
uniform float repeatSize;
uniform bool knit,shadows,modelOnly;
uniform vec3 eye, sun, sunX, sunY, rightDir, upDir, forwardDir, A,B;
uniform float aspect,zoom,shine,psi,kappa,diameter,alpha,beta,smoothing,bandWidth;
uniform vec2 weights;
in vec3 pos,N,T,baseN;
in vec4 data,section;
in vec2 screenCoord;
out vec4 result;

float noiseAt(vec2 pt){
    uvec2 bits=floatBitsToUint(floor(pt)+128.);
    uint h=bits.x*1597334677u ^ bits.y*3812015801u;
    h=(h^(h>>16))*0x7feb352du;
    h=(h^(h>>15))*0x846ca68bu;
    return float(h^(h>>16))*(1./4294967296.);
}
float fiberNoise(vec2 p){
    vec2 f=fract(p);
    return mix(mix(noiseAt(p),noiseAt(p+vec2(1,0)),f.x),
               mix(noiseAt(p+vec2(0,1)),noiseAt(p+vec2(1)),f.x),f.y);
}
float visibility(vec3 p,float bias,float size){
    if(!shadows)return 1.;
    vec3 c=vec3(dot(p,sunX)/3.06+.5,dot(p,sunY)/3.06+.5,.5-.25*dot(p,sun)-bias);
    if(max(abs(c.x-.5),abs(c.y-.5))>.5)return 1.;
    float sum=0.;
    for(int i=0;i<8;i++){
        float a=float(i)*2.39996;
        vec2 offset=vec2(cos(a),sin(a))*sqrt((float(i)+.5)*.125)*size;
        sum+=texture(shadowMap,vec3(c.xy+offset,c.z));
    }
    return sum*.125;
}
vec3 display(vec3 color){
    vec3 c=max(color,vec3(0.));
    c=c*(1.+c*.24)/(1.+c*.79);
    return pow(c,vec3(1./2.2));
}
// Opposite horizon samples cancel on a planar slope. Integrate only
// nearby occluders, rolling off before a distant fold can darken a rim.
float linearDepth(vec2 uv){
    return .36/(12.-texture(surfaceDepth,uv).x*11.97);
}
float horizon(float difference,float radius,float reach){
    return difference*inversesqrt(difference*difference+radius*radius)
        *(1.-smoothstep(reach,reach*2.,abs(difference)));
}
vec3 contact(){
    vec2 uv=screenCoord*.5+.5;
    vec3 rgb=texture(surfaceColor,uv).rgb;
    float center=linearDepth(uv);
    if(!shadows||center>6.)return rgb;
    float reach=knit?.051:.033, sum=0.;
    vec2 pixels=vec2(textureSize(surfaceDepth,0));
    float pixelSize=2.*center/(pixels.y*zoom);
    for(int i=0;i<14;i++){
        float a=2.39996*float(i);
        float r=(float(i)+1.)/14.;
        float radius=pixelSize+reach*r*r;
        vec2 d=round(vec2(cos(a),sin(a))*radius/pixelSize)/pixels;
        float pair=horizon(center-linearDepth(uv+d),radius,reach)
                  +horizon(center-linearDepth(uv-d),radius,reach);
        sum+=max(0.,pair-.03);
    }
    return rgb*exp(-.052*sum);
}
// Quintic gradient noise in material space. The octaves appear on the same
// threads as the sheet moves, including through folds and under camera zoom.
vec2 gradient(vec2 p){
    float a=6.2831853*noiseAt(p);
    return vec2(cos(a),sin(a));
}
float perlin(vec2 p){
    vec2 q=floor(p),f=fract(p);
    vec2 w=f*f*f*(f*(f*6.-15.)+10.);
    vec2 x=vec2(1,0),y=vec2(0,1);
    return mix(mix(dot(gradient(q),f),dot(gradient(q+x),f-x),w.x),
               mix(dot(gradient(q+y),f-y),dot(gradient(q+x+y),f-x-y),w.x),w.y);
}
float wash(vec2 p){
    return perlin(p)+.53*perlin(p*2.13+17.)+.25*perlin(p*4.63-13.);
}
vec3 indigo(vec3 z,vec3 t,vec3 v){
    vec3 x=normalize(cross(t,z)),y=cross(z,x);
    vec2 pick=rest*vec2(864.,photoMode?pickCount:672.);
    float footprint=max(length(dFdx(pick)),length(dFdy(pick)));
    float closeUp=1.-smoothstep(.22,1.22,footprint);
    vec2 jitter=vec2(perlin(pick*.66),perlin(pick*.72+21.));
    vec4 tile=texture(atlas,(pick+(photoMode?.42:0.)*jitter*closeUp)/repeatSize);
    float cloud=wash(rest*6.7+15.);
    float streak=perlin(pick*vec2(.31,.013))+ .5*perlin(pick*vec2(.82,.071));
    float slub=perlin(pick*vec2(.038,.0032));
    float nap=fiberNoise(pick*vec2(1.78,.42))-.5;
    float thread=sin(2.*PI*(pick.x*5.+pick.y*psi*1.9))*closeUp;
    float white=pow(max(0.,fiberNoise(pick*vec2(.81,.37))),13.);
    float worn=clamp(.17+.24*cloud+.17*slub+.14*streak,0.,1.);
    float pale=tile.r*(.46+.32*streak+.23*cloud);
    vec3 base=A*(.74+1.12*worn+.34*streak+.18*nap);
    base+=vec3(.028,.045,.060)*worn*worn;
    if(photoMode){
        float rub=perlin(pick*vec2(.81,.44))+.6*perlin(pick*vec2(.37,.15));
        float scuff=.7*rub+.28*streak+.43*perlin(pick*vec2(3.5,5.6));
        base+=vec3(.35,.52,.61)*smoothstep(.09,.62,scuff);
        pale=clamp(tile.r*(1.58+.66*streak+.55*cloud),0.,1.);
    }
    vec3 dye=mix(base,B,clamp(pale,0.,1.));
    float fiber=fluff?white*.24+.024*max(0.,nap):0.;
    dye+=fiber*sqrt(B);
    vec2 slope=(tile.gb-.5)*1.65+vec2(.085*thread+.17*streak+.16*nap,.19*nap-.025*thread);
    vec3 normal=normalize(z+x*slope.x+y*slope.y);
    float light=max(0.,dot(normal,sun));
    float rim=pow(1.-max(0.,dot(normal,v)),3.);
    float sheen=pow(max(0.,dot(normal,normalize(sun+v))),13.)*shine;
    float shadow=visibility(pos+z*.0013,.00032,.00085);
    float sky=.34+.19*max(0.,normal.y)+.22*max(0.,dot(normal,normalize(vec3(.9,.26,.58))));
    vec3 key=(dye*light*1.56+sheen*vec3(.049,.056,.061))*shadow;
    vec3 fill=sky*dye*vec3(.86,.94,1.1)+vec3(.032,.044,.06)*rim*(fluff?.88:.26);
    if(photoMode){
        vec3 c=(key*2.4+fill*.54)*pow(tile.a,1.6)*(1.+.49*nap+.16*thread);
        vec2 q=gl_FragCoord.xy/vec2(textureSize(surfaceColor,0))*2.-1.;
        return c*vec3(1.035,1.06,1.01)*clamp(1.07-.28*q.x-.085*q.y*q.y,.55,1.5);
    }
    return (key+fill)*tile.a*(1.+.19*nap+.07*thread);
}

void main(){
    if(pass==5){result=texture(surfaceColor,vec2(.5+.5*screenCoord.x,.5-.5*screenCoord.y));return;}
    if(pass==4){result=vec4(contact(),1.);return;}
    if(pass==0)return;
    if(pass==2){
        vec3 ray=forwardDir+(rightDir*screenCoord.x*aspect+upDir*screenCoord.y)/zoom;
        vec3 wall=eye+ray*((-.64-eye.z)/min(ray.z,-.00001));
        float shade=visibility(wall,.0007,.016);
        float tone=.37+.18*screenCoord.y-.11*dot(screenCoord,screenCoord);
        result=vec4(display(vec3(.20,.219,.235)*max(.11,tone)*(.56+.44*shade)),1);
        return;
    }
    vec3 dye=mix(B,A,1.-data.w);
    vec3 V=normalize(eye-pos);
    vec3 n=normalize(N),t=normalize(T),z=normalize(baseN);
    if(denim){
        vec3 c=display(indigo(gl_FrontFacing?z:-z,t,V));
        result=vec4(photoMode?pow(c,vec3(.76*2.2)):c,1.);
        return;
    }
    float nl=max(0.,dot(n,sun));
    if(pass==3){
        float rim=pow(1.-abs(dot(n,V)),2.);
        float hairLight=visibility(pos,.0003,.0004);
        vec3 c=mix(dye,sqrt(dye),.85)*(.47+hairLight*(1.21*nl+.54+.7*rim));
        result=vec4(display(c),section.w);
        return;
    }

    vec3 x=normalize(cross(t,z));
    vec3 y=cross(z,x);
    vec3 L=vec3(dot(sun,x),dot(sun,y),dot(sun,z));
    vec3 O=vec3(dot(V,x),dot(V,y),dot(V,z));
    float arc=data.x, span=data.z;
    float across=section.x*.5;
    float along=data.y;
    float phi=atan(section.x,section.y);
    float limit=section.z;
    if(knit)along=clamp(-asin(clamp(dot(t,z),-.999,.999))/(2.*limit),-.5,.5);
    // Correlated crimp variation and an exponential distribution of glints.
    float seed=arc-along*span;
    limit*=1.+.043*sin(seed*2.62)+.032*cos(seed*.93);
    float phase=phi+arc*tan(psi)*2./diameter;
    float ply=phase*3.+.18*sin(arc*4.);
    float dArc=fwidth(arc), dPhi=length(fwidth(section.xy));
    float footprint=dPhi+dArc*tan(psi)*2./diameter;
    float fade=1.-smoothstep(.21,.91,footprint);
    float fine=1.-smoothstep(.046,.22,footprint);
    // Long, irregular, helical striations. The two frequency bands are
    // filtered independently as the cloth recedes.
    float stripe=fiberNoise(vec2(arc*2.5,phase*9.+.4*sin(arc*4.)))-.5;
    float fiber=fiberNoise(vec2(arc*4.,phase*29.+stripe*2.))-.5;
    float ridge=sin(ply+.65*stripe)*fade;
    float furrow=pow(.5-.5*cos(ply+.55*stripe),5.)*fade;
    float thread=stripe*fade+fiber*fine;
    vec3 circum=normalize(cross(t,n));
    n=normalize(n+circum*(.26*ridge+.69*thread));
    vec2 coord=vec2(arc*152.+sin(phase*51.),phase*73.);
    float grain=noiseAt(coord);
    float variation=mix(1.,min(10.,-log(max(1.e-6,grain))),fine);
    float norm=mix(weights.x,weights.y,data.w);
    vec3 ks=mix(sqrt(dye),vec3(1.),.30)*shine*.145;
    if(modelOnly){
        // Direct-light BRDF inspection, without the studio's extra lighting,
        // fiber ridges, finite emitter, footprint filter or contact terms.
        float fs=scattering(L,O,across,along,diameter,span,limit,kappa,psi,
                            alpha,beta,smoothing,bandWidth,0.);
        vec3 brdf=dye/PI+ks*fs*norm*min(10.,-log(max(1.e-6,grain)));
        result=vec4(display(PI*brdf*max(0.,L.z)*step(.00001,O.z)),1.);
        return;
    }
    float width=psi==0.?fwidth(along):fwidth(across);
    float spread=clamp(width+.086+.095*shine,.0001,.7);
    // Integrate a finite key light through the specular band. Keep the
    // individual scattering evaluations reciprocal in light and view.
    float value=0.;
    int samples=zoom*float(textureSize(surfaceDepth,0).y)<4550.?3:7;
    for(int j=0;j<samples;j++){
        float a=float(j)*2.39996;
        vec2 offset=vec2(cos(a),sin(a))*sqrt(float(j)/float(samples-1))*.265;
        vec3 sampleL=normalize(L+vec3(offset,0));
        value+=scattering(sampleL,O,across+.042*thread,along+.037*thread,diameter,span,limit,
            kappa,psi,alpha,beta,smoothing,bandWidth,spread);
    }
    value/=float(samples);
    float fresnel=pow(1.-max(0.,dot(V,n)),4.);
    vec3 glint=ks*variation*value*norm;
    float occlusion=.29+.71*max(0.,dot(n,z));
    float shadow=visibility(pos+.00105*normalize(N),.00017+.00038*(1.-nl),.00031);
    vec3 key=vec3(1.05,1.,.94);
    vec3 fill=vec3(.81,.91,1.06);
    vec3 fillDir=normalize(vec3(.8,.46,.35));
    float diffuse=max(0.,dot(n,sun));
    float sky=.21+.21*max(0.,dot(n,fillDir))+.13*max(0.,n.y);
    float heather=fiberNoise(vec2(arc*2.,data.w))-.5;
    float mottling=wash(rest*6.8)+.56*perlin(rest*(data.w<.5?vec2(58,4):vec2(4,58)));
    dye*=1.+mottling*.23;
    vec3 fiberColor=dye*(1.+.43*thread-.29*furrow+.14*(grain-.5)*fine+.052*heather);
    vec3 ambient=fill*(fiberColor*sky+.085*shine*fresnel*sqrt(dye))*occlusion;
    vec3 direct=key*shadow*(fiberColor*diffuse*1.24+PI*glint*max(0.,L.z));
    result=vec4(display(ambient+direct),1);
}
