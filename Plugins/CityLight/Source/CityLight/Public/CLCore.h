#pragma once
#include <math.h>

// Portable selection kernel. No UE types or allocation in per-receiver work.
namespace cl {
struct V {
    float x,y,z;
    constexpr V(float a=0, float b=0, float c=0) : x(a),y(b),z(c) {}
    V operator+(V b) const {return V(x+b.x,y+b.y,z+b.z);}
    V operator-(V b) const {return V(x-b.x,y-b.y,z-b.z);}
    V operator-() const {return V(-x,-y,-z);}
    V operator*(float a) const {return V(x*a,y*a,z*a);}
    V operator*(V b) const {return V(x*b.x,y*b.y,z*b.z);}
    V operator/(V b) const {return V(x/b.x,y/b.y,z/b.z);}
    V operator/(float a) const {return *this*(1.f/a);}
    V& operator+=(V b) {*this=*this+b;return *this;}
    float at(int i) const {return i==0?x:(i==1?y:z);}
};
inline float dot(V a,V b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V crossV(V a,V b) {return V(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
inline float min(float a,float b) {return a<b?a:b;}
inline float max(float a,float b) {return a>b?a:b;}
inline float clamp(float a,float l,float h) {return min(max(a,l),h);}
inline float saturate(float a) {return clamp(a,0,1);}
inline float rsqrt(float x) {return 1.f/sqrtf(x);}
inline V lerp(V a,V b,float t) {return a+(b-a)*t;}
inline float lerp(float a,float b,float t) {return a+(b-a)*t;}
inline float floor(float a) {return floorf(a);}
inline float frac(float a) {return a-floorf(a);}
inline float sin(float a) {return sinf(a);}
inline float abs(float a) {return fabsf(a);}
inline float luma(V a) {return dot(a,V(.2126f,.7152f,.0722f));}
inline V unit(V a) {return a*rsqrt(max(dot(a,a),1.e-8f));}
inline V positive(V a) {return V(max(a.x,0),max(a.y,0),max(a.z,0));}
inline V axisAt(int i) {return i==0?V(1,0,0):(i==1?V(0,1,0):V(0,0,1));}
struct Shader {
    using float3 = V;
    #include "CLShade.inl"
};
enum Surface {Road, Marble, Glass, Iron, Stone, Glow, Sky, Facade};
enum Group {Base, Streetlight, Ad, Neon, Car};
enum Strategy {Nearest, Centre, Footprint, Pavement};
constexpr int Slots=4;
struct Light {
    V center, axis, color;
    float radius=0.1f, reach=1;
    int group=Base;
    int tile=-1;
    float width=0, height=0;
    V right=V(0,1,0),up=V(0,0,1);
    int emitter=-1; // Source face, used for indirect basis lookup in K4.
};
struct Block {
    V center,size,color;
    int kind=Stone, group=Base;
    int tile=-1;
    bool fine=false;
    bool roadPaint=false; // Thin lane paint or another non-tiled road overlay.
    V right=V(0,1,0),up=V(0,0,1);
    bool rotated=false;
    bool oriented() const {return tile>=0 || rotated;}
};
struct Scene {
    static constexpr int MaxBlocks=4096, MaxLights=256;
    Block blocks[MaxBlocks];
    Light lights[MaxLights];
    int count=0, n=0;
    bool overflow=false;
    // Dense layouts may supply a small, independent set of opaque proxies.
    struct Hull {V p,size;};
    Hull hulls[64];
    int hullCount=0;
    void hull(V p,V size) {
        if(hullCount>=64) {overflow=true;return;}
        hulls[hullCount++]={p,size};
    }
    void Box(V c,V size,int kind,V color,int group) {
        if(count>=MaxBlocks) {overflow=true;return;}
        blocks[count++]={c,size,color,kind,group};
    }
    void Lamp(V c,V axis,float radius,V color,float reach,V dir,int group) {
        if(n>=MaxLights) {overflow=true;return;}
        bool spot=dot(dir,dir)>.0001f;
        lights[n++]={c,spot?unit(dir):axis,color,max(radius,.01f),spot?-max(.1f,reach):max(.1f,reach),group};
    }
    void configure(float day, int mask) {
        for(int i=0;i<count;i++) if(blocks[i].kind==Facade && !(mask&(1<<Neon)))
            blocks[i].color=V();
        for(int i=0;i<count;i++) if(blocks[i].kind==Glow)
            blocks[i].color=blocks[i].color*((mask&(1<<blocks[i].group))?1.f-.74f*day:0.f);
        for(int i=0;i<n;i++)
            lights[i].color=lights[i].color*((mask&(1<<lights[i].group))?1.f-.74f*day:0.f);
    }
};
// Local X points through the sign, Y to the right and Z up. Input angles
// are degrees. Any orthonormal right/up pair is also accepted directly.
inline void addPanel(Scene& s,V center,float width,float height,int tile,V radiance,
                     float yaw=0,float pitch=0,float roll=0) {
    if(width<=.001f || height<=.001f || tile<0 || tile>17 ||
       s.n>=Scene::MaxLights || s.count>=Scene::MaxBlocks) {s.overflow=true;return;}
    float a=yaw*.01745329252f,b=pitch*.01745329252f,c=roll*.01745329252f;
    V r(-sinf(a),cosf(a),0),z(cosf(a)*sinf(b),sinf(a)*sinf(b),cosf(b));
    V right=r*cosf(c)+z*sinf(c),up=z*cosf(c)-r*sinf(c);
    s.Box(center,V(.016f,width,height),Glow,V(5.4f,5.4f,5.4f),Ad);
    Block& face=s.blocks[s.count-1];
    face.tile=tile;face.right=right;face.up=up;
    s.Lamp(center,up*(height*(tile<16?.463f:3.2f/6.82f)),tile<16?.568f:1.38f,radiance,32,V(),Ad);
    Light& l=s.lights[s.n-1];
    l.emitter=s.count-1;
    l.tile=tile;l.width=width;l.height=height;l.right=right;l.up=up;
}
struct Rect {
    V c,n,u,v;
    float hu,hv;
    int kind;
    V color;
    V closest(V q) const {
        return c+u*clamp(dot(q-c,u),-hu,hu)+v*clamp(dot(q-c,v),-hv,hv);
    }
};
// Use the largest visible projected face as a proxy for the whole rigid instance.
inline Rect receiver(const Block& b,V cam,int heldFace=-1) {
    V eye=cam-b.center, h=b.size*.5f;
    if(b.oriented()) {
        V axes[]={crossV(b.right,b.up),b.right,b.up};
        int face=0;float score=-1;
        for(int j=0;j<3;j++) {
            float value=abs(dot(axes[j],eye))/max(h.at(j),.0001f);
            if(heldFace==3+(dot(axes[j],eye)<0?-1:1)*(j+1)) value*=1.85f;
            if(value>score) {score=value;face=j;}
        }
        int u=(face+1)%3,v=(face+2)%3;
        V n=axes[face]*(dot(axes[face],eye)<0?-1.f:1.f);
        return {b.center+n*h.at(face),n,axes[u],axes[v],h.at(u),h.at(v),b.kind,b.color};
    }
    int k=0;
    float best=-1.e20f;
    for(int i=0;i<3;i++) {
        float w=abs(eye.at(i))/max(h.at(i),.0001f);
        if(heldFace==3+(eye.at(i)<0?-1:1)*(i+1)) w*=1.85f;
        if(w>best) {k=i; best=w;}
    }
    int a=(k+1)%3, d=(k+2)%3;
    V normal=axisAt(k)*(eye.at(k)<0?-1.f:1.f);
    return {b.center+normal*h.at(k),normal,axisAt(a),axisAt(d),h.at(a),h.at(d),b.kind,b.color};
}

struct Selection {
    int id[Slots]={-1,-1,-1,-1};
    float score[Slots]={};
    V residual;
    bool contains(int index) const {
        for(int j=0;j<Slots;j++) if(id[j]==index) return true;
        return false;
    }
    void insert(int index,float w,int k) {
        if(w<=score[k-1]) return;
        int j=k-1;
        while(j>0 && w>score[j-1]) {id[j]=id[j-1];score[j]=score[j-1];--j;}
        id[j]=index;score[j]=w;
    }
};
inline V projectLight(const Rect& b,V eye,float height,V point) {
    float d=dot(point-b.c,b.n);
    return eye+(point-b.n*(2.f*d)-eye)*(height/max(height+d,.0001f));
}
// The perspective image of a segment is a segment if both endpoints face the patch.
// Clip behind-plane endpoints first, then choose a point in normalized patch space.
inline V specularAnchor(const Rect& b,V eye,const Light& l) {
    float h=max(.0001f,dot(eye-b.c,b.n));
    if(l.reach<0 || dot(l.axis,l.axis)<.00001f)
        return b.closest(projectLight(b,eye,h,l.center));
    V a=l.center-l.axis, z=l.center+l.axis;
    float ha=dot(a-b.c,b.n), hz=dot(z-b.c,b.n);
    if(ha<0 && hz>=0) a=lerp(a,z,-ha/(hz-ha));
    if(hz<0 && ha>=0) z=lerp(z,a,-hz/(ha-hz));
    V p=projectLight(b,eye,h,a), q=projectLight(b,eye,h,z);
    V d=q-p, e=p-b.c;
    float du=dot(d,b.u)/b.hu, dv=dot(d,b.v)/b.hv;
    float t=saturate(-(du*dot(e,b.u)/b.hu + dv*dot(e,b.v)/b.hv)/max(.00001f,du*du+dv*dv));
    return b.closest(p+d*t);
}
inline float highlight(const Rect& b,V cam,V p,const Light& l,float wet,const V* uniformFinish=nullptr) {
    Shader s;
    V v=unit(cam-p), m=uniformFinish?*uniformFinish:s.finishAt(p,float(b.kind),wet);
    V f=s.fresnelTint(m,b.color,dot(b.n,v));
    return luma(f*l.color)*s.specAt(l.center-p,b.n,s.mirrorDir(b.n,v),m.x,l.axis,l.radius,l.reach);
}
inline V incident(const Light& l,V p,V n) {
    Shader s;
    return l.color*s.diffuseAt(l.center-p,n,l.axis,l.reach);
}
// On a one-slot horizontal patch, protect legible posters even when their
// centre line misses the brightest point. Clip the projected top/bottom in
// X before estimating the strip's Y coverage. Only the -X sign format applies.
inline float panelCoverage(const Rect& r,V eye,const Light& l) {
    float dx=l.center.x-eye.x, h=eye.z-r.c.z;
    if(dx<=.01f || h<=.001f || r.n.z<.999f) return 0;
    float z=l.center.z-r.c.z, halfZ=l.height*.5f;
    if(z+halfZ<=0) return 0;
    float a=max((r.c.x-r.hu-eye.x)/dx,h/(h+z+halfZ));
    float b=min((r.c.x+r.hu-eye.x)/dx,h/(h+max(0,z-halfZ)));
    if(a>=b) return 0;
    float left=l.center.y-eye.y-l.width*.5f,right=left+l.width;
    float lo=max(eye.y+min(a*left,b*left),r.c.y-r.hv);
    float hi=min(eye.y+max(a*right,b*right),r.c.y+r.hv);
    return saturate((b-a)*dx*(hi-lo)/max(.001f,4*r.hu*r.hv));
}
// Bound the perspective image of all four corners on a rectangular receiver.
// Partially clipped panels use their front corners and edge/plane intersections.
inline float orientedCoverage(const Rect& r,V eye,const Light& l) {
    float h=dot(eye-r.c,r.n);
    if(h<=.001f) return 0;
    V into=crossV(l.right,l.up);
    if(dot(l.center-r.c,into)+r.hu*abs(dot(r.u,into))+r.hv*abs(dot(r.v,into))<=0) return 0;
    float x0=r.hu,y0=r.hv,x1=-r.hu,y1=-r.hv;
    auto grow=[&](V p) {
        V d=projectLight(r,eye,h,p)-r.c;
        float x=dot(d,r.u),y=dot(d,r.v);
        x0=min(x,x0);x1=max(x,x1);y0=min(y,y0);y1=max(y,y1);
    };
    V w=l.right*(.5f*l.width),z=l.up*(.5f*l.height);
    V p[4]={l.center-w-z,l.center+w-z,l.center+w+z,l.center-w+z};
    for(int i=0;i<4;i++) {
        V a=p[i],b=p[(i+1)&3];
        float da=dot(a-r.c,r.n),db=dot(b-r.c,r.n);
        if(da>=0) grow(a);
        if((da<0)!=(db<0)) grow(lerp(a,b,da/(da-db)));
    }
    return max(0,min(x1,r.hu)-max(x0,-r.hu))*max(0,min(y1,r.hv)-max(y0,-r.hv)) /
           max(.0001f,4*r.hu*r.hv);
}
// Score only the cost of omitting a specular peak and a fraction of diffuse variation.
// All methods use identical culling, hysteresis, emitter models and diffuse residuals.
template<class Filter>
inline Selection chooseFiltered(const Rect& b,V cam,const Light* lights,int count,int k,
                        float wet,Strategy strategy,const Selection* last,Filter filter,bool protectText=false,bool oriented=false,
                        bool filmPriority=false) {
    Selection out;
    Shader s;
    if(strategy==Pavement)
        strategy=(b.kind==Road || b.kind==Marble)?Footprint:Centre;
    k=k<1?1:(k>Slots?Slots:k);
    // Budget for what a water-covered part of this tile could reflect. The
    // obsolete procedural puddle phase at a moving anchor is unrelated to V4.
    V material=filmPriority?s.waterFinish(V(wet,wet,0),float(b.kind)):s.finishAt(b.c,float(b.kind),wet);
    float albedo=luma(b.color)*material.z;
    V view=unit(cam-b.c);
    V f=s.fresnelTint(material,b.color,dot(b.n,view));
    V reflection=s.mirrorDir(b.n,view);
    for(int i=0;i<count;i++) {
        const Light& l=lights[i];
        V delta=l.center-b.c;
        V span=l.reach<0?V():l.axis;
        // Most sources are many storefronts away. This interval rejection
        // also works for a rotated Rect (u and v are unit tangents).
        if(abs(delta.x)>abs(l.reach)+abs(span.x)+b.hu*abs(b.u.x)+b.hv*abs(b.v.x)) continue;
        if(luma(l.color)<=0) continue;
        float visibleSpan=abs(dot(span,b.n));
        if(oriented && l.tile>=0) visibleSpan=.5f*(abs(dot(l.up,b.n))*l.height+abs(dot(l.right,b.n))*l.width);
        if(dot(delta,b.n)+visibleSpan<=0) continue;
        V off=l.center-b.closest(l.center);
        float reach=abs(l.reach)+sqrtf(dot(span,span));
        if(dot(off,off)>reach*reach) continue;
        if(!filter(i)) continue;
        V diff=incident(l,b.c,b.n);
        out.residual+=diff;
        float w=1.f/(.01f+dot(delta,delta));
        if(strategy!=Nearest) {
            float peak=luma(f*l.color)*s.specAt(delta,b.n,reflection,material.x,l.axis,l.radius,l.reach);
            if(strategy==Footprint && b.kind!=Stone && b.hu*b.hv>.025f) {
                V p=specularAnchor(b,cam,l);
                // Downweight sub-patch pin glints relative to broad central lobes.
                V d=l.center-p;
                float extent=l.radius+material.x*sqrtf(dot(d,d))+.35f*sqrtf(dot(span,span));
                float coverage=saturate(extent*rsqrt(max(.0001f,b.hu*b.hv)));
                float projected=(.15f+.85f*coverage)*highlight(b,cam,p,l,wet,filmPriority?&material:nullptr);
                if (b.kind==Glass) {
                    // A nearby emitter parallel to a window can fill a large area,
                    // while a far point may only contribute a very thin glint.
                    // Check two more points along the longer direction of the pane.
                    V offset = b.hu>b.hv?b.u*(.6f*b.hu):b.v*(.6f*b.hv);
                    float sides=highlight(b,cam,b.c-offset,l,wet)+highlight(b,cam,b.c+offset,l,wet);
                    peak=.40f*peak+.30f*sides+.20f*projected;
                } else {
                    peak=.35f*peak+.65f*max(peak,projected);
                }
            }
            // Ground diffuse already lives in the field. V4 keeps just 16%
            // of the analytic lobe when it also evaluates the sign image.
            if(filmPriority && protectText && l.tile>=0) peak*=.16f;
            w=peak+(filmPriority?0.f:0.24f*albedo*luma(diff));
            if(protectText && l.tile>=0 && strategy==Footprint) {
                float cover=oriented?orientedCoverage(b,cam,l):panelCoverage(b,cam,l);
                float energy=luma(l.color)*s.falloff(delta,l.axis,l.reach);
                // Rank V4 images by projected area and compressed brightness.
                // A bright sliver should not evict an entire coloured poster.
                if(filmPriority) w+=.64f*cover*sqrtf(energy);
                else w+=s.detailWeight(material.x)*saturate(8.f*cover)*energy*.34f;
            }
        }
        if(last && last->contains(i)) w*=1.12f;
        out.insert(i,w,k);
    }
    for(int i=0;i<k;i++) if(out.id[i]>=0)
        out.residual=out.residual-incident(lights[out.id[i]],b.c,b.n);
    out.residual=positive(out.residual);
    return out;
}
inline Selection choose(const Rect& b,V cam,const Light* lights,int count,int k,
                        float wet,Strategy strategy=Footprint,const Selection* last=nullptr) {
    return chooseFiltered(b,cam,lights,count,k,wet,strategy,last,[](int){return true;});
}

// One instance = 16 RGBA16F texels. 64 logical columns of instances per scanline.
constexpr int Stride=16, TextureWidth=1024;
struct Pixel {V rgb; float w=0;};
inline void pack(Pixel* dst,const Block& b,const Selection& pick,const Light* lights,int k) {
    dst[0]={b.color,float(b.kind)};
    dst[1]={pick.residual,0};
    for(int j=0;j<k && j<Slots;j++) {
        Light l=pick.id[j]<0?Light():lights[pick.id[j]];
        dst[2+3*j]={l.center,l.radius};
        dst[3+3*j]={l.axis,l.reach};
        dst[4+3*j]={l.color,0};
    }
}
} // namespace cl
