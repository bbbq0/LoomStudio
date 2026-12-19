#pragma once
// Isotropic effective cellulose index, RGB extinction. One optical path
// follows a ray through the connected segments of one cotton filament.
namespace cotton {
constexpr float index=1.55f;
struct Counters {
    uint64_t entered=0,exited=0,scattered=0,reflected=0,through=0,limited=0;
    void add(const Counters& c){
        entered+=c.entered;exited+=c.exited;scattered+=c.scattered;
        reflected+=c.reflected;through+=c.through;limited+=c.limited;
    }
};
// n points towards the incident medium. Return unpolarized reflectance
// and write the refracted direction when it exists.
inline float interfaceRay(vec3 d,vec3 n,float eta,vec3& transmitted){
    float ci=clamp(-dot(d,n),0.f,1.f);
    float ct2=1-eta*eta*(1-ci*ci);
    if(ct2<=0)return 1;
    float ct=sqrtf(ct2);
    transmitted=unit(d*eta+n*(eta*ci-ct));
    float rs=(eta*ci-ct)/(eta*ci+ct);
    float rp=(ci-eta*ct)/(ci+eta*ct);
    return .5f*(rs*rs+rp*rp);
}
inline vec3 radial(const MicroWeave::Strand& f,vec3 p){
    return p-f.tangent*clamp(dot(p,f.tangent),0.f,f.extent);
}
inline float boundary(const MicroWeave::Strand& f,vec3 p,vec3 d){
    float a=dot(d,f.tangent),x=dot(p,f.tangent);
    float A=1-a*a,B=dot(p,d)-a*x;
    float C=dot(p,p)-x*x-f.radius*f.radius;
    bool farCap=a>0;
    if(A>1.e-6f){
        float t=(-B+sqrtf(max(0.f,B*B-A*C)))/A;
        float axial=x+t*a;
        if(axial>=0&&axial<=f.extent)return max(0.f,t);
        farCap=axial>f.extent;
    }
    vec3 end=p-f.tangent*(farCap?f.extent:0.f);
    float b=dot(end,d);
    return max(0.f,sqrtf(max(0.f,b*b-dot(end,end)+f.radius*f.radius))-b);
}
inline vec3 attenuate(vec3 amount, vec3 sigma,float distance){
    return {amount.x*expf(-sigma.x*distance),amount.y*expf(-sigma.y*distance),
            amount.z*expf(-sigma.z*distance)};
}
template<class RNG> vec3 phase(vec3 axis,RNG& rng){
    // Inversion of the Henyey-Greenstein angular distribution.
    constexpr float g=.46f;
    float v=(1-g*g)/(1-g+2*g*rng.next());
    float c=clamp((1+g*g-v*v)/(2*g),-1.f,1.f),s=sqrtf(max(0.f,1-c*c));
    vec3 t=unit(cross(axis,abs(axis.y)<.9f?vec3(0,1,0):vec3(1,0,0)));
    float phi=tau*rng.next();
    return axis*c+t*(s*cosf(phi))+cross(axis,t)*(s*sinf(phi));
}
template<class RNG>
bool trace(const MicroWeave& micro,int i,vec3& o,vec3& d,vec3 n,vec3 rho,vec3& weight,
           RNG& rng,Counters& stats){
    vec3 refracted;
    constexpr float bias=.00009f;
    if(rng.next()<interfaceRay(d,n,1.f/index,refracted)){
        d=d-n*(2*dot(d,n));o=o+n*bias;stats.reflected++;
        return true;
    }
    ++stats.entered;
    vec3 entryNormal=n;
    d=refracted;o=o-n*bias;
    auto& first=micro.fibers[i];
    float diameter=2*first.radius;
    // RGB transmission over a diameter, with a more absorbing dyed shell.
    vec3 sigma={-logf(rho.x),-logf(rho.y),-logf(rho.z)};
    sigma=sigma*(.68f/diameter);
    float mfp=diameter/.88f;
    for(int k=0;k<72;k++){
        auto& f=micro.fibers[i];
        vec3 p=micro.segmentLocal(f,o);
        float wall=boundary(f,p,d);
        float scatter=-logf(max(1.e-7f,1-rng.next()))*mfp;
        float dist=min(wall,scatter);
        auto density=[&](float q){
            float r=length(radial(f,p+d*(q*dist)))/f.radius;
            return .52f+.99f*smoothstep(.52f,.93f,r);
        };
        weight=attenuate(weight,sigma,dist*.5f*(density(.211325f)+density(.788675f)));
        o=o+d*dist;
        if(scatter<wall){
            ++stats.scattered;
            d=phase(d,rng);
            continue;
        }
        // Ignore fictitious boundaries inside a join between two capsules.
        int adjacent=-1;
        for(int j:{i-1,i+1}){
            int len=micro.strandLength(f);
            int next=(i/len)*len+MicroWeave::wrap(j,len);
            auto& other=micro.fibers[next];
            if(other.id==f.id&&length(radial(other,micro.segmentLocal(other,o)))<other.radius-bias){
                adjacent=next;break;
            }
        }
        if(adjacent>=0){i=adjacent;continue;}
        vec3 out=unit(radial(f,p+d*dist));
        float F=interfaceRay(d,out*(-1),index,refracted);
        if(rng.next()<F){
            ++stats.reflected;
            d=d-out*(2*dot(out,d));o=o-out*bias;
        }else{
            ++stats.exited;if(dot(entryNormal,out)<0)++stats.through;
            d=refracted;o=o+out*bias;return true;
        }
    }
    ++stats.limited;
    return false;
}
}
