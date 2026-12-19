#pragma once
#include "CLCore.h"
#if defined(_MSC_VER) && !defined(__clang__) && (defined(_M_X64) || defined(_M_ARM64))
#include <intrin.h>
#endif

namespace cl {
// District-local, CPU-only visibility. One bit per opaque proxy. Rebuild after
// changing geometry; switching lights on/off never removes their physical backing.
struct Occlusion {
    static constexpr int Capacity=64;
    int count=0;
    bool overflow=false;
private:
    using Bits=unsigned long long;
    struct Bounds { V lo,hi; };
    Bounds boxes[Capacity];

    // A conservative 1-D overlap test using two prefix/suffix masks. End bins
    // extend to infinity, so models outside the fast region remain correct.
    template<int N,int Offset,int UnitsPerMetre,int MetresPerUnit>
    struct Intervals {
        Bits starts[N]={}, ends[N]={};
        static int bin(float p) {
            return int(clamp(p*(float(UnitsPerMetre)/MetresPerUnit)+float(Offset),0.f,float(N-1)));
        }
        void mark(float a,float b,Bits bit) {
            for(int i=bin(a);i<N;++i) starts[i]|=bit;
            for(int i=bin(b);i>=0;--i) ends[i]|=bit;
        }
        Bits candidates(float a,float b) const {
            return starts[bin(max(a,b))] & ends[bin(min(a,b))];
        }
    };
    Intervals<64,6,1,2> x;
    Intervals<64,32,2,1> y;
    Intervals<32,4,2,1> z;

    static int first(Bits bits) {
#if defined(__clang__) || defined(__GNUC__)
        return __builtin_ctzll(bits);
#elif defined(_MSC_VER) && (defined(_M_X64) || defined(_M_ARM64))
        unsigned long index=0;
        _BitScanForward64(&index,bits);
        return int(index);
#else
        int index=0;
        while((bits&1u)==0u) { bits>>=1; ++index; }
        return index;
#endif
    }

    // Keep the broad phase monotonic when merging exactly aligned facade bays.
    // Never merge across a doorway or project a wider bay onto its neighbours.
    void appendRun(V c,V size) {
        const V half=size*.5f;
        const V a=c-half, b=c+half;
        for(int i=count-1;i>=0;--i) {
            Bounds& box=boxes[i];
            if(box.lo.y!=a.y || box.hi.y!=b.y || box.lo.z!=a.z || box.hi.z!=b.z) continue;
            if(a.x>box.hi.x || b.x<box.lo.x) continue;
            box.lo.x=min(a.x,box.lo.x);
            box.hi.x=max(b.x,box.hi.x);
            x.mark(box.lo.x,box.hi.x,Bits(1)<<i);
            return;
        }
        add(c,size);
    }

    // Avoid 0 * infinity on slab-parallel rays. The proxy skin is inset below.
    static float reciprocal(float d) { return abs(d)<1.e-18f?1.e18f:1.f/d; }
public:
    void clear() {
        count=0; overflow=false;
        x={}; y={}; z={};
    }

    bool add(V center,V fullSize) {
        if(!(fullSize.x>0 && fullSize.y>0 && fullSize.z>0)) return false;
        if(count>=Capacity) { overflow=true; return false; }
        V half=fullSize*.5f;
        const Bounds b={center-half,center+half};
        const Bits bit=Bits(1)<<count;
        boxes[count++]=b;
        x.mark(b.lo.x,b.hi.x,bit);
        y.mark(b.lo.y,b.hi.y,bit);
        z.mark(b.lo.z,b.hi.z,bit);
        return true;
    }

    // Defaults for CLStreet's asset conventions. Other districts can instead
    // call clear() and add() for each authored blocker. Thin decorative bars,
    // lit artwork and window panes deliberately do not consume proxy slots.
    void build(const Scene& scene,bool excludeFine=false) {
        clear();
        if(scene.hullCount>0) {
            for(int j=0;j<scene.hullCount;j++) add(scene.hulls[j].p,scene.hulls[j].size);
            return;
        }
        for(int i=0;i<scene.count;++i) {
            const Block& b=scene.blocks[i];
            if(excludeFine && b.fine) continue;
            const V s=b.size, c=b.center;
            if(b.group==Car) {
                // Fuse lower chassis and bonnet into one hull. Keep the smaller
                // cabin separate so light passes over the bonnet to the road.
                if(b.kind==Iron && s.x>3.f && s.y>1.5f && s.z>.3f)
                    add(c-V(0,0,.052f),V(s.x,s.y,s.z+.258f));
                else if(b.kind==Glass && s.x>2.f && s.y>1.35f && s.z>.25f)
                    add(c+V(0,0,.063f),V(s.x,s.y,s.z+.144f));
                continue;
            }
            if(b.kind==Iron) {
                const float width=max(s.x,s.y), depth=min(s.x,s.y);
                const bool panel=s.z>=1.4f && width>=.7f && depth>=.04f;
                const bool pole=s.z>=2.5f && width<.26f && depth>=.1f && c.z-.5f*s.z<2.f;
                if(panel || pole) add(c,s);
                else if(s.z>=.2f && depth>=1.f && width>=3.f && c.z<8.f)
                    appendRun(c,s); // shop canopies, crossing floor and roof
            } else if(b.kind==Stone && s.z>=1.4f && max(s.x,s.y)>=.7f &&
                      min(s.x,s.y)>=.07f && c.z-.5f*s.z<1.f && s.z<8.f) {
                appendRun(c,s);
            }
        }
        // Give the moving vehicles and street-level blockers first claim on
        // the fixed budget, then include upper storeys and distant towers.
        for(int i=0;i<scene.count;++i) {
            const Block& b=scene.blocks[i];
            if((excludeFine && b.fine) || b.kind!=Stone || b.group==Car) continue;
            const V s=b.size;
            if(s.z>=1.4f && max(s.x,s.y)>=.7f && min(s.x,s.y)>=.07f &&
               (b.center.z-.5f*s.z>=1.f || s.z>=8.f)) appendRun(b.center,s);
        }
    }

    // Test the open segment, in metres. A flush light remains visible on its
    // emitting side; a ray crossing its backing is still rejected. Return a
    // binary sample for interpolation at the caller's chosen spatial frequency.
    float visibility(V receiver,V lightCenter) const {
        Bits mask=x.candidates(receiver.x,lightCenter.x) &
                  y.candidates(receiver.y,lightCenter.y) &
                  z.candidates(receiver.z,lightCenter.z);
        if(!mask) return 1.f;
        const V d=lightCenter-receiver;
        const float extent=max(abs(d.x),max(abs(d.y),abs(d.z)));
        if(extent<=.002f) return 1.f;
        const float pad=.001f/extent;
        const V inv(reciprocal(d.x),reciprocal(d.y),reciprocal(d.z));
        const V bias(.0002f,.0002f,.0002f);
        while(mask) {
            const Bounds& box=boxes[first(mask)];
            mask&=mask-1;
            const V a=(box.lo+bias-receiver)*inv, b=(box.hi-bias-receiver)*inv;
            const float nearT=max(pad,max(min(a.x,b.x),max(min(a.y,b.y),min(a.z,b.z))));
            const float farT=min(1.f-pad,min(max(a.x,b.x),min(max(a.y,b.y),max(a.z,b.z))));
            if(nearT<farT) return 0.f;
        }
        return 1.f;
    }
};
} // namespace cl
