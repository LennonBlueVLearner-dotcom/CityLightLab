#pragma once
#include "CLFine.h"

namespace cl {
// Build one small 4-channel visibility texture covering all selected lights
// on each relevant floor tile. No frame-time per-pixel mask decoding in Cached.
struct Visibility {
    FineField fine;
    unsigned char pixels[256*256*4]={};
    unsigned char curves[256][256];
    int tile[Scene::MaxBlocks];
    unsigned int prior[256]={};
    bool ready[256]={};
    bool haveCurves=false;
    int count=0,dirtyRows=0;
    static int offset(int index,int x=0,int y=0) {
        return 4*(16*(index%16)+x+256*(16*(index/16)+y));
    }
    void initializeCurves() {
        if(haveCurves) return;
        Shader s;
        for(int mask=0;mask<256;mask++) for(int y=0;y<16;y++) for(int x=0;x<16;x++)
            curves[mask][x+16*y]=(unsigned char)(.5f+255.f*s.sharedWeight(float(mask),x/15.f,y/15.f));
        haveCurves=true;
    }
    void update(const Scene& sc,const Upgrade& fx,V eye,int k,const Stability* motion=nullptr) {
        const bool cache=(fx.flags&Cached)!=0;
        const bool detail=(fx.flags&FineShadows) && (fx.flags&Shadows);
        if(cache) initializeCurves();
        if(detail) fine.update(sc,fx,eye,k,motion);
        else fine.clear();
        // Identical edge/visibility bit patterns can share the same tile.
        unsigned short used[512]={};
        count=0;dirtyRows=0;
        for(int j=0;j<fx.numPaved;j++) {
            int i=fx.paved[j];
            const auto& rec=fx.rec[i];
            int sub=detail?fine.tile[i]:-1;
            tile[i]=-1;
            int masks[4]={15,15,15,15};
            unsigned int key=0;
            bool any=sub>=0;
            bool fractional=false;
            for(int s=0;s<k;s++) {
                if(cache && rec.pick.id[s]>=0) masks[s]=rec.bits[s];
                if(cache && motion && rec.pick.id[s]>=0 && motion->paving[j][s].partial) fractional=true;
                any=any || masks[s]!=15;
                key|=static_cast<unsigned int>(masks[s])<<(8*s);
            }
            if(!any && !fractional) continue;
            if(sub<0 && !fractional) {
                unsigned int h=(key*2654435769u)>>23;
                while(used[h]!=0 && prior[used[h]-1]!=key) h=(h+1)&511;
                if(used[h]!=0) {tile[i]=used[h]-1;continue;}
                if(count<256) used[h]=static_cast<unsigned short>(count+1);
            }
            if(count>=256) continue;
            tile[i]=count++;
            int t=tile[i];
            if(sub<0 && !fractional && ready[t] && prior[t]==key) continue;
            ready[t]=sub<0 && !fractional;
            prior[t]=key;
            dirtyRows=16*(t/16+1);
            for(int y=0;y<16;y++) {
                unsigned char* out=pixels+offset(t,0,y);
                const unsigned char* src=sub<0?nullptr:fine.pixels+offset(sub,0,y);
                for(int x=0;x<16;x++) {
                    for(int c=0;c<4;c++) {
                        int value=cache?curves[masks[c]][16*y+x]:255;
                        if(fractional && c<k && motion->paving[j][c].partial)
                            value=int(.5f+255.f*motion->paving[j][c].weight(x/15.f,y/15.f));
                        if(src) value=(value*src[x*4+c]+127)/255;
                        out[x*4+c]=(unsigned char)value;
                    }
                }
            }
        }
    }
    float sample(int i,int c,float tx,float ty) const {
        int t=tile[i];if(t<0) return 1;
        float x=15.f*saturate(tx), y=15.f*saturate(ty);
        int a=x>=15?14:int(x),b=y>=15?14:int(y);
        const unsigned char* v=pixels+offset(t,a,b)+c;
        return lerp(lerp(float(v[0]),float(v[4]),x-a),
                    lerp(float(v[1024]),float(v[1028]),x-a),y-b)/255.f;
    }
    // Reject a whole paved patch only when its padded bounding rectangle
    // misses the projected card. Preserve the analytic highlight either way.
    static bool skipCard(const Block& b,const Light& l,V eye) {
        float z=b.center.z+b.size.z*.5f;
        float h=eye.z-z;
        if(h<.6f || h>5.f || b.center.x>eye.x+28.f) return false;
        V ext=magnitudes(l.right)*(.5f*l.width)+magnitudes(l.up)*(.5f*l.height);
        if(l.center.z-ext.z<=z) return false;
        float t0=h/(h+l.center.z+ext.z-z),t1=h/(h+l.center.z-ext.z-z);
        V mid=lerp(eye,l.center,(t0+t1)*.5f);
        V pad=ext*t1+magnitudes(l.center-eye)*(.5f*(t1-t0))+b.size*.5f;
        float guard=.11f+.013f*dot(b.center-eye,b.center-eye)/h;
        return abs(mid.x-b.center.x)>pad.x+guard || abs(mid.y-b.center.y)>pad.y+guard;
    }
    static V magnitudes(V p) {return V(abs(p.x),abs(p.y),abs(p.z));}
    // Records remain 16 RGBA16F texels. Reserve entries 14/15 for
    // projection axes of the first two slots even on the K4 material.
    void write(Pixel* out,const Scene& sc,const Upgrade& fx,int i,int k) const {
        fx.write(out,sc,i,k);
        const Block& b=sc.blocks[i];
        if(b.kind>=Glow) {
            if(b.tile>=0) {
                out[1]={b.center,0};
                out[2]={b.right/b.size.y,0};
                out[3]={b.up/b.size.z,0};
            }
            return;
        }
        const auto& a=fx.rec[i];
        // Value 5 follows Stone in V3. V4 decodes a wettable overlay.
        if((fx.flags&Cached) && b.kind==Stone && b.roadPaint) out[0].w=5.f;
        if(a.paved && tile[i]>=0) out[0].w=-1.f-b.kind-2.f*tile[i];
        for(int j=0;j<k;j++) {
            int id=a.pick.id[j];
            if(id<0) continue;
            const Light& l=sc.lights[id];
            // Cached visibility is in Fine. Reuse the old corner-mask word
            // for ad lights, including proxy-only and culled image lobes.
            if((fx.flags&Cached) && (l.group==Ad || l.tile>=0)) out[4+3*j].w=-1.f;
            if(l.tile<0 || !(fx.flags&Details)) continue;
            if((fx.flags&Cached) && a.paved && skipCard(b,l,fx.prevEye)) {
                out[2+3*j].w=l.tile>=16?-20.f:-19.f;
                out[3+3*j].rgb=l.axis;
                continue;
            }
            if(j>=2) {
                // Indexed by block in the host harness. UE remaps these
                // coordinates to the actual emitter record after packing.
                if(l.emitter>=0 && l.emitter<sc.count && sc.blocks[l.emitter].tile==l.tile)
                    out[3+3*j].rgb=V(float(l.emitter%64),float(l.emitter/64),dot(l.axis,l.up)*l.height);
                else {out[2+3*j].w=l.radius;out[3+3*j].rgb=l.axis;}
                continue;
            }
            out[3+3*j].rgb=l.right/l.width;
            out[14+j]={l.up/l.height,dot(l.axis,l.up)*l.height};
        }
    }
};
} // namespace cl
