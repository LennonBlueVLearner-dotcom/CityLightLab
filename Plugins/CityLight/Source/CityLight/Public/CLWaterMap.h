#pragma once
#include "CLCore.h"

namespace cl {
// Linear RGBA8. Sample with wrapping and bilinear filtering at P.xy / 12.8.
// For fine asphalt read A again at P.xy / 1.28. No light or view inputs.
struct WaterMap {
    unsigned char pixels[256*256*4];

private:
    // Pure unsigned arithmetic keeps the pattern independent of srand / frame order.
    static unsigned hash(unsigned x,unsigned y,unsigned seed) {
        unsigned h=x*0xad4d8951u ^ y*0x9e3779b1u ^ seed*0x85ebca6bu;
        h=(h^(h>>16))*0x7feb352du;
        h=(h^(h>>15))*0x846ca68bu;
        return h^(h>>16);
    }
    static float value(int i,int j,int seed) {
        return float(hash(unsigned(i),unsigned(j),unsigned(seed))>>8)*(1.f/8388608.f)-1.f;
    }
    static unsigned char byteOf(float a) {
        return static_cast<unsigned char>(saturate(a)*255.f+.5f);
    }

    // Periodic cubic value noise and the two analytic derivatives in lattice
    // coordinates. The last interval interpolates back to the first grid point.
    struct Cell { float h,dx,dy; };
    static Cell noise(float u,float v,int w,int h,int seed) {
        float x=frac(u)*float(w),y=frac(v)*float(h);
        int i=int(x),j=int(y);
        x-=float(i); y-=float(j);
        if(i==w) i=0;
        if(j==h) j=0;
        int k=i+1==w?0:i+1, l=j+1==h?0:j+1;
        float a=value(i,j,seed), b=value(k,j,seed);
        float c=value(i,l,seed), d=value(k,l,seed);
        float sx=x*x*(3.f-2.f*x),sy=y*y*(3.f-2.f*y);
        return {lerp(lerp(a,b,sx),lerp(c,d,sx),sy),
                lerp(b-a,d-c,sy)*(6.f*x*(1.f-x)),
                lerp(c-a,d-b,sx)*(6.f*y*(1.f-y))};
    }

    // Stamp only each drop's bounding square. Integer wrap also carries partial
    // circles across texture edges. At 5 cm per pixel the rings are ~21 cm apart.
    void rings() {
        for(int i=0;i<17;i++) {
            unsigned q=hash(unsigned(i),3u,134u);
            int cx=int(q&255u),cy=int((q>>8)&255u),radius=10+int((q>>16)&7u);
            float amplitude=.44f+.21f*float(q>>24)/255.f;
            for(int y=-radius;y<=radius;y++) for(int x=-radius;x<=radius;x++) {
                int r2=x*x+y*y;
                if(!r2 || r2>=radius*radius) continue;
                float r=sqrtf(float(r2)),t=r/float(radius);
                float mask=saturate((t-.08f)/.33f)*saturate((1.f-t)/.34f);
                float d=.5f*amplitude*mask*sinf((r-.56f*float(radius))*1.48f)/r;
                unsigned j=4*((unsigned(cx+x)&255u)+256*(unsigned(cy+y)&255u));
                pixels[j+1]=byteOf(float(pixels[j+1])/255.f+float(x)*d);
                pixels[j+2]=byteOf(float(pixels[j+2])/255.f+float(y)*d);
            }
        }
    }
public:
    // Separable 5 cm tent on slopes only. At 24 Hz the travelling eye can
    // cross one texel per frame. Limit high-frequency UV deflections before
    // they move fine lettering, retaining the basin and aggregate bit for bit.
    void prefilterSlopes() {
        for(int pass=0;pass<2;pass++) for(int row=0;row<256;row++) {
            for(int c=1;c<=2;c++) {
                unsigned char line[256];
                int stride=pass?1024:4;
                unsigned char* base=pixels+row*(pass?4:1024)+c;
                for(int j=0;j<256;j++) line[j]=base[stride*j];
                for(int j=0;j<256;j++) base[stride*j]=static_cast<unsigned char>(
                    (line[(j+255)&255]+2*line[j]+line[(j+1)&255]+2)/4);
            }
        }
    }
    // Fill in place. Allocate the owning WaterMap once, off the game-thread stack.
    void build() {
        for(int y=0;y<256;y++) for(int x=0;x<256;x++) {
            float u=(float(x)+.5f)/256.f, v=(float(y)+.5f)/256.f;
            float ax=noise(u,v,5,6,1).h, bx=noise(u,v,14,19,2).h;
            float ay=noise(u,v,4,5,3).h, by=noise(u,v,17,21,4).h;

            // Two scales of domain warp break the long axis-aligned depressions
            // into connected pools. Fine gravel roughens their shorelines.
            float s=u+.055f*ax+.016f*bx,t=v+.050f*ay+.014f*by;
            float basin=noise(s,t,4,8,6704).h + .68f*noise(s,t,9,18,6705).h
                       +.42f*noise(s,t,17,32,6706).h + .24f*noise(s,t,32,53,6707).h
                       +.135f*noise(u,v,61,99,6708).h + .069f*noise(u,v,128,173,6709).h
                       +.046f*value(x,y,6710);

            // Two crossing wave trains in integer-sheared coordinates preserve
            // periodicity. Short capillary waves use a weaker spatial warp.
            float a=u+.021f*ax+.007f*bx,b=v+.019f*ay+.005f*by;
            Cell p=noise(a+b,b,29,11,21),q=noise(b-a,a,47,16,22);
            Cell r=noise(a,b,89,24,23),z=noise(a,b,27,75,24);
            float gust=.89f+.48f*noise(u,v,7,8,17).h;
            float dx=.129f*p.dx-.120f*q.dx+.041f*q.dy+.141f*r.dx+.048f*z.dx;
            float dy=.129f*p.dx+.049f*p.dy+.120f*q.dx+.038f*r.dy+.133f*z.dy;

            // A separate grain band makes both fine aggregate and larger chips.
            float chips=noise(u,v,87,95,40).h;
            float grain=.5f+.203f*value(x,y,41)+.155f*chips+
                        .078f*clamp(chips*4.8f,-1.f,1.f)+.10f*noise(u,v,37,41,42).h;
            unsigned char* dst=pixels+4*(y*256+x);
            dst[0]=byteOf(.47f+.37f*basin);
            dst[1]=byteOf(.5f+.5f*gust*dx);
            dst[2]=byteOf(.5f+.5f*gust*dy);
            dst[3]=byteOf(grain);
        }
        rings();
    }
};
} // namespace cl
