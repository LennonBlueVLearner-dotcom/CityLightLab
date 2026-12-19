#pragma once
#include "CLCore.h"

namespace cl {
// History is entirely in district space. No frame texture, velocity buffer,
// extra slot, or previous camera projection is needed by the pixel shader.
struct Stability {
    struct Surface {
        float phase[Slots]={};
        V residual;
        float sunlight=1;
    } history[Scene::MaxBlocks];
    struct Mask {
        int id=-1;
        float open[4]={},edge[4]={};
        bool partial=false;
        // Edge factors are ratios. Both sides of a shared edge see the
        // smaller of the two gains, including while an ID enters/leaves K.
        float weight(float x,float y) const {
            float a=lerp(open[0],open[1],x),b=lerp(open[2],open[3],x);
            auto ramp=[](float ratio,float d) {
                float t=saturate(d*6.f);
                return lerp(ratio,1.f,t*t*(3.f-2.f*t));
            };
            float u=min(ramp(edge[0],x),ramp(edge[1],1.f-x));
            float v=min(ramp(edge[2],y),ramp(edge[3],1.f-y));
            return lerp(a,b,y)*min(u,v);
        }
    } paving[256][Slots];
    bool reset=true, pending=false,fieldPending=false;
    float step=0, blend=0;
    void begin(bool cut,float dt) {
        reset=cut;pending=false;
        if(cut) fieldPending=false;
        float seconds=clamp(dt,0.f,1.f);
        step=seconds/.46f;
        blend=1.f-expf(-seconds/.19f);
    }
    // Modulate in a perceptual domain. Tiny linear values on a dark
    // background would otherwise produce a strong first or final flash.
    static float gain(float t) {
        float a=t*t;return a*(.042f+.958f*a);
    }
    float follow(float from,float to) {
        if(reset || abs(from-to)<.00005f+.000003f*abs(to)) return to;
        float a=lerp(sqrtf(max(0,from)),sqrtf(max(0,to)),blend);
        if(blend>0 && a*a==from) return to;
        pending=true;
        return a*a;
    }
    V follow(V from,V to) {
        return V(follow(from.x,to.x),follow(from.y,to.y),follow(from.z,to.z));
    }
    void update(int i,int p,const Rect& r,const Scene& sc,int k,Selection& active,
                const Selection& target,float* scale,float& sun) {
        Surface& h=history[i];
        Selection next;
        int count=0;
        const bool paved=p>=0;
        auto add=[&](int id,float phase,float rank) {
            if(count==k || id<0) return;
            next.id[count]=id;
            next.score[count]=rank;
            h.phase[count]=phase;
            scale[count++]=gain(phase);
        };
        // Retain the real source until fully dark. Never morph an axis, card
        // index, sign texture or position into the next emitter's parameters.
        if(!reset) for(int j=0;j<k && active.id[j]>=0;j++) {
            int id=active.id[j];
            bool keep=target.contains(id);
            float phase=saturate(h.phase[j]+(keep?step:-step));
            if(!keep) pending=true;
            if(phase>0 || keep) add(id,phase,active.score[j]);
        }
        for(int j=0;j<k && target.id[j]>=0;j++) {
            int id=target.id[j];
            if(!next.contains(id)) add(id,reset?1.f:0.f,target.score[j]);
        }
        for(int j=0;j<count;j++) if(h.phase[j]<1.f) pending=true;
        if(!paved) {
            // Compensate missing diffuse while detailed slots change hands.
            V diffuse=target.residual;
            for(int j=0;j<k && target.id[j]>=0;j++)
                diffuse+=incident(sc.lights[target.id[j]],r.c,r.n);
            for(int j=0;j<count;j++)
                diffuse=diffuse-incident(sc.lights[next.id[j]],r.c,r.n)*scale[j];
            next.residual=h.residual=follow(h.residual,positive(diffuse));
            sun=h.sunlight=follow(h.sunlight,sun);
        } else {
            Mask previous[Slots];
            for(int j=0;j<k;j++) previous[j]=paving[p][j];
            for(int j=0;j<k;j++) {
                Mask& m=paving[p][j];
                m=Mask{};
                if(reset || next.id[j]<0) continue;
                for(int a=0;a<k;a++) if(previous[a].id==next.id[j]) m=previous[a];
            }
        }
        active=next;
    }
    void corners(int p,int j,int id,int bits) {
        Mask& m=paving[p][j];
        m.partial=false;
        for(int b=0;b<4;b++) {
            float v=(bits>>b)&1?1.f:0.f;
            float& a=m.open[b];
            if(reset || m.id!=id) a=v;
            if(a!=v) {
                float x=sqrtf(a);
                x=saturate(x+(v>0?step:-step));
                a=x*x;
                if(a!=v) pending=m.partial=true;
            }
            m.edge[b]=1.f;
        }
        m.id=id;
    }
    void boundary(int p,int j,int side,float here,float there) {
        if(here<=0 || there>=here) return;
        Mask& m=paving[p][j];
        m.edge[side]=min(m.edge[side],there/here);
        // A neighbour that just acquired the same ID still has zero gain.
        // It must not clear this border for one frame before ramping up.
        m.partial=true;
    }
};
} // namespace cl
