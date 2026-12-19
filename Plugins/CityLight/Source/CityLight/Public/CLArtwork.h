#pragma once
#include "CLCore.h"

// CPU-side source art for the emissive-sign atlas. The layout uses a 100 x 200
// design grid so a square texture cell appears undistorted on a 1:2 panel.
namespace cl {
namespace poster {
struct Sample {
    float x, y;
    bool box(float left, float top, float right, float bottom) const {
        return x>=left && x<=right && y>=top && y<=bottom;
    }
    bool disc(float a, float b, float radius) const {
        return (x-a)*(x-a)+(y-b)*(y-b)<=radius*radius;
    }
    bool line(float a, float b, float c, float d, float width) const {
        float dx=c-a, dy=d-b;
        float t=saturate(((x-a)*dx+(y-b)*dy)/max(.0001f,dx*dx+dy*dy));
        return disc(a+t*dx,b+t*dy,width*.5f);
    }
    bool sparkle(float a, float b, float s) const {
        float dx=abs(x-a), dy=abs(y-b);
        return dx+dy*.36f < .5f*s || dy+dx*.59f < .49f*s;
    }
    // Five-column letterforms for small captions. Bit 4 is the left column.
    bool text(const char* label, int count, float top, float height) const {
        static constexpr unsigned char rows[26][7]={
            {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},
            {15,16,16,16,16,16,15},{30,17,17,17,17,17,30},
            {31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
            {15,16,16,23,17,17,15},{17,17,17,31,17,17,17},
            {31,4,4,4,4,4,31},     {31,2,2,2,2,18,12},
            {17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
            {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},
            {14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
            {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
            {15,16,16,14,1,1,30},  {31,4,4,4,4,4,4},
            {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},
            {17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
            {17,17,10,4,4,4,4},    {31,1,2,4,8,16,31}
        };
        if(x<11.f || x>=89.f || y<top || y>=top+height) return false;
        int col=int((x-11.f)*(6*count-1)/78.f);
        int row=int((y-top)*7.f/height);
        if(col/6>=count || col%6==5 || row>=7) return false;
        return (rows[label[col/6]-'A'][row] & (16>>(col%6)))!=0;
    }
};

// Hand-drawn vertical Xing Chuan sign. Wide strokes survive a blurred reflection.
inline V river(Sample p) {
    const V aqua(.004f,.82f,1.f), blue(.003f,.17f,1.f), mint(.035f,1.f,.55f);
    V ink(.0003f,.0025f,.009f);
    if(!p.box(3,3,97,197)) return blue*.24f;
    if(!p.box(5,6,95,194)) return lerp(aqua,blue,p.y*.005f);
    if(p.box(18,16,82,53) && (!p.box(27,23,73,46)||p.box(25,31,75,38)))
        return lerp(mint,aqua,saturate((p.y-16.f)*.034f));
    if(p.line(26,58,15,72,7) || p.box(23,60,84,67) ||
       p.box(21,74,81,81) || p.box(12,88,88,96) || p.box(46,54,55,94))
        return aqua;
    if(p.box(19,109,30,151) || p.line(24.5f,149,16,170,11) ||
       p.box(44,110,55,168) || p.box(70,106,81,175))
        return lerp(aqua,blue,saturate((p.y-107.f)/69.f));
    if(p.box(15,183,85,188) && frac((p.x-15.f)/15.f)<.68f) return mint;
    return ink;
}

inline V sunset(Sample p) {
    const V peach(1.f,.41f,.015f), pink(1.f,.002f,.178f), violet(.24f,.003f,1.f);
    if(!p.box(3,3,97,197)) return pink*.16f;
    if(!p.box(5,6,95,194)) return lerp(peach,pink,saturate(p.y/80.f));
    V c(.006f,.0004f,.011f);
    if(p.disc(50,56,39) && (p.y<38 || frac((p.y-38.f)/9.f)<.64f))
        c=lerp(peach,pink,saturate((p.y-20.f)/58.f));
    if(p.box(10,55,90,101)) {
        float ridge=min(59.f+.92f*abs(p.x-32.f),69.f+.83f*abs(p.x-74.f));
        if(p.y>=ridge) c=p.y<ridge+4.f?V(1.f,.019f,.43f):violet*.29f;
        float nearRidge=77.f+.76f*abs(p.x-58.f);
        if(p.y>=nearRidge) c=p.y<nearRidge+3.f?violet:V(.015f,.0007f,.046f);
    }
    if(p.box(11,103,89,107) || p.box(11,175,89,179)) return pink;
    if((p.box(13,117,45,165) && !p.box(22,125,36,157)) ||
        p.box(54,117,88,125) || p.box(79,124,88,133) ||
        p.line(83,132,62,161,9))
        return lerp(V(1.f,.056f,.101f),pink,saturate((p.y-116.f)/48.f));
    if(p.box(13,185,87,189) && frac((p.x-13.f)/8.f)<.72f)
        return p.x<40?peach:violet;
    return c;
}

// The remaining panels have a central emblem occupying a 78 x 96 safe area.
inline V emblem(int tile, Sample p, V ink, V a, V b, V c) {
    const float x=p.x, y=p.y, ax=abs(x);
    switch(tile) {
    case 2: // JET: a vertical stack of forward chevrons.
        if(ax<36 && y>-47+.78f*ax && y<23+.78f*ax) {
            float h=y+47-.78f*ax;
            if(frac(h/25.f)<.72f) return h<25?b:(h<50?a:c);
        }
        break;
    case 3: // SEA: a rising sun and three offset waves.
        if(p.disc(0,-11,33) && y<-9) return lerp(c,b,saturate((y+44)/35.f));
        if(ax<37) {
            float h=y-7.f*sin(x*.102f);
            if(h>-2 && h<9) return a;
            if(h>15 && h<26) return b;
            if(h>32 && h<41) return c;
        }
        break;
    case 4: { // ORB: a striped planet, ring and two stars.
        float t=x*.917f-y*.399f, z=x*.399f+y*.917f;
        float r=t*t/1660.f+z*z/144.f;
        if(p.sparkle(-25,-35,10) || p.sparkle(22,36,9)) return b;
        if(r<1.05f && r>.47f && z>=0.f) return c;
        if(p.disc(0,0,28)) return z<-11?b:(z<16?a:c*.5f);
        if(r<1.05f && r>.47f) return c;
        break;
    }
    case 5: // TEA: steam, handle, mug and saucer.
        if(p.box(-35,-12,19,13) || (p.disc(-8,11,27) && y<31))
            return y<0?b:(y>17?c:a);
        if(p.disc(20,3,15) && !p.disc(20,3,8)) return b;
        if(p.box(-38,37,32,43)) return b;
        if(y<-20 && y>-46 && (abs(x+17+3*sin(y*.25f))<4 ||
                                 abs(x-2+3*sin(y*.25f))<4)) return c;
        break;
    case 6: // BOX: an axonometric package.
        if(ax<36 && abs(y)+ax*.57f<43) {
            if(y<-6.f-.54f*ax) return b;
            if(ax>2.f && y>-1.f-.54f*ax) return x<0?a:c;
        }
        break;
    case 7: // POP: six-petal rosette.
        if(p.disc(0,0,10)) return b;
        if(p.disc(0,0,14)) return ink;
        if(p.disc(0,24,15) || p.disc(0,-24,15)) return a;
        if((ax-21)*(ax-21)+(abs(y)-12)*(abs(y)-12)<225) return x*y>0?c:a;
        break;
    case 8: // KWH: high voltage.
        if((y>-45 && y<6 && x>-14.f-(y+45)*.46f && x<22.f-(y+45)*.46f) ||
           (y>-7 && y<46 && x<36.f-(y+7)*1.07f && x>-2.f-.35f*(y+7)))
            return y<-6?b:a;
        if(p.disc(0,0,37) && !p.disc(0,0,31)) return c;
        break;
    case 9: { // FM: a spectrum analyser.
        static constexpr int heights[7]={14,28,19,40,30,17,11};
        int i=int((x+38.f)/11.f);
        if(x>=-38 && i<7 && abs(x-(i-3)*11.f)<4 && abs(y)<heights[i])
            return y<-18?c:(y<8?b:a);
        break;
    }
    case 10: // RED: a pair of cherries.
        if(p.disc(-20,12,6) || p.disc(14,3,6)) return b;
        if(p.disc(-16,20,18)) return a;
        if(p.disc(18,11,18)) return lerp(a,b,.28f);
        if(p.line(-17,18,5,-31,5) || p.line(5,-31,19,11,5) ||
           (p.disc(21,-21,21) && p.disc(19,-45,19))) return c;
        break;
    case 11: // SUN: stellar rays with a two-tone core.
        if(p.disc(0,0,20)) return y<0?b:a;
        if(!p.disc(0,0,26) && p.disc(0,0,39) &&
           (ax<5 || abs(y)<5 || abs(ax-abs(y))<7)) return x*y>0?a:c;
        break;
    case 12: // AIR: paper glider and vapour trail.
        if(p.line(-30,38,2,7,5) || p.line(-12,41,8,21,4)) return b;
        if(p.box(-36,-42,36,29) && y>=-42+.62f*(36-x) && x<=36-.56f*(y+42)) {
            if(y<-42+.97f*(36-x)) return a;
            if(x>36-.87f*(y+42)) return c;
        }
        break;
    case 13: // GEM: cut facets.
        if(y>=-32 && y<-11 && ax<23+.72f*(y+32)) return ax<12?b:c;
        if(y>=-7 && ax<38.f-.74f*(y+7))
            return ax<15.f-.29f*(y+7)?b:(x<0?a:c);
        break;
    case 14: // HOT: an open flame.
        if(p.disc(0,23,15) || (y>-9 && y<24 && ax<.48f*(y+9))) return b;
        if(p.disc(0,11,33) || (y<-5 && y>-46 && abs(x+8.f)<.6f*(y+46)) ||
           (y<0 && y>-27 && abs(x-22.f)<.36f*(y+27))) return a;
        break;
    case 15: // ICE: moonlit summit with a snowcap.
        if(ax<37 && y>=1.48f*ax-21 && y<37)
            return y<4.f-abs(ax-8.f)?b:(x<0?a:c);
        if(p.disc(10,-19,22) && !p.disc(18,-28,19)) return b;
        if(p.sparkle(-25,-28,10)) return a;
        break;
    }
    return ink;
}
} // namespace poster

// u,v are local unpadded UVs, top-left = (0,0). The caller adds tile gutters
// and a single scalar emission multiplier. RGB is linear and within [0,1].
inline V artwork(int tile, float u, float v) {
    poster::Sample p={saturate(u)*100.f,saturate(v)*200.f};
    if(tile==0) return poster::river(p);
    if(tile==1) return poster::sunset(p);
    if(tile<2 || tile>15) return V();
    static constexpr const char* titles[]={
        "JET","SEA","ORB","TEA","BOX","POP","KWH","FM",
        "RED","SUN","AIR","GEM","HOT","ICE"
    };
    const V orange(1,.107f,.002f), amber(1,.55f,.008f), pink(1,.002f,.17f);
    const V ice(.012f,.66f,1), green(.005f,1,.25f), purple(.18f,.006f,1);
    const V pearl(.62f,.84f,1), lime(.51f,1,.012f);
    // Primary, highlight and accent. Alternate warm/cool/pink storefronts.
    const V a=tile%3==2?orange:(tile%3==0?ice:pink);
    const V b=tile%3==2?amber:(tile%3==0?pearl:(tile==10?pearl:amber));
    const V c=tile==10?green:(tile==8?lime:(tile%3==2?pink:(tile%3==0?green:purple)));
    const V ink=a*.003f+V(.0005f,.0009f,.005f);
    if(!p.box(3,3,97,197)) return ink;
    if(!p.box(6,6,94,194)) return (p.x+p.y<155.f?a:c)*.76f;
    bool above=tile%4==3 || tile%4==0;
    float caption=above?22.f:136.f;
    if(p.text(titles[tile-2],tile==9?2:3,caption,42.f)) return a;
    float rule=above?76.f:120.f;
    if(p.box(11,rule,89,rule+4)) return p.x<38?c:b;
    if(p.box(11,above?11.f:184.f,89,above?15.f:188.f))
        return frac((p.x-11.f)/10.f)<.7f?b:ink;
    return poster::emblem(tile,{p.x-50.f,p.y-(above?137.f:64.f)},ink,a,b,c);
}
} // namespace cl
