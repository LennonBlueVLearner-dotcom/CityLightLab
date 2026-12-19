#pragma once
#include "CLNeonKit.h"

namespace cl {

// Four fixed poses in metres. X is the pedestrian's heading, Y is their
// right. A signed stride controls the planted foot and the opposite arm.
inline void nightLife(NeonKit& g)
{
    const V rubber(.029f,.031f,.049f), lining(.046f,.061f,.105f);
    const V buckle(.246f,.272f,.329f), hood(.075f,.092f,.146f);
    auto walk=[&](float x,float y,float yaw,float scale,float stride,
                  int grip,V coat,V trim,V canopy) {
        const float angle=.01745329252f*yaw, c=cosf(angle), s=sinf(angle);
        const V foot(x,y,.15f);
        auto point=[&](V p) {
            return foot+V(c*p.x-s*p.y,s*p.x+c*p.y,p.z)*scale;
        };
        auto piece=[&](V p,V size,V col,float pitch=0,float roll=0,
                       float turn=0,int kind=Stone) {
            g.box(point(p),size*scale,kind,col,kind==Glow?Neon:Base,yaw+turn,pitch,roll);
        };
        auto link=[&](V a,V b,float w,float h,V col,int kind=Stone) {
            g.beam(point(a),point(b),scale*w,scale*h,kind,col,kind==Glow?Neon:Base);
        };
        const float pace=abs(stride);
        const float hem=grip ? .46f:.638f;
        const float flare=.071f+.087f*pace;
        const V hand(.243f,.18f*grip,1.236f);
        for(int side=-1;side<=1;side+=2) {
            const float k=float(side), phase=stride*k;
            const float back=phase<0 ? -phase:0;
            const V ankle(.237f*phase,k*.113f,.087f+.039f*back);
            const V knee(.066f+.113f*phase,k*.102f,.479f+.033f*back);
            link(ankle,knee,.089f,.094f,lining);
            link(knee,V(-.013f,k*.086f,.907f),.119f,.118f,coat*.63f);
            piece(ankle+V(.041f,0,-.043f),V(.231f,.104f,.088f),rubber,-19*back,0,k*6);

            // Separate panels splay away from the waist, with a vent at the back.
            const V split(-flare-.067f+.033f*phase,k*.127f,hem+.022f*phase);
            link(V(-.01f,k*.072f,1.025f),V(-flare+.056f*phase,k*.137f,hem+.052f),
                 .17f,.215f,coat);
            link(V(-.091f,k*.068f,1.04f),split,.184f,.05f,coat*1.19f);

            piece(V(.054f,k*.107f,1.374f),V(.199f,.195f,.115f),coat*1.19f,-9,-k*16);
            const V shoulder(.057f,k*.188f,1.349f);
            const V elbow=(grip==side) ? V(.041f,k*.254f,1.087f)
                                        : V(.019f-.119f*phase,k*.222f,1.085f+.018f*pace);
            const V wrist=(grip==side) ? hand
                                        : V(.087f-.21f*phase,k*.231f,.858f+.045f*pace);
            link(shoulder,elbow,.121f,.123f,coat*.95f);
            link(elbow,wrist,.097f,.101f,coat*.83f);
            link(lerp(elbow,wrist,.757f),lerp(elbow,wrist,.88f),.103f,.108f,buckle,Iron);
            piece(wrist,V(.08f,.072f,.107f),rubber,side==grip?-13.f:12.f);
        }
        piece(V(.008f,0,1.081f),V(.195f,.258f,.218f),coat,-9);
        piece(V(.041f,0,1.246f),V(.219f,.328f,.264f),coat,-10);
        piece(V(0,0,1.014f),V(.231f,.292f,.052f),lining,-6);
        piece(V(.051f,0,1.449f),V(.251f,.258f,.087f),coat*1.28f,-16);

        // Faceted hood, recessed face and a narrow illuminated earpiece.
        piece(V(.093f,0,1.556f),V(.166f,.154f,.203f),rubber,-11);
        piece(V(.131f,0,1.632f),V(.144f,.181f,.078f),hood,-22);
        piece(V(.032f,0,1.558f),V(.118f,.188f,.18f),hood,4);
        piece(V(.07f,0,1.649f),V(.157f,.158f,.083f),hood,9);
        piece(V(.047f,0,1.555f),V(.042f,.196f,.017f),trim*.56f,-8,0,0,Glow);
        piece(V(-.093f,-.013f,1.248f),V(.097f,.217f,.243f),lining,-11,0,-3,Iron);
        link(V(-.135f,-.096f,1.329f),V(-.156f,.065f,1.199f),.014f,.014f,trim*.32f,Glow);
        link(V(-flare-.094f,-.178f,hem-.022f*stride),
             V(-flare-.094f,.178f,hem+.022f*stride),.014f,.018f,trim*.43f,Glow);

        if(!grip) return;
        const V crown(.095f,.156f*grip,2.029f);
        link(hand+V(.026f,0,-.101f),crown,.021f,.021f,buckle,Iron);
        piece(hand+V(.014f,0,-.061f),V(.038f,.038f,.171f),rubber,-10);
        piece(crown,V(.142f,.142f,.045f),lining,0,0,17,Iron);
        piece(crown+V(0,0,.035f),V(.044f,.044f,.055f),trim*.67f,0,0,17,Glow);
        // Nine sectors with two sloping courses each. The rim joins the
        // actual outer corners of the prisms. The ribs sit below the fabric.
        constexpr int panels=9;
        const float step=6.28318530718f/panels;
        auto radial=[&](float a,float radius,float drop) {
            const float u=radius*cosf(a), v=radius*sinf(a);
            return crown+V(u,v,-drop-.078f*u+.052f*grip*v);
        };
        for(int j=0;j<panels;++j) {
            const float a=step*j+.147f;
            const V mid=radial(a,.321f,.069f), tip=radial(a,.559f,.226f);
            const V r0=radial(a-step*.5f,.595f,.226f), r1=radial(a+step*.5f,.595f,.226f);
            const V dye=canopy*(j%2 ? .753f:1.09f);
            link(crown,mid,.239f,.024f,dye*1.14f);
            link(mid,tip,.409f,.026f,dye);
            link(r0,r1,.021f,.021f,trim,Glow);
            link(crown+V(0,0,-.29f),mid+V(0,0,-.021f),.012f,.012f,buckle,Iron);
        }
        g.lamp(point(crown+V(-.367f,0,-.268f)),V(-s,c,0)*(.27f*scale),
               .063f,trim*.37f,1.89f);
    };
    walk(12.48f, 5.686f, 4.f,1.021f,-.91f,-1,V(.096f,.108f,.213f),V(.038f,1.76f,2.29f),V(.111f,.215f,.383f));
    walk(19.68f,-5.88f, 10.f,1.063f,.77f,1,V(.136f,.087f,.149f),V(2.44f,.357f,.054f),V(.414f,.073f,.103f));
    walk(11.32f,-5.922f,-58.f,.962f,.27f,0,V(.087f,.159f,.167f),V(.051f,1.09f,.924f),V());
    walk(23.21f, 5.731f,172.f,1.034f,-.82f,0,V(.184f,.095f,.089f),V(1.31f,.102f,.22f),V());
}

} // namespace cl
