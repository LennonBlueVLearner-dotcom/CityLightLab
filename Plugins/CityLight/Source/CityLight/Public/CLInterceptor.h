#pragma once
#include "CLNeonKit.h"

namespace cl {

// Low, mid-engined electric coupe. Local X is forward. The two detail levels
// share the silhouette, wheelbase and light locations. Sizes are in metres.
inline void interceptor(NeonKit& g,V origin,float yaw,bool hero) {
    const float rad=.01745329252f,sy=sinf(rad*yaw),cy=cosf(rad*yaw);
    auto rotate=[&](V t) { return V(t.x*cy-t.y*sy,t.x*sy+t.y*cy,t.z); };
    auto pt=[&](V t) { return origin+rotate(t); };
    auto b=[&](float x,float y,float z,float l,float w,float h,V color,
               int kind=Iron,float turn=0,float pitch=0,float roll=0) {
        g.box(pt(V(x,y,z)),V(l,w,h),kind,color,Car,yaw+turn,pitch,roll);
    };
    auto e=[&](float x,float y,float z,float l,float w,float h,V color,
               float turn=0,float pitch=0,float roll=0) {
        g.emit(pt(V(x,y,z)),V(l,w,h),color,Car,yaw+turn,pitch,roll);
    };
    auto strut=[&](V a,V z,float w,float h,V color,int kind=Iron) {
        g.beam(pt(a),pt(z),w,h,kind,color,Car);
    };
    const V pearl(.81f,.865f,.94f), alloy(.43f,.49f,.59f), shadow(.175f,.204f,.247f);
    const V piano(.028f,.036f,.059f), rubber(.014f,.017f,.024f), carbon(.055f,.066f,.087f);
    const V glass(.146f,.303f,.487f), chrome(.92f,.955f,1.f), amber(1.f,.245f,.028f);
    const V tail(12.f,.053f,.008f), brake(12.f,.39f,.024f), ice(6.5f,8.4f,10.f);

    // Longitudinal keel, rising rear deck, descending hood and split valances.
    b(-.01f,0,.441f,4.20f,1.57f,.44f,alloy);
    b(0,0,.211f,4.315f,1.51f,.159f,carbon);
    b(-1.596f,0,.679f,1.225f,1.794f,.244f,pearl,Iron,0,3);
    b(-.061f,0,.689f,2.16f,1.687f,.246f,pearl,Iron,0,-2.3f);
    b(1.518f,0,.607f,1.38f,1.57f,.182f,pearl,Iron,0,-9);
    b(2.132f,0,.345f,.238f,1.722f,.266f,pearl);
    b(2.187f,0,.169f,.217f,1.864f,.075f,piano);
    b(2.261f,0,.315f,.045f,.947f,.167f,piano);
    b(2.263f,0,.471f,.038f,1.606f,.073f,chrome,Iron,0,-14);
    e(2.292f,0,.462f,.021f,1.276f,.023f,V(.29f,1.44f,2.61f));
    b(2.291f,0,.292f,.022f,.361f,.096f,pearl,Stone);
    b(-2.141f,0,.437f,.191f,1.783f,.362f,pearl);
    b(-2.211f,0,.679f,.073f,1.845f,.201f,piano);
    b(-2.174f,0,.235f,.181f,1.843f,.153f,carbon);
    e(-2.274f,0,.712f,.034f,1.828f,.051f,tail);
    b(-2.241f,0,.766f,.052f,1.816f,.048f,chrome,Iron,0,8);
    b(-2.251f,0,.566f,.039f,1.676f,.039f,pearl,Iron,0,-12);
    e(-2.234f,0,1.067f,.02f,.815f,.025f,tail*.8f);

    // Sloped canopy and dark panoramic roof. The rear glass is set deeper
    // than the flying buttresses, leaving a strip for the engine louvers.
    b(-.107f,0,.925f,1.452f,1.302f,.414f,glass,Glass);
    b(-.107f,0,1.154f,1.059f,1.288f,.114f,piano,Glass);
    b(-1.088f,0,.843f,1.013f,1.389f,.284f,glass*.76f,Glass,0,21.7f);
    b(.813f,0,.844f,.903f,1.378f,.265f,glass*.76f,Glass,0,-25.4f);
    b(-1.083f,0,1.005f,1.175f,1.33f,.074f,glass,Glass,0,21.7f);
    b(.815f,0,1.003f,1.096f,1.338f,.072f,glass,Glass,0,-25.4f);
    b(.396f,0,1.238f,.076f,1.302f,.045f,alloy,Iron,0,-22);
    b(1.233f,0,.854f,.041f,1.286f,.026f,carbon,Iron,0,-25.4f);
    b(-.105f,0,1.225f,1.012f,1.244f,.068f,pearl);
    b(-.096f,0,1.259f,.89f,1.084f,.018f,glass,Glass);
    b(-2.089f,0,1.029f,.239f,1.911f,.054f,piano,Iron,0,-8);

    for(int side=-1;side<=1;side+=2) {
        float k=float(side);
        // Side sill, trapezoidal glazing and roof rails.
        b(-.016f,.863f*k,.484f,1.996f,.173f,.535f,pearl,Iron,0,0,4*k);
        b(-.022f,.915f*k,.195f,2.058f,.176f,.125f,carbon);
        b(-.1f,.705f*k,.981f,1.319f,.094f,.517f,glass,Glass,0,0,22*k);
        b(-.08f,.79f*k,.772f,2.417f,.137f,.087f,piano,Iron,0,-1.6f);
        b(-.08f,.854f*k,.779f,2.406f,.069f,.044f,chrome,Iron,0,-1.6f);
        strut(V(-1.706f,k*.798f,.807f),V(-.571f,k*.621f,1.23f),.124f,.105f,pearl);
        strut(V(.365f,k*.632f,1.222f),V(1.348f,k*.787f,.761f),.086f,.073f,pearl);
        b(-.098f,.618f*k,1.226f,1.02f,.071f,.062f,alloy);
        b(-1.95f,.857f*k,.482f,.474f,.235f,.52f,pearl,Iron,4*k,2);
        b(1.956f,.855f*k,.436f,.432f,.203f,.408f,pearl,Iron,-9*k,-10);
        b(-2.026f,.606f*k,.894f,.058f,.056f,.253f,alloy,Iron,0,-26);
        e(-2.151f,.969f*k,.708f,.298f,.042f,.055f,tail,20*k);
        e(2.222f,.679f*k,.556f,.095f,.506f,.071f,ice,-2*k,-8,5*k);
        e(2.116f,.934f*k,.579f,.258f,.041f,.039f,ice*.68f,-18*k,-9);
        b(2.166f,.699f*k,.54f,.101f,.526f,.135f,piano,Iron,0,-10,5*k);
        b(2.264f,.675f*k,.337f,.035f,.304f,.189f,piano,Iron,0,0,14*k);
        e(2.289f,.798f*k,.347f,.017f,.043f,.174f,ice*.76f,0,0,14*k);
        strut(V(.689f,.727f*k,.857f),V(.637f,.987f*k,.948f),.04f,.035f,carbon);
        b(.628f,1.005f*k,.959f,.151f,.162f,.076f,pearl,Iron,-13*k);
        e(-2.282f,.546f*k,.611f,.023f,.468f,.03f,tail*.83f);

        // Four analytic lights, independent of the number of decorative LEDs.
        g.lamp(pt(V(-2.324f,.674f*k,.668f)),rotate(V(0,.193f,0)),.108f,
               V(6.4f,.066f,.012f),8.6f,Car);
        g.lamp(pt(V(2.33f,.711f*k,.536f)),V(),.12f,ice*1.24f,18.f,Car,
               rotate(V(.98f,.043f*k,-.191f)));

        for(int axle=-1;axle<=1;axle+=2) {
            float x=axle<0?-1.427f:1.433f;
            // The union of N inscribed rectangles forms a regular 2N-gon.
            // Each tire has a horizontal contact facet with no ground penetration.
            auto disc=[&](float r,float y,float w,int n,V color,int kind) {
                float da=180.f/float(n),a=da*.5f*rad;
                for(int j=0;j<n;j++)
                    b(x,k*y,.371f,2*r*cosf(a),w+j*.00011f,2*r*sinf(a),color,
                      kind,0,j*da);
            };
            const int count=hero?8:4;
            disc(.371f/cosf(90.f*rad/count),.892f,.254f,count,rubber,Stone);
            b(x,k*.859f,.717f,.87f,.26f,.145f,pearl,Iron,0,-3.f*axle);
            if(!hero) {
                disc(.244f,1.018f,.022f,2,alloy,Iron);
                continue;
            }
            disc(.295f,1.019f,.011f,7,chrome,Iron);
            disc(.267f,1.025f,.009f,6,piano,Iron);
            b(x-.152f*axle,1.031f*k,.371f,.073f,.007f,.283f,amber,Stone);
            for(int j=0;j<5;j++) {
                float a=rad*(18.f+j*72.f);
                V hub(x+.035f*cosf(a),1.035f*k,.371f+.035f*sinf(a));
                V tip(x+.266f*cosf(a+.22f),1.035f*k,.371f+.266f*sinf(a+.22f));
                strut(hub,tip,.01f,.042f,alloy);
                V toe(x+.263f*cosf(a-.17f),1.036f*k,.371f+.263f*sinf(a-.17f));
                strut(lerp(hub,tip,.52f),toe,.009f,.018f,chrome);
            }
            b(x,1.039f*k,.371f,.112f,.016f,.112f,chrome,Iron,0,45);
            b(x,1.047f*k,.371f,.074f,.01f,.074f,carbon);
            e(x,1.053f*k,.371f,.041f,.006f,.041f,V(.026f,.471f,.79f),0,37);
            // Faceted bolt-on wheel flares. Paint wraps over the wheel crown.
            for(int j=0;j<8;j++) {
                float a=rad*(11.25f+j*22.5f);
                b(x+.41f*cosf(a),.962f*k,.371f+.41f*sinf(a),
                  .172f,.139f,.059f,pearl,Iron,0,90.f+a/rad);
            }
        }
        if(!hero) {
            b(-2.262f,.633f*k,.44f,.057f,.429f,.17f,piano);
            strut(V(-2.284f,.865f*k,.697f),V(-2.284f,.774f*k,.614f),.035f,.049f,brake,Glow);
            continue;
        }

        // Duct under the rear quarter, belt-line blade and running lights.
        b(-.65f,.955f*k,.491f,.363f,.029f,.297f,piano,Iron,0,12,5*k);
        for(int j=0;j<3;j++)
            b(-.71f+.093f*j,.975f*k,.486f,.029f,.024f,.273f,shadow,Iron,0,13);
        strut(V(-.921f,.984f*k,.29f),V(-.341f,.967f*k,.593f),.047f,.048f,alloy);
        strut(V(-.947f,.951f*k,.728f),V(.958f,.951f*k,.637f),.051f,.052f,piano);
        b(-.403f,.979f*k,.664f,.17f,.02f,.016f,chrome);
        b(-.04f,.989f*k,.172f,1.881f,.066f,.046f,shadow);
        e(.138f,1.024f*k,.171f,.82f,.008f,.011f,V(.016f,.658f,1.12f));
        b(.566f,.994f*k,.959f,.032f,.121f,.047f,glass,Glass,-13*k);
        b(-.394f,.752f*k,.981f,.056f,.036f,.48f,piano,Iron,0,0,22*k);
        b(-1.667f,.638f*k,.827f,.652f,.126f,.048f,alloy,Iron,0,6);
        b(1.567f,.601f*k,.706f,1.113f,.065f,.045f,alloy,Iron,0,-9);
        b(1.507f,.422f*k,.713f,.411f,.183f,.024f,piano,Iron,0,-9);
        b(.848f,.953f*k,.46f,.012f,.027f,.375f,piano,Iron,0,-7,4*k);
        b(-.419f,.956f*k,.458f,.014f,.028f,.37f,carbon,Iron,0,8,4*k);
        strut(V(-.342f,.967f*k,.382f),V(.746f,.959f*k,.33f),.019f,.034f,alloy);
        strut(V(-.311f,.965f*k,.572f),V(.799f,.96f*k,.496f),.014f,.015f,chrome);
        strut(V(-1.697f,.88f*k,.775f),V(-.935f,.878f*k,.856f),.059f,.043f,chrome);
        b(-.11f,.659f*k,1.205f,1.087f,.041f,.021f,chrome);
        b(.421f,.759f*k,.986f,.035f,.018f,.433f,shadow,Iron,0,0,22*k);
        e(.663f,1.088f*k,.965f,.068f,.018f,.015f,amber);

        // Rear LED signature, black cooling channels, wing fences.
        b(-2.203f,.894f*k,.675f,.242f,.079f,.211f,piano,Iron,31*k);
        strut(V(-2.296f,.898f*k,.723f),V(-2.296f,.763f*k,.606f),.032f,.041f,brake,Glow);
        e(-2.296f,.679f*k,.717f,.019f,.394f,.018f,brake);
        for(int j=0;j<5;j++)
            e(-2.289f,(.463f+j*.069f)*k,.657f,.018f,.027f,.041f,
              j==4?brake:tail*.55f,0,0,25*k);
        b(-2.247f,.621f*k,.445f,.03f,.478f,.215f,piano);
        for(int j=0;j<4;j++)
            b(-2.264f,.623f*k,.372f+.047f*j,.044f,.455f,.019f,alloy,Iron,0,-15);
        b(-2.271f,.342f*k,.435f,.033f,.073f,.226f,chrome,Iron,0,0,14*k);
        b(-2.277f,.614f*k,.325f,.035f,.474f,.028f,pearl);
        b(-2.238f,.905f*k,.54f,.057f,.179f,.041f,chrome,Iron,0,0,19*k);
        e(-2.244f,.944f*k,.353f,.026f,.031f,.093f,tail*.42f,0,0,-14*k);
        b(-2.246f,.904f*k,.444f,.07f,.093f,.254f,pearl,Iron,0,0,-14*k);
        b(-2.254f,.698f*k,.276f,.077f,.273f,.089f,chrome);
        b(-2.294f,.698f*k,.276f,.016f,.242f,.065f,rubber,Stone);
        b(-2.087f,.949f*k,1.039f,.291f,.034f,.115f,carbon,Iron,0,-8);
        b(-2.134f,.971f*k,1.038f,.141f,.017f,.027f,amber,Stone,0,-8);
        strut(V(-2.107f,.674f*k,.801f),V(-2.024f,.616f*k,.999f),.04f,.034f,piano);
    }
    if(!hero) {
        e(-2.278f,0,.436f,.024f,.394f,.114f,V(.14f,.186f,.238f));
        b(-2.297f,0,.444f,.017f,.272f,.055f,piano);
        return;
    }
    // Louvered engine cover, airfoil trailing edge and tall underfloor diffuser.
    for(int j=0;j<5;j++)
        b(-1.741f+.121f*j,0,.807f+.049f*j,.063f,1.107f,.026f,carbon,Iron,0,9);
    b(-2.198f,0,1.074f,.038f,1.868f,.024f,alloy,Iron,0,-8);
    b(-2.284f,0,.334f,.028f,.596f,.024f,alloy);
    b(-2.13f,0,.209f,.298f,1.044f,.137f,piano,Iron,0,-8);
    for(int j=-4;j<=4;j++)
        b(-2.119f,.12f*j,.172f,.339f,.023f,.133f,shadow,Iron,0,-8);
    // Inset rear plate with a custom geometric X-07 identifier.
    b(-2.249f,0,.437f,.057f,.507f,.18f,piano);
    e(-2.281f,0,.437f,.017f,.471f,.133f,V(.319f,.384f,.449f));
    auto glyph=[&](float y,float z,float w,float h,float tilt=0.f) {
        b(-2.296f,y,z,.013f,w,h,rubber,Stone,0,0,tilt);
    };
    glyph(-.149f,.438f,.021f,.109f,36);
    glyph(-.149f,.438f,.021f,.109f,-36);
    glyph(-.071f,.438f,.045f,.018f);
    glyph(-.008f,.438f,.019f,.092f);
    glyph(.061f,.438f,.019f,.092f);
    glyph(.027f,.477f,.082f,.017f);
    glyph(.027f,.399f,.082f,.017f);
    glyph(.147f,.477f,.096f,.017f);
    glyph(.167f,.432f,.021f,.095f,-27);
    e(-2.295f,-.213f,.438f,.013f,.024f,.114f,V(.018f,.636f,1.28f));
    e(-2.258f,0,.636f,.024f,.056f,.056f,V(.227f,.282f,.37f),0,0,45);
}
} // namespace cl
