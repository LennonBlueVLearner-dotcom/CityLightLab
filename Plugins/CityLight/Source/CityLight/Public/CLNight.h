#pragma once
#include "CLArcade.h"
#include "CLInterceptor.h"
#include "CLSpire.h"
#include "CLNightLife.h"

namespace cl {
// Tuned for a 16:9 sensor. Shared by the game and the reference renderer.
struct NightView { V eye;float yaw,pitch,fov; };
constexpr int NightViewCount=7;
inline NightView nightView(int id) {
    const NightView shots[]={
        {V(-2.63f,0,1.52f),0,1.f,91},
        {V(-1.14f,-.34f,1.11f),-2,-8.1f,89},
        {V(2.65f,-2.45f,1.05f),24,1,65},
        {V(5.29f,4.115f,1.25f),-23,1.7f,86},
        {V(.1f,.3f,2.15f),-.3f,16.7f,76},
        {V(6.55f,-4.9f,1.49f),-18,1.5f,74},
        {V(2.91f,1.26f,7.84f),-3,-5.4f,85}
    };
    static_assert(sizeof(shots)/sizeof(shots[0])==NightViewCount,"Night camera count");
    return shots[(id>=0&&id<NightViewCount)?id:0];
}

namespace night {
inline void paving(NeonKit& g) {
    const V grey(.057f,.065f,.089f),paint(.49f,.52f,.51f),steel(.19f,.24f,.29f),ink(.04f,.057f,.079f);
    auto mark=[&](float x,float y,float z,float l,float w,V rgb,float yaw=0) {
        g.box(V(x,y,z),V(l,w,.003f),Stone,rgb,Base,yaw);
        if(!g.s.overflow) g.s.blocks[g.s.count-1].roadPaint=true;
    };
    for(int i=0;i<25;i++) {
        float span=i<16?2.f:4.f;
        float x=i<16?-3.f+2*i:30.f+4*(i-16);
        for(int j=0;j<6;j++)
            g.box(V(x,(j-2.5f)*1.44f,-.08f),V(span,1.44f,.16f),Road,grey);
    }
    g.box(V(82,0,-.15f),V(36,28,.3f),Stone,grey);
    for(int i=-1;i<16;i++) {
        float x=i*4+2.f;
        if(i!=3 && i!=4 && i!=8) mark(x,0,.002f,1.57f,.063f,paint*.54f);
        for(int k=-1;k<=1;k+=2) {
            V c=k<0?V(.006f,1.68f,3.7f):V(3.11f,.025f,.38f);
            g.box(V(x,k*6.29f,.03f),V(4,3.66f,.24f),Marble,V(.25f,.31f,.36f));
            g.box(V(x,k*4.39f,.04f),V(4,.14f,.22f),Iron,steel);
            if(i<11) {
                mark(x,k*4.095f,.0021f,3.95f,.071f,i%4==0?paint:paint*.6f);
                mark(x,k*6.29f,.1516f,.022f,3.65f,ink);
                mark(x,k*6.82f,.1519f,3.994f,.019f,ink);
                g.emit(V(x-.33f,k*4.311f,.089f),V(3.26f,.021f,.033f),c*.63f);
                for(int j=0;j<3;j++) g.emit(V(x+1.56f+j*.12f,k*4.31f,.087f),V(.061f,.022f,.059f),c);
            }
        }
    }
    for(int k=-1;k<=1;k+=2) {
        for(int j=0;j<9;j++) {
            float x=4.34f+j*.313f;
            mark(x,k*3.79f,.002f,.228f,.057f,V(.82f,.37f,.011f),k*49.f);
        }
        mark(2.21f,k*4.232f,.002f,1.66f,.169f,ink);
        for(int j=0;j<16;j++) g.box(V(1.46f+j*.098f,k*4.232f,.005f),V(.039f,.169f,.01f),Iron,steel);
    }
    for(int j=-6;j<=6;j++) mark(15.64f,j*.603f,.003f,2.14f,.25f,paint*.67f);
    mark(13.68f,0,.004f,.16f,7.87f,paint);
    mark(17.91f,0,.004f,.092f,7.87f,paint*.45f);
    g.box(V(37,0,-.3f),V(140,35,.25f),Stone,ink);
}
inline void board(NeonKit& g,V p,float w,float h,int tile,float yaw,float pitch,V color,float roll=0) {
    addPanel(g.s,p,w,h,tile,color,yaw,pitch,roll);
    if(g.s.overflow) return;
    Block& face=g.s.blocks[g.s.count-1];
    V r=face.right,u=face.up,f=crossV(r,u);
    auto frame=[&](V pos,V sz,V albedo,int kind=Iron) {
        g.box(pos,sz,kind,albedo,kind==Glow?Ad:Base,yaw,-pitch,roll);
    };
    V metal(.132f,.144f,.215f);
    frame(p+f*.16f,V(.28f,w+.141f,h+.16f),metal);
    for(int i=-1;i<=1;i+=2) {
        V q=p+r*((w*.5f+.08f)*i);
        frame(q,V(.21f,.092f,h+.23f),metal*2.5f);
        frame(q-f*.111f+u*.21f,V(.021f,.046f,h*.81f),color*.57f,Glow);
        frame(p+u*(i*(h*.5f+.09f)),V(.14f,w+.23f,.117f),metal*2.f);
        if(p.x<32) {
            V start=p+u*(i*h*.374f)+f*.289f;
            g.beam(start,V(start.x+.24f,p.y<0?-9.f:9.f,start.z),.14f,.17f,Iron,metal);
            for(int j=0;j<3;j++)
                frame(q-f*.098f+u*(j*.123f-h*.468f),V(.061f,.12f,.06f),color*.84f,Glow);
        }
    }
}
inline void displays(NeonKit& g) {
    board(g,V(10.88f,-5.95f,5.936f),2.09f,5.42f,0,-26,4,V(.02f,5.7f,8.3f));
    board(g,V(13.73f,6.17f,6.36f),2.58f,5.96f,1,25,3,V(8.1f,.026f,1.96f));
    board(g,V(21.99f,-5.63f,6.22f),2.1f,5.32f,4,-17,2,V(5.9f,.055f,3.87f));
    board(g,V(26.56f,5.78f,6.41f),2.26f,5.62f,3,18,3,V(.035f,6.f,4.1f));
    board(g,V(17.32f,-7.39f,12.22f),3.8f,6.72f,2,-49,1,V(5.5f,.33f,.026f));
    board(g,V(19.4f,7.4f,12.69f),4.54f,7.89f,12,55,4,V(.11f,3.2f,5.6f));
    board(g,V(37.5f,-5.71f,4.47f),2.43f,4.7f,14,-12,0,V(5.6f,.6f,.01f));
    board(g,V(41.7f,5.7f,4.88f),3.28f,5.58f,10,12,0,V(5.f,.01f,.033f));
    board(g,V(49.3f,-6.f,11.6f),4.f,8.f,15,-12,0,V(.1f,.5f,3.6f));
    board(g,V(52.f,6.2f,14.9f),4.4f,10.f,0,15,0,V(.03f,2.9f,4.1f));
}
inline void utilities(NeonKit& g) {
    const V steel(.35f,.41f,.49f),dark(.086f,.12f,.155f),warm(7.3f,2.29f,.5f);
    for(int k=-1;k<=1;k+=2) {
        V c=k<0?V(.006f,2.88f,5.f):V(5.01f,.045f,.71f);
        for(int i=0;i<5;i++) {
            float x=(k<0?4.f:4.6f)+i*11.43f;
            if(i==1) x=k<0?12.04f:12.98f;
            float y=k*4.78f;
            g.box(V(x,y,.31f),V(.452f,.499f,.32f),Iron,dark);
            g.box(V(x,y,.86f),V(.218f,.268f,.96f),Iron,steel);
            g.box(V(x,y,3.038f),V(.128f,.154f,4.24f),Iron,dark);
            g.s.hull(V(x,y,2.63f),V(.128f,.154f,4.92f));
            g.beam(V(x,y,5.09f),V(x,k*3.52f,5.615f),.117f,.123f,Iron,steel);
            g.beam(V(x,y,4.61f),V(x,k*3.671f,5.55f),.046f,.057f,Iron,dark);
            g.box(V(x,k*3.37f,5.61f),V(.92f,.456f,.14f),Iron,steel);
            V lamp=(i+k+1)%3==0?warm:V(1.04f,3.33f,4.9f);
            g.emit(V(x,k*3.37f,5.533f),V(.841f,.379f,.039f),lamp,Streetlight);
            g.lamp(V(x,k*3.37f,5.42f),V(.39f,0,0),.237f,lamp*1.72f,17,Streetlight);
            g.emit(V(x-.07f,y,4.03f),V(.016f,.058f,1.84f),c*.65f);
            g.emit(V(x,y,1.12f),V(.235f,.29f,.054f),c);
            if(i<3) {
                g.box(V(x-.132f,y,1.85f),V(.217f,.318f,.451f),Iron,dark);
                for(int a=0;a<3;a++) g.emit(V(x-.245f,y,1.73f+.077f*a),V(.017f,.175f,.021f),a==0?warm:c);
                g.lamp(V(x-.17f,y,1.39f),V(0,0,.48f),.115f,c*.55f,5.f);
            }
        }
        for(int i=0;i<15;i++) {
            float x=(k>0?4.2f:5.8f)+2.35f*i,y=k*4.55f;
            if(i==4 || i==5) continue;
            g.box(V(x,y,.54f),V(.176f,.177f,.81f),Iron,steel);
            g.box(V(x,y,.243f),V(.247f,.241f,.18f),Iron,dark);
            g.emit(V(x,y,.851f),V(.184f,.184f,.069f),i%3?c*.51f:warm*.53f);
            g.s.blocks[g.s.count-3].fine=true;
            if(i%3==0) g.lamp(V(x,y,.851f),V(0,0,.09f),.1f,c*.48f,6);
        }
    }
    // Low-tension lines crossing between opposite maintenance decks.
    for(int j=0;j<5;j++) {
        auto knot=[&](float t) {
            return V(15.7f+3.3f*j+(j%2?2.2f:-3.3f)*t,(2*t-1)*9.34f,
                     12.9f+j*1.23f+1.5f*t-(6.5f+j%3*2.2f)*t*(1-t));
        };
        for(int i=0;i<12;i++) g.beam(knot(i/12.f),knot((i+1)/12.f),.037f,.035f,Iron,dark);
    }
}
inline void tram(NeonKit& g,float seconds,bool continuous) {
    const V tin(.48f,.54f,.54f),rail(.081f,.104f,.128f),gold(6.f,1.83f,.19f),cold(.009f,2.25f,4.33f);
    float x=34.5f;
    g.box(V(x,0,6.97f),V(3.72f,22,.75f),Iron,rail);
    g.s.hull(V(x,0,6.97f),V(3.72f,22,.75f));
    g.box(V(x-1.87f,0,7.31f),V(.18f,21,.19f),Iron,tin);
    g.emit(V(x-1.93f,0,6.68f),V(.093f,19,.053f),cold);
    g.emit(V(x-1.987f,0,7.338f),V(.039f,19,.044f),gold);
    for(int k=-1;k<=1;k+=2) {
        g.box(V(x,k*5.9f,3.3f),V(1.51f,.79f,6.6f),Stone,tin*.4f);
        g.s.hull(V(x,k*5.9f,3.3f),V(1.51f,.79f,6.6f));
        g.beam(V(x,k*5.89f,4.71f),V(x,k*3.46f,6.64f),.67f,.59f,Iron,rail);
        g.emit(V(x-1.f,k*2.28f,6.57f),V(.6f,3.04f,.068f),gold);
        g.lamp(V(x-1.f,k*2.28f,6.41f),V(0,1.51f,0),.29f,gold,17,Streetlight);
    }
    for(int i=-12;i<=12;i++) {
        g.beam(V(x-1.927f,.72f*i,6.721f),V(x-1.927f,.72f*i+.64f,7.246f),.095f,.074f,Iron,tin);
        g.box(V(x-1.935f,.72f*i,7.f),V(.11f,.054f,.561f),Iron,tin);
    }
    // Keep each visible carriage's block IDs when the row advances a whole
    // car length. Only the carriage beyond the viaduct ends is recycled.
    float travel=seconds*.582f+.5f;
    for(int j=-2;j<=2;j++) {
        int position=continuous?(j+2+int(floor(travel)))%5-2:j;
        float mid=7.09f*(position+frac(travel)-.5f)+.43f;
        g.box(V(x,mid,8.524f),V(2.82f,6.95f,2.241f),Iron,tin);
        g.box(V(x,mid,9.72f),V(2.37f,6.75f,.24f),Iron,rail);
        g.box(V(x-1.42f,mid,8.755f),V(.049f,6.89f,1.18f),Glass,rail);
        g.emit(V(x-1.48f,mid,7.921f),V(.05f,6.83f,.116f),cold);
        g.emit(V(x-1.46f,mid,9.468f),V(.046f,6.85f,.044f),gold);
        for(int i=-4;i<=4;i++) {
            float y=mid+.746f*i;
            g.emit(V(x-1.449f,y,8.769f),V(.035f,.652f,.747f),
                   (i%3?V(2.57f,1.39f,.58f):V(1.28f,1.53f,1.22f))*(.46f+.15f*((i+4)%4)));
            g.box(V(x-1.472f,y,8.471f),V(.071f,.2f+.011f*(i+4),i%2?.32f:.138f),Iron,rail);
            if(i%2) g.box(V(x-1.477f,y,8.694f),V(.085f,.146f,.162f),Stone,rail);
        }
    }
    g.lamp(V(x-1.973f,0,6.671f),V(0,6.9f,0),.1f,cold,18);
}
} // namespace night

inline void nightDistrict(Scene& s,float seconds=0,bool continuous=true) {
    NeonKit g{s};
    night::paving(g);
    night::displays(g);
    night::utilities(g);
    night::tram(g,seconds,continuous);
    for(int k=-1;k<=1;k+=2) s.hull(V(26,k*11.34f,7.97f),V(58,5.03f,15.94f));
    arcade(g);
    spires(g);
    nightLife(g);
    auto car=[&](float x,float y,float yaw,bool hero) {
        interceptor(g,V(x,y,0),yaw,hero);
        s.hull(V(x,y,.46f),V(4.21f,1.76f,.78f));
        s.hull(V(x-.05f,y,1.f),V(2.2f,1.45f,.43f));
    };
    car(9.91f,2.22f,2.75f,true);
    car(20.53f-1.09f*seconds,-2.19f,180.f,false);
    car(28.42f,2.51f,0,false);
    car(46.65f,-2.31f,180,false);
}
} // namespace cl
