#pragma once
#include "CLCore.h"

// All coordinates are in metres, X along the road, Z up. Box dimensions are
// full sizes. Only selected emitters get light proxies. Order and counts stay
// stable as the near car moves, including when it passes behind the camera.
namespace cl {

template<class Sink>
void Street(Sink& s, float carX, float time, bool panels=false)
{
    (void)time;
    const V asphalt(.065f,.075f,.085f), tile(.47f,.52f,.55f), blue(.04f,.08f,.14f);
    const V pane(.042f,.084f,.115f), carbon(.045f,.055f,.072f), basalt(.12f,.145f,.18f);
    const V alloy(.35f,.41f,.47f), nickel(.54f,.57f,.58f), paint(.65f,.67f,.63f);
    const V cyan(.015f,3.8f,7.f), pink(7.f,.025f,1.1f), orange(7.f,1.6f,.09f);
    const V white(4.2f,5.7f,7.5f), sodium(9.f,4.65f,1.65f), ruby(8.f,.022f,.032f);
    auto solid = [&](V p, V d, int m, V c) { s.Box(p,d,m,c,Base); };
    auto marking = [&](V p,V d,V c) {
        solid(p,d,Stone,c);
        if(!s.overflow) s.blocks[s.count-1].roadPaint=true;
    };
    auto emit = [&](V p, V d, V c, int g) { s.Box(p,d,Glow,c,g); };
    auto light = [&](V p, V a, float r, V c, float reach, int g) {
        s.Lamp(p,a,r,c,reach,V(),g);
    };

    // Sectioned road, curb and polished pavement. Keep the outer paint stripe
    // thin so it doesn't cover the near-field reflections.
    for (int i=-1; i<16; ++i) {
        const float x=4.f*i+2.f;
        // Denser receivers near street level reduce the area lost to a missed glint.
        const int cuts=i<6?2:1;
        // Keep transverse columns aligned at the 24 m LOD transition in V2.
        const int columns=panels?6:3*cuts;
        const float width=8.5f/columns;
        for (int j=0; j<columns; ++j) for(int q=0;q<cuts;q++)
            solid(V(x-2.f+(q+.5f)*(4.f/cuts),width*(j+.5f)-4.25f,-.085f),
                  V(4.f/cuts,width,.17f),Road,asphalt);
        if (i!=7) marking(V(x+.44f,0,.002f),V(1.85f,.125f,.004f),paint);
        for (int side=-1; side<=1; side+=2) {
            const float k=float(side);
            marking(V(x,k*3.91f,.002f),V(4,.076f,.004f),paint*.72f);
            solid(V(x,k*6.125f,.025f),V(4,3.35f,.25f),Marble,tile*(i%2 ? .94f:1.f));
            solid(V(x,k*4.35f,.03f),V(4,.2f,.27f),Iron,alloy);
            if (i<7) {
                marking(V(x,k*6.125f,.151f),V(.017f,3.33f,.004f),basalt);
                marking(V(x,k*5.99f,.151f),V(3.98f,.02f,.004f),basalt);
                emit(V(x-.55f,k*4.244f,.09f),V(1.15f,.015f,.039f),
                     (side<0 ? cyan:pink)*.55f,Neon);
            }
        }
    }
    marking(V(83,0,-.11f),V(38,17,.22f),asphalt);
    for (int j=-5; j<=5; ++j)
        marking(V(30,j*.715f,.004f),V(2.15f,.345f,.008f),paint);

    for (int side=-1; side<=1; side+=2) {
        const float k=float(side);
        const V accent=side<0 ? cyan:pink;
        // Recessed storefront glazing, stone base, metal mullions and fascia.
        for (int i=0; i<16; ++i) {
            const float x=2.f+4*i;
            const bool cafe=(i+(side<0 ? 1:0))%4==1;
            const V strip=cafe ? orange:accent;
            solid(V(x,k*9.8f,2.94f),V(4,4,5.88f),Stone,blue);
            solid(V(x,k*7.716f,1.69f),V(3.95f,.17f,2.62f),Glass,pane);
            solid(V(x,k*7.642f,.265f),V(4,.34f,.24f),Marble,tile*.58f);
            solid(V(x-1.9f,k*7.62f,1.67f),V(.19f,.41f,3.1f),Iron,basalt);
            solid(V(x+.39f,k*7.604f,1.7f),V(.053f,.068f,2.67f),Iron,alloy);
            solid(V(x,k*7.21f,3.15f),V(4,1.52f,.3f),Iron,basalt);
            solid(V(x,k*7.739f,4.55f),V(3.85f,.14f,2.21f),Glass,blue);
            emit(V(x,k*6.425f,3.12f),V(3.92f,.055f,.067f),strip*.83f,Neon);
            emit(V(x,k*6.69f,2.98f),V(3.47f,.18f,.043f),cafe ? sodium:white*.43f,Neon);
            if (i<11)
                light(V(x,k*6.41f,2.96f),V(1.64f,0,0),.17f,strip*.9f,12,Neon);
            if (i<8) {
                emit(V(x-1.777f,k*7.459f,1.76f),V(.07f,.054f,2.26f),strip,Neon);
                emit(V(x+.97f,k*7.604f,2.62f),V(1.01f,.045f,.046f),strip*.56f,Neon);
                solid(V(x,k*7.59f,2.486f),V(3.79f,.097f,.049f),Iron,alloy);
                const bool bladeBay=(side<0 ? i==3:i==4);
                solid(V(bladeBay ? x+1.17f:x,k*7.52f,4.428f),
                      V(bladeBay ? 1.63f:3.97f,.367f,.15f),Iron,basalt);
                solid(V(x-1.26f,k*7.587f,1.708f),V(.074f,.12f,2.64f),Iron,basalt);
                for (int j=-1; j<=1; j+=2)
                    solid(V(x+.39f+j*.14f,k*7.569f,1.235f),V(.035f,.144f,.467f),Iron,nickel);
                if (!cafe) {
                    emit(V(x-.444f,k*7.604f,.507f),V(1.47f,.035f,.024f),strip*.39f,Neon);
                    for (int j=0; j<4; ++j)
                        emit(V(x+1.204f,k*7.599f,1.65f-.077f*j),V(.56f-.08f*j,.041f,.027f),
                             j==0 ? strip:white*.21f,Ad);
                }
                for (int j=0; j<4; ++j)
                    solid(V(bladeBay ? x+.5f+j*.45f:x-1.5f+j,k*7.59f,5.29f),V(.075f,.19f,1.72f),Iron,alloy);
                if (cafe) {
                    for (int j=0; j<6; ++j)
                        emit(V(x-1.45f+j*.54f,k*7.566f,2.38f),V(.22f,.106f,.32f),sodium*.54f,Ad);
                    light(V(x,k*7.49f,2.38f),V(1.37f,0,0),.19f,sodium*.62f,9,Ad);
                }
            }
        }

        // Slightly staggered pairs of cantilevered streetlights.
        for (int i=0; i<5; ++i) {
            const float x=(i==0 && side>0) ? 7.28f:(side<0 ? 7.27f:8.54f)+12.55f*i;
            const float y=k*4.7f;
            solid(V(x,y,.22f),V(.52f,.47f,.14f),Iron,basalt);
            solid(V(x,y,.73f),V(.295f,.28f,.92f),Iron,alloy);
            solid(V(x,y,3.165f),V(.124f,.134f,4.04f),Iron,basalt);
            solid(V(x,k*3.96f,5.16f),V(.178f,1.73f,.15f),Iron,alloy);
            solid(V(x,k*3.15f,5.078f),V(.72f,.47f,.155f),Iron,carbon);
            emit(V(x,k*3.15f,4.99f),V(.68f,.443f,.08f),sodium,Streetlight);
            emit(V(x-.146f,y,1.024f),V(.03f,.2f,.047f),sodium*.7f,Streetlight);
            emit(V(x-.068f,y,4.39f),V(.018f,.058f,1.17f),sodium*.38f,Streetlight);
            light(V(x,k*3.15f,4.95f),V(.276f,0,0),.29f,sodium*1.6f,19,Streetlight);
        }

        // Rail sections with small, deliberately non-emitting chrome surfaces.
        for (int i=0; i<3; ++i) {
            const float x=(side<0 ? 9.5f:10.6f)+12.55f*i, y=k*4.66f;
            for (int j=-1; j<=1; ++j) {
                solid(V(x+1.32f*j,y,.212f),V(.28f,.27f,.145f),Iron,basalt);
                solid(V(x+1.32f*j,y,.63f),V(.134f,.154f,.86f),Iron,nickel);
                if(panels && !s.overflow) s.blocks[s.count-1].fine=true;
                emit(V(x+1.32f*j,y,.911f),V(.146f,.164f,.04f),accent*.76f,Neon);
            }
            solid(V(x,y,1.063f),V(2.81f,.127f,.076f),Iron,nickel);
            if(panels && !s.overflow) s.blocks[s.count-1].fine=true;
            solid(V(x,y,.634f),V(2.73f,.067f,.044f),Iron,alloy);
            if(panels && !s.overflow) s.blocks[s.count-1].fine=true;
            light(V(x,y,.911f),V(1.32f,0,0),.071f,accent*.3f,4,Neon);
        }
    }

    // Two perpendicular projecting signs. Local strokes face the camera.
    int panelIndex=0;
    auto sign = [&](float x, float y, float z, float w, float h, V c) {
        solid(V(x+.167f,y,z),V(.324f,w,h),Iron,basalt);
        if(panels) {
            s.Box(V(x-.067f,y,z),V(.035f,w,h),Glow,V(6,6,6),Ad);
            if (!s.overflow) s.blocks[s.count-1].tile=panelIndex;
            light(V(x-.11f,y,z),V(0,0,h*.463f),.568f,c*1.89f,24,Ad);
            if(!s.overflow) {
                Light& board=s.lights[s.n-1];
                board.emitter=s.count-1;
                board.tile=panelIndex++;
                board.width=w; board.height=h;
            }
            return;
        }
        solid(V(x-.007f,y,z),V(.055f,w-.095f,h-.095f),Stone,blue*.29f);
        for (int a=-1; a<=1; a+=2) {
            emit(V(x-.043f,y+a*(w*.5f-.092f),z),V(.028f,.032f,h-.15f),c*.62f,Ad);
            emit(V(x-.044f,y,z+a*(h*.5f-.092f)),V(.029f,w-.15f,.032f),c*.62f,Ad);
        }
        light(V(x-.11f,y,z),V(0,0,h*.463f),.568f,c*1.89f,24,Ad);
    };
    {
        const float x=13.55f, y=-6.705f;
        sign(x,y,5.41f,2.22f,4.17f,cyan);
        if(!panels) {
        // Custom rectilinear Xing Chuan wordmark.
        auto stroke = [&](float u,float z,float w,float h) {
            emit(V(x-.057f,y+u,z),V(.031f,w,h),cyan,Ad);
        };
        for (int j=0; j<3; ++j) stroke(0,7.047f-.252f*j,1.19f,.111f);
        for (int a=-1; a<=1; a+=2) stroke(a*.541f,6.795f,.108f,.4f);
        stroke(0,6.024f,.115f,.77f);
        stroke(.023f,6.254f,1.24f,.11f);
        stroke(-.452f,6.316f,.113f,.24f);
        stroke(-.567f,6.177f,.148f,.132f);
        stroke(-.669f,6.073f,.132f,.14f);
        stroke(0,5.988f,1.094f,.11f);
        stroke(0,5.706f,1.46f,.118f);
        stroke(-.49f,4.799f,.148f,1.01f);
        stroke(-.552f,4.209f,.151f,.209f);
        stroke(-.653f,4.044f,.15f,.159f);
        stroke(.014f,4.68f,.135f,1.14f);
        stroke(.551f,4.636f,.149f,1.424f);
        for (int j=-2; j<=2; ++j)
            emit(V(x-.056f,y+j*.291f,3.661f),V(.034f,.182f,.041f),white*.72f,Ad);
        }
    }
    {
        const float x=17.42f, y=6.57f;
        sign(x,y,6.08f,2.57f,5.51f,pink);
        if(!panels) {
        auto bar = [&](float u,float z,float w,float h,V c) {
            emit(V(x-.057f,y+u,z),V(.032f,w,h),c,Ad);
        };
        // Opposite building: striped setting sun and two-digit district mark.
        const float chords[]={.64f,1.037f,1.324f,1.525f,1.674f,1.785f,1.865f,1.908f,1.92f};
        for (int j=-8; j<=8; ++j) {
            const float f=float(j+8)/16.f;
            bar(0,7.232f+j*.113f,chords[8-(j>0 ? j:-j)],.052f+.057f*f,
                pink*(1.f-f*f)+orange*(f*f));
        }
        bar(0,5.995f,1.904f,.037f,pink);
        bar(0,4.123f,1.904f,.037f,pink);
        for (int j=-1; j<=1; j+=2) {
            bar(-.484f+j*.342f,5.057f,.145f,1.178f,pink);
            bar(-.484f,5.057f+j*.525f,.547f,.128f,pink);
        }
        bar(.49f,5.582f,.818f,.129f,pink);
        bar(.826f,5.273f,.145f,.507f,pink);
        for (int j=0; j<6; ++j)
            bar(.765f-j*.084f,4.969f-j*.09f,.181f,.118f,pink);
        for (int j=0; j<10; ++j)
            bar(-.82f+j*.18f,3.876f,.129f,.085f,j<3 ? orange:pink*.51f);
        }
    }
    for (int i=0; i<6; ++i) {
        const float x=24.2f+5.84f*i, y=(i%2 ? 6.77f:-6.77f);
        const V c=i%3==0 ? orange:(i%3==1 ? cyan:pink);
        sign(x,y,5.403f,2.05f,4.13f,c);
        if(panels) continue;
        for (int j=0; j<3; ++j) {
            const float z=4.26f+j*1.144f;
            emit(V(x-.056f,y,z),V(.03f,1.14f,.715f),c,Ad);
            emit(V(x-.079f,y,z),V(.029f,.77f,.399f),blue*.16f,Ad);
        }
    }

    // Upper storeys. Window lights are geometry only, never one light per pane.
    unsigned int seed=37;
    auto toss = [&]() {
        seed=1664525u*seed+1013904223u;
        return int(seed>>24);
    };
    auto window = [&]() {
        const int t=toss();
        return (t<64 ? sodium:(t<146 ? white:cyan))*(.017f+.00049f*toss());
    };
    auto tower = [&](float x,float y,float base,float top,float dx,float dy,int rows,int style) {
        const float w=dy*.5f, h=top-base, pitch=h/(rows+1);
        const float k=y<0 ? -1.f:1.f, nearY=y-k*w;
        const V c=style%3==0 ? cyan:(style%3==1 ? pink:orange);
        solid(V(x+dx*.5f,y,base+h*.5f),V(dx,dy,h),Stone,style%2 ? blue:basalt*.49f);
        solid(V(x+dx*.5f,y,top-.215f),V(dx+.2f,dy+.2f,.45f),Iron,basalt);
        solid(V(x+dx*.5f,y,top+.624f),V(dx*.67f,dy*.66f,1.23f),Stone,blue);
        emit(V(x-.123f,y,top-.146f),V(.074f,dy*.94f,.097f),c*.37f,Neon);
        if (style%2==0) {
            solid(V(x+.722f,y,top+1.66f),V(.163f,.163f,3.35f),Iron,carbon);
            emit(V(x+.722f,y,top+3.365f),V(.208f,.208f,.175f),ruby*.4f,Neon);
        }
        for (int j=0; j<rows; ++j) {
            const float z=base+(j+1)*pitch;
            for (int n=-2; n<=2; ++n)
                if (toss()<139)
                    emit(V(x-.028f,y+n*dy*.18f,z),V(.062f,dy*.128f,pitch*.31f),window(),Neon);
            if (base>0) {
                solid(V(x+.5f*dx,nearY,z-.35f*pitch),V(dx,.26f,.19f),Iron,basalt);
                for (int n=0; n<6; ++n)
                    if (toss()<128)
                        emit(V(x+(n+.5f)*dx/6,nearY-k*.032f,z),
                             V(dx*.119f,.075f,pitch*.383f),window(),Neon);
            }
        }
        if (base>0) {
            solid(V(x+.231f,nearY,base+.5f*h),V(.52f,.6f,h),Iron,basalt);
            emit(V(x+.23f,nearY-k*.326f,top-h*.4f),V(.145f,.059f,h*.68f),c*.68f,Neon);
            emit(V(x-.056f,nearY-k*.138f,top-h*.4f),V(.065f,.149f,h*.68f),c*.68f,Neon);
            if (x<40) light(V(x-.124f,nearY-k*.36f,top-h*.4f),V(0,0,h*.31f),.153f,c,19,Neon);
        }
    };
    for (int j=0; j<5; ++j) {
        const float left[]={16,19,14,21,16}, right[]={15,16,22,15,19};
        tower(6.f+11.65f*j,-11.66f,5.88f,left[j],11.3f,7.1f,6,j);
        tower(7.f+11.65f*j, 11.66f,5.88f,right[j],11.3f,7.1f,6,j+1);
    }
    tower(66,-11,0,18,11,7,8,2);
    tower(68, 12,0,17,11,8,7,1);
    tower(76, -5,0,26,10,6,11,0);
    tower(82,  5,0,19,11,5,9,1);
    tower(94, 12,0,28,11,7,11,2);
    tower(96,-11,0,23,12,7,9,1);
    tower(103,-.9f,0,13,13,9,7,2);
    tower(120,7.6f,0,22,10,8,10,1);

    // Elevated glazed crossing, trusses and downlights.
    solid(V(42,0,6.43f),V(2.9f,16.4f,2.3f),Glass,pane);
    for (int j=-1; j<=1; j+=2) {
        solid(V(42,0,6.43f+j*1.215f),V(3.22f,16.55f,.24f),Iron,alloy);
        emit(V(40.373f,0,6.43f+j*1.205f),V(.043f,15.76f,.061f),cyan*.59f,Neon);
        light(V(40.325f,j*3.32f,5.045f),V(0,2.39f,0),.154f,cyan,14,Neon);
    }
    for (int j=-6; j<=6; ++j) {
        solid(V(40.509f,j*1.232f,6.43f),V(.156f,.114f,2.26f),Iron,basalt);
        if (j<6 && j%3)
            emit(V(40.52f,(j+.5f)*1.232f,7.18f),V(.078f,.942f,.145f),sodium*.25f,Neon);
    }

    // The lead vehicle faces -X. A second vehicle shows a tail light bar.
    auto vehicle = [&](float x,float y,bool tail) {
        const V shell=tail ? V(.36f,.115f,.036f):V(.175f,.28f,.358f);
        const V tire(.011f,.012f,.015f);
        auto body = [&](float u,float v,float z,float dx,float dy,float dz,int m,V c) {
            s.Box(V(x+u,y+v,z),V(dx,dy,dz),m,c,Car);
        };
        body(1.975f,0,.005f,3.72f,1.816f,.009f,Stone,tire);
        body(2,0,.328f,3.94f,1.812f,.231f,Iron,carbon);
        body(2,0,.597f,3.934f,1.963f,.417f,Iron,shell);
        body(2,0,.837f,3.65f,1.834f,.099f,Iron,shell);
        body(2.119f,0,1.011f,2.458f,1.708f,.282f,Glass,pane);
        body(2.132f,0,1.204f,2.195f,1.605f,.114f,Glass,pane);
        body(2.165f,0,1.287f,2.047f,1.489f,.063f,Iron,shell);
        body(.848f,0,.911f,.114f,1.764f,.027f,Iron,carbon);
        body(.14f,0,.806f,.108f,1.676f,.052f,Iron,nickel);
        emit(V(x+1.029f,y,1.236f),V(.019f,1.572f,.018f),tail ? ruby*.42f:cyan*.11f,Car);
        emit(V(x+.883f,y+.571f,.959f),V(.023f,.24f,.028f),white*.11f,Car);
        body(.016f,0,.652f,.055f,1.88f,.165f,Stone,carbon);
        body(.004f,0,.414f,.071f,1.741f,.153f,Stone,tire);
        body(.007f,0,.259f,.108f,1.847f,.079f,Iron,alloy);
        body(-.044f,0,.436f,.037f,.444f,.122f,Iron,nickel);
        emit(V(x-.068f,y,.438f),V(.018f,.353f,.067f),white*.099f,Car);
        for (int j=-2; j<=2; ++j)
            body(-.081f,.054f*j,.438f,.015f,.035f,.044f,Stone,carbon);
        emit(V(x-.025f,y,.702f),V(.044f,1.71f,.018f),tail ? ruby:cyan*.25f,Car);
        emit(V(x-.046f,y,.66f),V(.023f,.088f,.049f),tail ? ruby:white*.44f,Car);
        for (int a=-1; a<=1; a+=2) {
            const float k=float(a);
            body(2.125f,k*.854f,1.052f,.112f,.079f,.339f,Iron,carbon);
            body(.924f,k*.837f,1.018f,.081f,.081f,.282f,Iron,shell);
            body(1.145f,k*.971f,1.035f,.212f,.302f,.088f,Iron,alloy);
            body(2,k*.973f,.572f,2.62f,.033f,.043f,Iron,alloy);
            body(.016f,k*.684f,.425f,.113f,.376f,.179f,Iron,shell);
            body(-.051f,k*.717f,.423f,.036f,.279f,.113f,Stone,tire);
            body(-.074f,k*.717f,.426f,.026f,.253f,.031f,Iron,nickel);
            body(.475f,k*.643f,.887f,.578f,.053f,.019f,Iron,alloy);
            emit(V(x+1.036f,y+k*1.046f,1.044f),V(.021f,.122f,.026f),orange*.31f,Car);
            for (int j=0; j<2; ++j) {
                body(.681f+2.633f*j,k*.86f,.311f,.577f,.253f,.622f,Stone,tire);
                body(.681f+2.633f*j,k*.991f,.331f,.306f,.048f,.317f,Iron,alloy);
            }
            const V p(x-.049f,y+k*.704f,.649f), c=tail ? ruby:white;
            emit(p,V(.059f,.399f,.082f),c*1.86f,Car);
            emit(p+V(0,k*.168f,-.068f),V(.047f,.044f,.062f),tail ? ruby:orange,Car);
            s.Lamp(p-V(.051f,0,0),V(0,.175f,0),.104f,c*(tail ? 1.f:2.34f),
                   tail ? 8.f:19.f,tail ? V():V(-.984183f,0,-.177153f),Car);
        }
    };
    vehicle(carX,-1.92f,false);
    vehicle(17.2f,2.09f,true);
    vehicle(36.2f,-2.11f,false);
}

} // namespace cl
