#pragma once
#include "CLStreet.h"
#include "CLArtwork.h"
#include "CLOcclusion.h"
#include "CLStability.h"

namespace cl {
enum Feature { Shared=1, Shadows=2, Details=4, Oriented=8, Layers=16, FineShadows=32, Cached=64 };
constexpr int FieldW=35, FieldH=17;
// Keep one RGBA8 atlas, no tile-boundary mip bleed, no frame-time generation.
struct Atlas {
    unsigned char pixels[512*512*4];
    void build() {
        for(int y=0;y<512;y++) for(int x=0;x<512;x++) {
            int tile=x/128+4*(y/128);
            V c=artwork(tile,(x%128-3)/121.f,(y%128-3)/121.f);
            int j=4*(x+512*y);
            for(int i=0;i<3;i++) pixels[j+i]=(unsigned char)(saturate(c.at(i))*255.f+.5f);
            pixels[j+3]=255;
        }
    }
    V sample(V uv) const {
        float x=clamp(uv.x*512.f-.5f,0.f,510.9999f);
        float y=clamp(uv.y*512.f-.5f,0.f,510.9999f);
        auto at=[&](int j) { const unsigned char* p=pixels+4*(int(x)+512*int(y)+j);
            return V(float(p[0]),float(p[1]),float(p[2]))/255.f; };
        return lerp(lerp(at(0),at(1),frac(x)),lerp(at(512),at(513),frac(x)),frac(y));
    }
    V emission(const Block& b,V p) const {
        if(b.tile<0) return b.color;
        Shader s;
        return b.color*sample(s.posterUV(float(b.tile),.5f+dot(p-b.center,b.right)/b.size.y,
                                                      .5f-dot(p-b.center,b.up)/b.size.z));
    }
};

// Ordinary displays use 0..15. 16 and 17 map groups of 4 columns by 2 rows.
// Each coplanar group has a single proxy and needs one lookup for all 8 panels.
inline void upgradedStreet(Scene& s,float carX,float time,bool gallery=false) {
    if(!gallery) { Street(s,carX,time,true); return; }
    for(int i=-1;i<11;i++) for(int j=-5;j<5;j++) {
        s.Box(V(2.f*i+1.f,(j+.5f)*1.6f,-.1f),V(2,1.6f,.2f),Road,V(.048f,.064f,.082f),Base);
    }
    for(int j=0;j<2;j++) {
        float y=j?3.78f:-3.78f;
        s.Box(V(15.23f,y,3.64f),V(.4f,7.55f,6.97f),Iron,V(.07f,.11f,.16f),Base);
        s.Box(V(15,y,3.64f),V(.025f,7.46f,6.82f),Glow,V(5.4f,5.4f,5.4f),Ad);
        if(!s.overflow) s.blocks[s.count-1].tile=16+j;
        s.Lamp(V(14.98f,y,3.64f),V(0,0,3.2f),1.38f,
               j?V(4,2.5f,5):V(2.5f,4,5),32,V(),Ad);
        if(!s.overflow) {
            Light& l=s.lights[s.n-1];
            l.emitter=s.count-1;
            l.tile=16+j; l.width=7.46f; l.height=6.82f;
        }
        for(int i=0;i<6;i++) {
            float z=4.f+float((i*3+j)%5);
            s.Box(V(22.f+2*i,(j?1.f:-1.f)*(1.6f+3*i),z),V(3,2.94f,2*z),
                  Stone,V(.08f,.14f,.17f),Base);
        }
    }
    for(int side=-1;side<=1;side+=2) {
        s.Box(V(7,side*7.91f,.085f),V(16,.16f,.17f),Iron,V(.25f,.4f,.48f),Base);
        s.Box(V(7,side*7.91f,.18f),V(16,.111f,.03f),Glow,V(.04f,.8f,1.5f),Neon);
    }
}

// A controlled partial eclipse. Same barrier and signs on both sides of the test.
inline void screenTest(Scene& s) {
    upgradedStreet(s,9,0,true);
    s.Box(V(8,-1.7f,1.48f),V(.42f,3.4f,2.96f),Iron,V(.21f,.25f,.29f),Base);
    for(int j=-1;j<=1;j+=2) {
        s.Box(V(7.76f,-1.7f+j*1.63f,1.5f),V(.11f,.1f,3),Iron,V(.43f,.48f,.57f),Base);
        s.Box(V(7.69f,-1.7f+j*1.63f,1.5f),V(.036f,.044f,2.8f),Glow,V(2.f,.65f,.06f),Streetlight);
    }
    for(int i=0;i<8;i++) s.Box(V(7.76f,-1.7f,.25f+.34f*i),V(.1f,3.13f,.059f),Iron,V(.4f,.5f,.6f),Base);
}

inline bool flatPatch(const Block& b) {
    return (b.kind==Road || b.kind==Marble) && b.size.x>=.5f && b.size.y>=.5f &&
           b.center.z<.1f && b.center.x>=-4.f && b.center.x<=64.f && abs(b.center.y)<=8.f;
}
inline int contact(const Block& a,const Block& b) {
    if(a.kind!=b.kind || abs(a.center.z+.5f*a.size.z-b.center.z-.5f*b.size.z)>.001f) return 0;
    V d=b.center-a.center,h=(a.size+b.size)*.5f;
    if(abs(abs(d.x)-h.x)<.001f && abs(d.y)<h.y-.001f) return d.x<0?1:2;
    if(abs(abs(d.y)-h.y)<.001f && abs(d.x)<h.x-.001f) return d.y<0?4:8;
    return 0;
}
inline Pixel fieldAt(const Pixel* data,V p) {
    float x=clamp(.5f*(p.x+4.f),0,FieldW-1.00001f), y=clamp(p.y+8.f,0,FieldH-1.00001f);
    const Pixel* cell=data+int(x)+int(y)*FieldW;
    auto blend=[](Pixel a,Pixel b,float t)->Pixel {return {lerp(a.rgb,b.rgb,t),lerp(a.w,b.w,t)};};
    return blend(blend(cell[0],cell[1],frac(x)),blend(cell[FieldW],cell[FieldW+1],frac(x)),frac(y));
}

// Allocate one Upgrade per district on the heap, outside the update loop.
struct Upgrade {
    static constexpr int Limit=Scene::MaxBlocks;
    struct Record {
        Selection pick;
        float gain[Slots]={1,1,1,1};
        int pavement=-1;
        int bits[Slots]={15,15,15,15};
        float sunlight=1;
        int face=-1;
        unsigned long long blocked[4]={};
        bool paved=false;
    };
    Record rec[Limit];
    Occlusion occ,withoutFine;
    Pixel field[FieldW*FieldH];
    int flags=0;
    bool fieldDirty=false;
    V prevCar,prevEye;
    float dirtyLeft=-1.e6f,dirtyRight=1.e6f;
    bool localOnly=false;
    int lastCount=-1;
    int paved[Limit],numPaved=0;
    // Static paving topology. Fall back to a full scan on custom dense meshes.
    struct Neighbour { unsigned short i,h,edge; };
    Neighbour neighbours[1024];
    int numNeighbours=-1;
    int previousLights=-1;
    // The lattice contains ALL diffuse emitters, including those not in K.
    // Only view-independent quantities are cached here.
    void rebuildField(const Scene& sc,float day) {
        Shader s;
        V sun=s.diskDir(day)*100.f;
        for(int y=0;y<FieldH;y++) for(int x=0;x<FieldW;x++) {
            V p(2.f*x-4.f,y-8.f,(y<4 || y>12)?.15f:0.f);
            if(localOnly && (p.x<dirtyLeft || p.x>dirtyRight)) continue;
            Pixel& dst=field[x+FieldW*y];
            dst.rgb=V();
            dst.w=flags&Shadows?occ.visibility(p,p+sun):1.f;
            for(int i=0;i<sc.n;i++) {
                const Light& l=sc.lights[i];
                V d=l.center-p;
                if(d.z<=0 || dot(d,d)>=l.reach*l.reach || luma(l.color)<=0.f) continue;
                V e=incident(l,p,V(0,0,1));
                if((flags&Shadows) && occ.visibility(p,l.center)<.5f) continue;
                dst.rgb+=e;
            }
        }
    }
    // Car-only dirty interval is specific to the stock street's first car.
    // Pass reset for topology, settings, custom moving lights and external blockers.
    void update(const Scene& sc,V eye,int k,float wet,float day,Strategy method,int features,bool reset,bool incremental=true,
                Stability* motion=nullptr,float dt=0,bool movingDistrict=false) {
        k=k<=1?1:(k>=Slots?Slots:k);
        reset=reset || sc.count!=lastCount || flags!=features || previousLights!=sc.n;
        flags=features; lastCount=sc.count; previousLights=sc.n;
        V car;
        for(int i=0;i<sc.n;i++) if(sc.lights[i].group==Car) {car=sc.lights[i].center;break;}
        V movement=car-prevCar;
        // The animated Night layout has more than one moving hull. A full
        // geometry refresh and a shot-history reset are separate operations.
        if(!(flags&Cached)) motion=nullptr;
        if(motion) motion->begin(reset,dt);
        bool dirty=reset || movingDistrict || dot(movement,movement)>1.e-10f;
        localOnly=incremental && !movingDistrict && !motion && dirty && !reset && (flags&Shadows);
        // Max axial source influence in CLStreet is 24 m. Include the full
        // 4 m car body at both ends of a teleport. Sun slope > .4 limits
        // the 1.4 m car shadow to less than 4 m along X.
        dirtyLeft=min(car.x,prevCar.x)-25.f;
        dirtyRight=max(car.x,prevCar.x)+29.f;
        const float carLeft=min(car.x,prevCar.x)-.2f;
        const float carRight=max(car.x,prevCar.x)+4.3f;
        bool still=dot(prevEye-eye,prevEye-eye)<1.e-10f;
        prevEye=eye;
        prevCar=car;
        bool finer=(flags&FineShadows) && (flags&Shared);
        if(dirty && (flags&Shadows)) {
            occ.build(sc);
            if(finer) withoutFine.build(sc,true);
        }
        const Occlusion& mirrored=finer?withoutFine:occ;
        fieldDirty=(dirty || (motion && motion->fieldPending)) && (flags&Shared);
        if(fieldDirty) {
            if(motion && !reset) {
                Pixel before[FieldW*FieldH];
                for(int t=0;t<FieldW*FieldH;t++) before[t]=field[t];
                rebuildField(sc,day);
                for(int t=0;t<FieldW*FieldH;t++) {
                    field[t].rgb=motion->follow(before[t].rgb,field[t].rgb);
                    field[t].w=motion->follow(before[t].w,field[t].w);
                }
                motion->fieldPending=motion->pending;
            } else rebuildField(sc,day);
        }
        Shader s;
        V sun=s.diskDir(day)*100.f;
        numPaved=0;
        for(int i=0;i<sc.count;i++) {
            const Block& b=sc.blocks[i];
            if(b.kind>=Glow) continue;
            Record& a=rec[i];
            a.paved=(flags&Shared) && flatPatch(b) && (!(flags&Cached) || numPaved<256);
            a.pavement=a.paved?numPaved:-1;
            Rect r=receiver(b,eye,motion&&!reset?a.face:-1);
            if(a.paved) {
                r={b.center+V(0,0,.5f*b.size.z),V(0,0,1),V(1,0,0),V(0,1,0),
                   b.size.x*.5f,b.size.y*.5f,b.kind,b.color};
                paved[numPaved++]=i;
            }
            if(localOnly && still && b.group!=Car &&
               (b.center.x-.5f*b.size.x>dirtyRight || b.center.x+.5f*b.size.x<dirtyLeft)) {
                // The neighbour pass rebuilds edge bits even on retained records.
                if(a.paved) for(int j=0;j<k;j++) a.bits[j]&=15;
                continue;
            }
            int face=int(dot(r.n,V(1,2,3)))+3;
            if(b.rotated) {
                V local(dot(r.n,crossV(b.right,b.up)),dot(r.n,b.right),dot(r.n,b.up));
                face=int(floor(dot(local,V(1,2,3))+3.5f));
            }
            bool geometry=dirty || face!=a.face;
            bool retrace=reset || movingDistrict || !incremental || b.group==Car || face!=a.face;
            a.face=face;
            if(geometry || motion) {
                a.sunlight=(flags&Shadows) && !a.paved && dot(r.n,sun)>0.f?occ.visibility(r.c,r.c+sun):1.f;
                if(geometry && retrace) for(int w=0;w<4;w++) a.blocked[w]=0;
            }
            auto eligible=[&](int j) {
                if(!(flags&Shadows) || a.paved) return true;
                unsigned long long bit=1ull<<(j%64);
                const Light& l=sc.lights[j];
                bool canChange=retrace || l.group==Car ||
                    (min(r.c.z,l.center.z)<=1.45f &&
                     min(r.c.x,l.center.x)<=carRight && max(r.c.x,l.center.x)>=carLeft &&
                     min(r.c.y,l.center.y)<=-.88f && max(r.c.y,l.center.y)>=-2.96f);
                if(geometry && canChange) {
                    if(occ.visibility(r.c,l.center)<.5f) a.blocked[j/64]|=bit;
                    else a.blocked[j/64]&=~bit;
                }
                return (a.blocked[j/64]&bit)==0;
            };
            Selection target=chooseFiltered(r,eye,sc.lights,sc.n,k,wet,method,reset?nullptr:&a.pick,eligible,
                                  (k==1 || (flags&Oriented)) && a.paved && (flags&Details), (flags&Oriented)!=0,
                                  motion && a.paved);
            if(motion) {
                motion->update(i,a.pavement,r,sc,k,a.pick,target,a.gain,a.sunlight);
            }
            else {
                a.pick=target;
                for(float& w:a.gain) w=1.f;
            }
            if(!a.paved) continue;
            for(int j=0;j<k;j++) {
                a.bits[j]=15;
                if(!(flags&Shadows) || a.pick.id[j]<0) continue;
                const Light& lamp=sc.lights[a.pick.id[j]];
                int mask=0;
                for(int t=0;t<4;t++) {
                    V corner=r.c+V(t&1?r.hu:-r.hu,t&2?r.hv:-r.hv,0);
                    V source=lamp.center;
                    // A wide display may span two sides of a blocker. Trace
                    // toward the point the mirror sees, clamped to the panel.
                    if(lamp.tile>=0 && (flags&Details) && (flags&Oriented)) {
                        V ray=corner-eye;
                        ray.z=-ray.z;
                        V hit=s.cardPoint(source-corner,ray,lamp.right/lamp.width,lamp.up/lamp.height);
                        V panelFace=crossV(lamp.right,lamp.up);
                        if(dot(source-corner,panelFace)<=0) continue;
                        if(dot(ray,panelFace)>.0001f)
                            source+=lamp.right*((saturate(hit.x)-.5f)*lamp.width)+
                                    lamp.up*((.5f-saturate(hit.y))*lamp.height);
                    } else if(lamp.tile>=0 && !(flags&Oriented) && (flags&Details) && corner.x>eye.x+.01f && source.x>corner.x) {
                        float tRay=(source.x-corner.x)/(corner.x-eye.x);
                        source.y+=clamp(corner.y+(corner.y-eye.y)*tRay-source.y,-.5f*lamp.width,.5f*lamp.width);
                        source.z+=clamp(corner.z+(eye.z-corner.z)*tRay-source.z,-.5f*lamp.height,.5f*lamp.height);
                    }
                    if(mirrored.visibility(corner,source)>.5f) mask|=1<<t;
                }
                a.bits[j]=mask;
            }
            if(motion) for(int j=0;j<k;j++) motion->corners(a.pavement,j,a.pick.id[j],a.bits[j]);
        }
        // Preserve common emitters by identity, never interpolate slot indices.
        auto reconcile=[&](int i,int h,int edge) {
            int opposite=(edge&5)?edge*2:edge/2;
            Record& a=rec[i];Record& z=rec[h];
            if(motion) {
                int side=edge==1?0:edge==2?1:edge==4?2:3;
                auto share=[&](Record& x,Record& y,int dir) {
                    for(int j=0;j<k && x.pick.id[j]>=0;j++) {
                        float other=-1;
                        for(int t=0;t<k;t++) if(y.pick.id[t]==x.pick.id[j]) other=y.gain[t];
                        if(other<0) motion->paving[x.pavement][j].edge[dir]=0;
                        else motion->boundary(x.pavement,j,dir,x.gain[j],other);
                    }
                };
                share(a,z,side);share(z,a,side^1);
            }
            for(int j=0;j<k;j++) {
                if(a.pick.id[j]>=0 && !z.pick.contains(a.pick.id[j])) a.bits[j]|=16*edge;
                if(z.pick.id[j]>=0 && !a.pick.contains(z.pick.id[j])) z.bits[j]|=16*opposite;
            }
        };
        if(!reset && incremental && numNeighbours>=0) {
            for(int t=0;t<numNeighbours;t++) {
                auto pair=neighbours[t];
                reconcile(pair.i,pair.h,pair.edge);
            }
        } else {
            numNeighbours=0;
            for(int x=0;x<numPaved;x++) for(int y=x+1;y<numPaved;y++) {
                int i=paved[x],h=paved[y],edge=contact(sc.blocks[i],sc.blocks[h]);
                if(!edge) continue;
                reconcile(i,h,edge);
                if(numNeighbours>=0 && numNeighbours<1024)
                    neighbours[numNeighbours++]={static_cast<unsigned short>(i),static_cast<unsigned short>(h),
                                                 static_cast<unsigned short>(edge)};
                else numNeighbours=-1;
            }
        }
    }
    void write(Pixel* dst,const Scene& sc,int i,int k) const {
        const Record& a=rec[i];
        const Block& b=sc.blocks[i];
        if(b.kind>=Glow) {
            dst[0]={b.color,float(b.kind)};
            if(b.tile>=0) {
                dst[0].w=16.f+b.tile;
                dst[1]={V(b.center.y,b.center.z,b.size.y),b.size.z};
            }
            return;
        }
        pack(dst,b,a.pick,sc.lights,k);
        dst[1].w=a.sunlight;
        if(a.paved) {
            dst[0].w+=8.f;
            dst[1]={V(b.center.x,b.center.y,1.f/b.size.x),1.f/b.size.y};
        }
        for(int j=0;j<k && j<Slots;j++) {
            if(a.pick.id[j]<0) continue;
            const Light& l=sc.lights[a.pick.id[j]];
            dst[4+3*j].rgb=l.color*a.gain[j];
            dst[4+3*j].w=a.paved?float(a.bits[j]):15.f;
            if((flags&Details) && l.tile>=0) {
                dst[2+3*j].w=-float(l.tile+1);
                dst[3+3*j].rgb=V(l.width,l.radius,l.height);
            }
        }
    }
};
} // namespace cl
