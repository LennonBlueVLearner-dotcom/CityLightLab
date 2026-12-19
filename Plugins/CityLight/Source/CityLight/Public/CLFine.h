#pragma once
#include "CLUpgrade.h"
#include <string.h>

namespace cl {

// Optional sub-tile visibility for explicitly flagged thin blockers. The
// four channels follow the CURRENT light-slot order of one paved receiver.
// GPU UV = (16 * float2(tile % 16,tile / 16) + .5 + 15*saturate(xy)) / 256.
// Sample with bilinear filtering, no sRGB or mips. Keep this object on the heap.
struct FineField {
    static constexpr int Side=256, Pitch=16, Capacity=256;
    unsigned char pixels[Side*Side*4];
    int tile[Scene::MaxBlocks];
    int count=0;
    bool overflow=false;

    FineField() { memset(pixels,255,sizeof(pixels)); clear(); }
    void clear() {
        for(int& t:tile) t=-1;
        count=0; overflow=false;
    }

private:
    using Bits=unsigned long long;
    // Four sub-samples per axis. Sub-row i contains 64 horizontal rays.
    static constexpr int Grid=Pitch*4;
    static_assert(Grid==64 && Slots==4,"This layout uses 64-bit runs and RGBA");
    static int offset(int t) {return ((t/16)*Pitch*Side+(t%16)*Pitch)*4;}
    // Clip x in [a,b] against slope*x + intercept <= 0.
    static bool trim(float& a,float& b,float slope,float intercept) {
        if(abs(slope)<1.e-10f) return intercept<=0.f;
        const float at=-intercept/slope;
        if(slope>0) b=min(b,at); else a=max(a,at);
        return a<=b;
    }
    // At positive depths t in [t0,t1], the projection of the interval
    // [a,b] onto the receiver is bounded by the two extremal values of x/t.
    static float low(float a,float inv0,float inv1) {return a*(a<0?inv0:inv1);}
    static float high(float b,float inv0,float inv1) {return b*(b<0?inv1:inv0);}

    struct Rays {
        V origin,first,step,n,edges[4];
        float plane=0,nearT=0,farT=0;
        bool panel=false;
        // Ray O + t*d. d is chosen so t=1 lands on the receiving plane.
        // Point lights start at O, whereas posters start at t=1 and extend
        // away from the virtual eye O up to the actual emitting rectangle.
        bool setup(const Block& b,const Light& l,V eye,bool hasImage) {
            const float z=b.center.z+b.size.z*.5f;
            panel=hasImage && l.tile>=0 && l.width>0 && l.height>0;
            if(panel) {
                if(eye.z<=z+.001f) return false;
                origin=V(eye.x,eye.y,2*z-eye.z);
                const V c=l.center-origin;
                n=crossV(l.right,l.up);
                plane=dot(c,n);
                if(plane<=.0001f) return false;
                // Distances to the four edges multiplied through by dot(n,d).
                // These are linear half-spaces, even on a tilted panel.
                V u=l.right*plane-n*dot(c,l.right),v=l.up*plane-n*dot(c,l.up);
                edges[0]= u-n*(l.width*.5f); edges[1]=-u-n*(l.width*.5f);
                edges[2]= v-n*(l.height*.5f);edges[3]=-v-n*(l.height*.5f);
                nearT=1.00001f;
                farT=(c.z+.5f*(l.width*abs(l.right.z)+l.height*abs(l.up.z)))/(eye.z-z);
                if(farT<=nearT) return false;
            } else {
                if(l.center.z<=z+.0001f) return false;
                origin=l.center;
                nearT=.00001f; farT=.99999f;
            }
            step=V(b.size.x/60.f,b.size.y/60.f,0);
            // Both adjoining tiles centre their endpoint texels on the edge.
            first=V(b.center.x-.5f*b.size.x,b.center.y-.5f*b.size.y,z)-origin-step*1.5f;
            if(panel) {
                // Reject receiver tiles wholly outside any projected edge.
                for(V e:edges)
                    if(dot(e,first)+63.f*(min(0.f,step.x*e.x)+min(0.f,step.y*e.y))>0)
                        return false;
            }
            return true;
        }

