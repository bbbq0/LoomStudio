#pragma once
// Fixed rest metric and weighted constraint projection. Coordinates (-1,-1)..(1,1)
// are attached to the sheet. Only the map to world position evolves.
struct Fabric {
    static constexpr int divisions=40, side=divisions+1, nodes=side*side;
    static constexpr float spacing=2.f/divisions, dt=1.f/720;
    struct Node { vec3 p,old,v,force; float inv; };
    struct Link {int a,b; float rest,alpha,lambda;};
    array<Node,nodes> particles{};
    vector<Link> links;
    float clock=0,remaining=0,drape=-1;
    bool changed=true;

    // Quintic-interpolated gradient noise, evaluated on a coarse moving
    // lattice. Wind velocities are sampled at deformed positions.
    static float noise(float x,float y){
        int ix=int(floorf(x)),iy=int(floorf(y));x-=ix;y-=iy;
        auto gradient=[&](int i,int j){
            uint32_t a=uint32_t(ix+i)*0x68bc21ebu ^ uint32_t(iy+j)*0x02e5be93u;
            a=(a^(a>>16))*0x7feb352du;
            a^=a>>15;
            float u=x-i,v=y-j;
            return (a&1?-u:u)+(a&2?-v:v);
        };
        auto fade=[](float t){return t*t*t*(10+t*(6*t-15));};
        float fx=fade(x),fy=fade(y);
        return (1-fy)*((1-fx)*gradient(0,0)+fx*gradient(1,0))+
                   fy*((1-fx)*gradient(0,1)+fx*gradient(1,1));
    }
    void reset(float amount){
        clock=remaining=0;drape=amount;changed=true;
        links.clear();
        // Lay the support along a unit-speed curve, not x plus a z offset.
        array<vec3,side> rail{};
        for(int i=1;i<side;i++){
            float s=(i-.5f)*spacing;
            float theta=amount*(1.09f*sinf(s*10.8f+.8f)+.45f*sinf(s*19.67f)
                               +.37f*noise(s*3.2f,1.27f));
            rail[i]=rail[i-1]+vec3(cosf(theta),0,sinf(theta))*spacing;
        }
        auto connect=[&](int a,int b,float dist,float compliance){
            links.push_back({a,b,dist*spacing,compliance/(dt*dt),0});
        };
        for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            int i=y*side+x;
            vec3 p=rail[x]-rail.back()*.5f+vec3(0,y*spacing-1,0);
            bool fixed=y==divisions && x%10==0;
            // Height-dependent inverse weights accelerate transmission of
            // tension towards the pinned clips during positional projection.
            particles[i]={p,p,{},{},fixed?0.f:powf(.93f,float(y))};
            if(x)connect(i,i-1,1,1.e-9f);
            if(y)connect(i,i-side,1,1.e-9f);
            if(x&&y){
                connect(i,i-side-1,1.414213562f,3.e-7f);
                connect(i-1,i-side,1.414213562f,3.e-7f);
            }
            if(x>=2)connect(i,i-2,2,.00013f);
            if(y>=2)connect(i,i-2*side,2,.00013f);
        }
    }
    void air(){
        // Advected eddies superimposed on a gust envelope, with no prescribed
        // displacement. Pressure changes sign when the flow crosses the sheet.
        float speed=2.f+1.92f*noise(clock*.69f,3.49f)+.83f*noise(clock*1.87f,2.6f);
        float direction=.83f+1.53f*noise(5.8f,clock*.48f);
        for(auto& a:particles)a.force={};
        auto triangle=[&](int i,int j,int k){
            Node &a=particles[i],&b=particles[j],&c=particles[k];
            vec3 area=cross(b.p-a.p,c.p-a.p);
            float size=length(area);
            vec3 n=area*(1.f/max(size,1.e-8f));
            vec3 p=(a.p+b.p+c.p)*(1.f/3);
            float x=p.x-1.75f*clock,y=p.y-.27f*p.z;
            float broad=noise(x*.86f,y*1.13f+clock*.32f);
            float fine=noise(x*2.55f,y*3.08f-clock*.83f);
            vec3 flow={direction+1.24f*fine,.23f+1.28f*broad,
                speed+1.5f*broad+.7f*fine};
            vec3 relative=flow-(a.v+b.v+c.v)*(1.f/3);
            float normal=dot(relative,n);
            vec3 tangent=relative-n*normal;
            // 1/2 rho Cd A / mass. Twice triangle area, split three ways;
            // nominal areal density 0.51 kg/m^2, air density 1.2 kg/m^3.
            vec3 f=(n*(normal*fabsf(normal)*1.18f)+tangent*(.035f*length(tangent)))
                  *(.6f*size/(6*.51f*spacing*spacing));
            a.force=a.force+f;b.force=b.force+f;c.force=c.force+f;
        };
        for(int y=0;y<divisions;y++)for(int x=0;x<divisions;x++){
            int a=y*side+x;
            triangle(a,a+1,a+side);triangle(a+1,a+side+1,a+side);
        }
    }
    void step(bool blowing){
        if(blowing)air();
        for(auto& a:particles){
            a.old=a.p;
            if(!a.inv)continue;
            vec3 accel=vec3(0,-9.81f,0)+(blowing?a.force:vec3());
            a.p=a.p+a.v*(dt*(blowing?.9986f:.975f))+accel*(dt*dt);
        }
        // Long-range strain limits propagate tension quickly from the rail
        // without stiffening the fabric in compression or imposing flatness.
        for(int y=divisions-1;y>=0;--y)for(int x=0;x<side;x++){
            auto& a=particles[y*side+x];
            for(int span:{8,4}){
                if(span>divisions-y||span<3)continue;
                auto& b=particles[(y+span)*side+x];
                vec3 diff=a.p-b.p;
                float rest=spacing*span;
                if(dot(diff,diff)>rest*rest){
                    vec3 correction=diff*((1-rest/length(diff))/(a.inv+b.inv));
                    a.p=a.p-correction*a.inv;b.p=b.p+correction*b.inv;
                }
            }
        }
        // XPBD distance constraints. Alternate traversal to reduce bias.
        auto project=[&](Link& link,bool first){
            Node &a=particles[link.a],&b=particles[link.b];
            vec3 v=a.p-b.p;
            float len=length(v);
            if(first)link.lambda=0;
            float softness=link.alpha*max(a.inv,b.inv);
            float dl=(link.rest-len-softness*link.lambda)/(a.inv+b.inv+softness);
            link.lambda+=dl;
            vec3 correction=v*(dl/max(1.e-8f,len));
            a.p=a.p+correction*a.inv;
            b.p=b.p-correction*b.inv;
        };
        for(int k=0;k<4;k++){
            if(k%2)for(auto& c:links)project(c,false);
            else for(auto i=links.rbegin();i!=links.rend();++i)project(*i,k==0);
        }
        for(auto& a:particles)a.v=(a.p-a.old)*(1/dt);
        if(blowing)clock+=dt;
        changed=true;
    }
    void advance(float delta){
        remaining+=delta;
        while(remaining>=dt){step(true);remaining-=dt;}
    }
    // Extrapolated ghost samples let the free ends and loose fibers extend
    // outside the material domain without clamping their coordinates.
    vec3 point(int x,int y) const{
        int a=clamp(x,0,divisions),b=clamp(y,0,divisions);
        auto p=[&](int i,int j){return particles[j*side+i].p;};
        vec3 center=p(a,b);
        if(a!=x)center=center+(p(a,b)-p(a+(x<0?1:-1),b))*float(abs(a-x));
        if(b!=y)center=center+(p(a,b)-p(a,b+(y<0?1:-1)))*float(abs(b-y));
        return center;
    }
};
Fabric fabric;