        // Rasterize the exact ray/AABB intersections a whole sub-row at a time.
        // Y and Z slabs constrain t. The X slab then projects to a single run.
        bool project(const Block& blocker,Bits* rows) const {
            const V c=blocker.center-origin,h=blocker.size*.5f;
            const V a=c-h,b=c+h;
            if(!panel && abs(c.x)<=h.x && abs(c.y)<=h.y && abs(c.z)<=h.z)
                return false; // Light attached to its own fixture.
            const float iz=1.f/first.z;
            const float t0=max(nearT,(iz>0?a.z:b.z)*iz);
            const float t1=min(farT,(iz>0?b.z:a.z)*iz);
            if(t1<=t0) return false;
            const float r0=1.f/t0,r1=1.f/t1;
            if(high(b.x,r0,r1)<first.x || low(a.x,r0,r1)>first.x+63.f*step.x) return false;
            const float loY=low(a.y,r0,r1),hiY=high(b.y,r0,r1);
            if(hiY<first.y || loY>first.y+63.f*step.y) return false;
            const int begin=int(ceilf(clamp((loY-first.y)/step.y,0.f,63.f)));
            const int end=int(clamp((hiY-first.y)/step.y,0.f,63.f));
            bool changed=false;
            for(int row=begin;row<=end;row++) {
                float dy=first.y+row*step.y;
                float entry=t0,exitT=t1;
                if(abs(dy)>1.e-9f) {
                    float iy=1.f/dy;
                    entry=max(entry,(iy>0?a.y:b.y)*iy);
                    exitT=min(exitT,(iy>0?b.y:a.y)*iy);
                } else if(a.y>0 || b.y<0) continue;
                if(entry>=exitT) continue;
                float invA=1.f/entry,invB=1.f/exitT;
                float left=max(first.x,low(a.x,invA,invB));
                float right=min(first.x+63.f*step.x,high(b.x,invA,invB));
                if(left>right) continue;
                if(panel) {
                    // The card is reached at plane / dot(n,d). Both the YZ
                    // entry and any positive X entry must precede that hit.
                    float q=dy*n.y+first.z*n.z;
                    if(!trim(left,right,-n.x,-q) ||
                       !trim(left,right,entry*n.x,entry*q-plane)) continue;
                    if(a.x>0 && !trim(left,right,a.x*n.x-plane,a.x*q)) continue;
                    if(b.x<0 && !trim(left,right,plane-b.x*n.x,-b.x*q)) continue;
                    bool inside=true;
                    for(V e:edges) if(!trim(left,right,e.x,e.y*dy+e.z*first.z)) {
                        inside=false; break;
                    }
                    if(!inside) continue;
                }
                const int ix0=int(ceilf(clamp((left-first.x)/step.x,0.f,63.f)));
                // Computing ((first+63*step)-first)/step in floats can yield
                // 62.99999, dropping one of the four taps on a shared edge.
                const int ix1=right>=first.x+63.f*step.x?63:int(clamp((right-first.x)/step.x,0.f,63.f));
                if(ix0>ix1) continue;
                rows[row]|=(~Bits(0)<<ix0)&(~Bits(0)>>(63-ix1));
                changed=true;
            }
            return changed;
        }
    };

    // Sixteen independent four-bit population counts. Union is done before
    // averaging so overlapping rails cannot darken the same ray twice.
    static Bits nibbles(Bits v) {
        v-=(v>>1)&0x5555555555555555ull;
        return (v&0x3333333333333333ull)+((v>>2)&0x3333333333333333ull);
    }
    void storeChannel(int t,int slot,const Bits* rows) {
        unsigned char* dst=pixels+offset(t)+slot;
        for(int y=0;y<Pitch;y++,rows+=4,dst+=4*Side) {
            Bits a=nibbles(rows[0])+nibbles(rows[1]);
            Bits b=nibbles(rows[2])+nibbles(rows[3]);
            for(int x=0;x<Pitch;++x,a>>=4,b>>=4) {
                int hits=int(a&15)+int(b&15);
                dst[4*x]=static_cast<unsigned char>(((16-hits)*255+8)/16);
            }
        }
    }

public:
    void update(const Scene& sc,const Upgrade& fx,V eye,int k,const Stability* motion=nullptr) {
        clear();
        unsigned short fineIds[Scene::MaxBlocks];
        int num=0;
        for(int i=0;i<sc.count;i++) if(sc.blocks[i].fine)
            fineIds[num++]=static_cast<unsigned short>(i);
        if(!num) return;
        for(int p=0;p<fx.numPaved;p++) {
            int i=fx.paved[p];
            const auto& rec=fx.rec[i];
            const Block& patch=sc.blocks[i];
            if(patch.size.x<=0 || patch.size.y<=0) continue;
            for(int j=0;j<k && j<Slots;j++) {
                int id=rec.pick.id[j];
                // Even when all four coarse corners close, trace thin
                // blockers until the last fractional mask has converged.
                if(id<0 || id>=sc.n || (!(rec.bits[j]&15) && !(motion && motion->paving[p][j].partial))) continue;
                Rays rays;
                if(!rays.setup(patch,sc.lights[id],eye,(fx.flags&Details)!=0)) continue;
                Bits rows[Grid]={};
                bool hit=false;
                for(int q=0;q<num;q++) {
                    if(fineIds[q]!=i && rays.project(sc.blocks[fineIds[q]],rows)) hit=true;
                }
                if(!hit) continue;
                if(tile[i]<0) {
                    if(count==Capacity) {overflow=true;return;}
                    tile[i]=count++;
                    unsigned char* dst=pixels+offset(tile[i]);
                    for(int y=0;y<Pitch;y++) memset(dst+4*y*Side,255,4*Pitch);
                }
                storeChannel(tile[i],j,rows);
            }
        }
    }

    float sample(int blockIndex,int slot,float tx,float ty) const {
        if(blockIndex<0 || blockIndex>=Scene::MaxBlocks || slot<0 || slot>=Slots) return 1.f;
        const int t=tile[blockIndex];
        if(t<0) return 1.f;
        const float x=saturate(tx)*15.f,y=saturate(ty)*15.f;
        const int i=int(x),j=int(y);
        const int dx=i<15?4:0,dy=j<15?4*Side:0;
        const unsigned char* p=pixels+offset(t)+(i+Side*j)*4+slot;
        return lerp(lerp(float(p[0]),float(p[dx]),frac(x)),
                    lerp(float(p[dy]),float(p[dx+dy]),frac(x)),frac(y))/255.f;
    }
};
} // namespace cl
