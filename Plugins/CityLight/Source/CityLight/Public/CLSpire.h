#pragma once
#include "CLNeonKit.h"

namespace cl {

// Skyline in metres. All luminous trim is geometry only. The large window
// fields are shaded on a single facade rather than instancing each room.
inline void spires(NeonKit& g) {
    const V hull(.046f,.068f,.131f), rib(.14f,.201f,.295f), ink(.027f,.034f,.078f);
    const V blue(.075f,.46f,2.3f), cyan(.033f,2.21f,3.05f), jade(.03f,1.86f,1.24f);
    const V iris(.985f,.26f,3.02f), rose(3.15f,.074f,.51f), red(4.33f,.036f,.017f);
    const V amber(3.4f,.891f,.116f), frost(.58f,1.61f,2.37f);
    const V glass[]={V(.11f,.34f,.56f),V(.295f,.154f,.496f),V(.087f,.43f,.55f),
                     V(.38f,.42f,.555f),V(.157f,.206f,.512f)};
    const V trim[]={iris,blue,jade,rose,cyan,frost};
    auto shell=[&](V p,V d) { g.box(p,d,Stone,hull); };
    auto band=[&](V p,V d) { g.box(p,d,Iron,rib); };
    auto stripe=[&](V p,V d,V c) { g.emit(p,d,c); };
    auto rod=[&](V a,V b,float w) { g.beam(a,b,w,w,Iron,rib); };
    auto line=[&](V a,V b,float w,V col) { g.beam(a,b,w,w,Glow,col,Neon); };
    auto beacon=[&](float x,float y,float z,float h) {
        band(V(x,y,z+.5f*h),V(.22f,.22f,h));
        stripe(V(x,y,z+h),V(.34f,.34f,.42f),red);
    };

    // Staggered setbacks and transfer decks break the street wall above
    // the shops. The last four blocks on each side continue to ground.
    const float edge[]={-3,10,22,34,45,56,65,76,86,98};
    const float high[2][9]={{26,47,36,33,20,39,28,49,30},{37,27,42,20,36,23,52,32,45}};
    const float back[2][9]={{9,8.3f,9.3f,8.7f,10,11.5f,7.9f,10.9f,8.8f},
                            {8.5f,9,10,9.7f,8.35f,11.1f,9.3f,8,10.2f}};
    for(int side=0;side<2;++side) {
        const float k=side?1.f:-1.f;
        for(int i=0;i<9;++i) {
            int id=i+side*11;
            float x0=edge[i]+.26f, dx=edge[i+1]-x0-.19f, x=x0+.5f*dx;
            float z0=i<5?16.f:0.f, z1=high[side][i], h=z1-z0, z=z0+h*.5f;
            float y0=k*back[side][i], y=y0+k*3.16f;
            V c=trim[(5*id+2)%6];
            g.box(V(x,y,z),V(dx,6.32f,h),Facade,glass[(id*3)%5]);
            // Structural corner keel, external elevator, and a recessed roof.
            shell(V(x0+.49f,y0+k*.54f,z),V(1.42f,1.66f,h));
            stripe(V(x0-.238f,y0+k*.05f,z+.08f*h),V(.062f,.156f,.78f*h),c*.6f);
            float lift=x0+dx*(id%2?.71f:.46f);
            band(V(lift,y0-.21f*k,z),V(1.09f,.52f,h));
            g.box(V(lift,y0-.493f*k,z),V(.76f,.107f,h),Stone,ink);
            stripe(V(lift+.23f,y0-.559f*k,z),V(.125f,.045f,.98f*h),c*.38f);
            band(V(x,y,z1-.265f),V(dx+.46f,6.97f,.53f));
            stripe(V(x,y0-.342f*k,z1-.28f),V(dx+.29f,.08f,.14f),c*.85f);
            stripe(V(x0-.251f,y,z1-.28f),V(.085f,6.91f,.14f),c*.85f);
            float roof=1.1f+.9f*float(id%4);
            shell(V(x+.63f,y,z1+roof*.5f),V(dx*.73f,4.96f,roof));
            if(id%2) beacon(x+.33f,y-k,z1+roof,1.62f+float(id%3));
            // Plate girders, outriggers and signal strips at nonuniform levels.
            for(int j=0;j<(h>16?2:1);++j) {
                float level=z0+h*(j?.72f:.295f);
                band(V(x,y0-k*.31f,level),V(dx+.15f,1.14f,.58f));
                stripe(V(x+.73f,y0-k*.91f,level),V(dx*.66f,.092f,.101f),j?c*.28f:frost*.15f);
                rod(V(x0+.9f,y0,level-1.03f),V(x0+.9f,y0-k*.76f,level),.178f);
            }
            if(i>=5) {
                // Ground-level service arcades. Slender horizontal lights pull
                // the eye towards the far tunnel under the transit station.
                shell(V(x,k*10.53f,2.9f),V(dx+.45f,7.55f,5.8f));
                g.box(V(x,k*6.73f,2.48f),V(dx-.54f,.19f,3.72f),Facade,glass[(id+2)%5]);
                band(V(x,k*6.39f,4.73f),V(dx+.41f,1.65f,.54f));
                stripe(V(x,k*5.54f,4.65f),V(dx-.24f,.13f,.19f),c*.76f);
                band(V(x0+.37f,k*6.36f,2.29f),V(.77f,.92f,4.58f));
                stripe(V(x0-.06f,k*6.37f,2.66f),V(.16f,.49f,2.83f),id%3?c:amber);
                stripe(V(x,k*6.39f,.42f),V(dx-.34f,.17f,.13f),id%2?amber*.53f:jade*.65f);
            }
        }
        // Deep skyline. Leave a slot of sky above the circular crown.
        for(int i=0;i<8;++i) {
            float x=12.f+i*12.7f+side*3.37f;
            float d=8.55f+(i%3)*1.63f, y=k*(19.7f+float((3*i+side)%4));
            float h=29.f+float((i*5+side*3)%7)*5.82f;
            V c=trim[(i+side)%6];
            g.box(V(x,y,h*.5f),V(d,9.9f,h),Facade,glass[(i+side)%5]);
            g.box(V(x,y,h+2.62f),V(d*.71f,7.06f,5.24f),Facade,glass[(2*i+side)%5]);
            band(V(x,y,h-.62f),V(d+.19f,10.3f,1.24f));
            stripe(V(x-.5f*d-.113f,y,h-.39f),V(.092f,10.23f,.24f),c*.64f);
            stripe(V(x-.5f*d-.05f,y-k*4.54f,h*.58f),V(.155f,.273f,h*.78f),c*.35f);
            if(i%2==side) beacon(x+.84f,y,h+5.24f,4.5f);
        }
        for(int i=0;i<6;++i) {
            float x=121.f+float((5*i+2*side)%4)*11.55f, y=k*(16.f+11.42f*i);
            float h=39.f+float((9*i+5*side)%13)*3.21f;
            g.box(V(x,y,h*.5f),V(11.5f,11.3f,h),Facade,glass[(4*i+side)%5]);
            shell(V(x,y,h+1.87f),V(10.3f,8.91f,3.74f));
            stripe(V(x-5.79f,y,h-.91f),V(.18f,10.84f,.28f),trim[(2*i+side)%6]*.47f);
            if(i%2) beacon(x-2,y,h+3.74f,6.73f);
        }
    }

    // Projecting observation clubs and their diagonal suspension stays.
    // Unlike the street towers these decks are visible from directly below.
    for(int side=0;side<2;++side) {
        float k=side?1.f:-1.f;
        float x=side?44.2f:36.7f, z=side?24.8f:19.2f, y=k*(side?5.41f:4.37f);
        V c=side?iris:cyan;
        g.box(V(x,y+k*2.98f,z),V(7,5.96f,3.68f),Facade,glass[side+2]);
        band(V(x,y+k*2.95f,z-2.11f),V(7.73f,6.43f,.57f));
        shell(V(x,y+k*2.95f,z+2.17f),V(7.41f,6.37f,.77f));
        stripe(V(x-3.89f,y+k*2.87f,z-2.08f),V(.107f,6.24f,.125f),c);
        stripe(V(x,y-k*.289f,z-2.08f),V(7.76f,.117f,.125f),c);
        for(int j=-1;j<=1;j+=2) {
            float u=x+j*3.14f;
            rod(V(u,y,z+2.2f),V(u,10.81f*k,z+8.83f),.35f);
            band(V(u,y,z),V(.33f,.39f,4.47f));
            stripe(V(u,y-k*.22f,z),V(.202f,.09f,3.6f),c*.52f);
        }
        for(int j=0;j<5;++j)
            stripe(V(x-3.51f,y+k*(.65f+j*1.06f),z+.89f),V(.09f,.85f,1.22f),
                   (j==2?amber:frost)*(.13f+.11f*((j+side*2)%4)));
        for(int j=0;j<3;++j) {
            stripe(V(x,y+k*(.09f+1.13f*j),z-2.412f),V(6.83f,.131f,.065f),c*.44f);
            stripe(V(x-3.752f,y+k*(.21f+.39f*j),z+2.126f),V(.099f,.195f,.316f),amber);
        }
        // Two receding pinnacles on either side of the open circular portal.
        for(int i=0;i<2;++i) {
            float u=i?167.f:129.f;
            float v=k*(i?11.48f:10.43f), w=i?4.34f:4.8f;
            float top=(i?(side?84.f:104.f):(side?88.f:65.f));
            float setback=i?61.6f:32.f;
            V accent=i?(side?cyan:iris):(side?rose:blue);
            g.box(V(u,v,.5f*setback),V(8.13f,w,setback),Facade,glass[i+side]);
            g.box(V(u,v-k*.87f,(setback+top)*.5f),V(7.62f,w,top-setback),Facade,glass[2+i+side]);
            band(V(u,v-k*.87f,top-.39f),V(8.14f,w+.59f,.89f));
            shell(V(u-.11f,v-k*.94f,top+2.32f),V(5.83f,w*.67f,4.8f));
            beacon(u-1.19f,v-.91f*k,top+4.72f,5.7f+2.61f*i);
            stripe(V(u-4.14f,v-.87f*k,top-.42f),V(.19f,w+.53f,.39f),accent*1.5f);
            stripe(V(u-3.96f,v-k*2.87f,.5f*(top+setback)),V(.36f,.34f,top-setback),accent*.82f);
            if(i==0)
                stripe(V(u-4.13f,v-k*2.2f,23.1f),V(.25f,.27f,17.6f),accent);
            for(int j=0;j<5;++j)
                stripe(V(u-3.93f,v-k*.74f,top-2.43f-j*1.78f),V(.267f,w*.57f,.57f),
                       j==4?accent:frost*(j%2?.39f:.17f));
        }
    }

    // Station at the vanishing point. A dark underpass continues beyond the
    // last road tile. Two stepped buttresses cradle the levitating crown.
    g.box(V(106,0,-.19f),V(22,27,.38f),Stone,ink);
    g.box(V(119,0,5.5f),V(2,17,11),Stone,ink);
    g.box(V(106,0,13.3f),V(19,22,10.6f),Facade,glass[1]);
    for(int i=0;i<3;++i) {
        float x=96.16f+6.11f*i;
        band(V(x,0,7.66f),V(.82f,17,.69f));
        stripe(V(x-.46f,0,7.64f),V(.16f,14.8f,.276f),i==0?iris:cyan*.5f);
        for(int j=-1;j<=1;j+=2) {
            shell(V(x,j*7.64f,3.69f),V(1.36f,2.17f,7.38f));
            stripe(V(x-.73f,j*6.58f,3.58f),V(.22f,.235f,6.12f),i%2?blue:amber);
            line(V(x-.68f,j*6.39f,4.23f),V(x-.68f,j*4.8f,7.35f),.233f,i==0?iris:cyan);
            stripe(V(x,j*5.72f,.56f),V(5.73f,.38f,.258f),j<0?blue:rose);
        }
    }

    // Far boulevard. A busy, warm interchange visible beneath the tram.
    // Individual slits deliberately stay wider than a pixel in the long shot.
    for(int floorNo=0;floorNo<5;++floorNo) {
        float x=floorNo<3?95.96f:104.95f;
        float z=floorNo<3?9.14f+floorNo*2.61f:23.79f+(floorNo-3)*2.31f;
        band(V(x+.18f,0,z-.89f),V(.51f,15.44f,.316f));
        for(int j=-6;j<=6;++j) {
            int code=(j+7)*(floorNo+3)+floorNo*5;
            if(code%7==1 || code%7==3) continue;
            V c=code%5==2?amber:(code%3==0?iris:frost);
            stripe(V(x,j*1.12f,z+.12f*(code%2)),V(.43f,.83f,.781f+.188f*(code%3)),
                   c*(.15f+.145f*(code%4)));
        }
    }
    for(int j=-1;j<=1;j+=2) {
        stripe(V(112,j*2.64f,4.05f),V(.62f,2.91f,.35f),j<0?jade:red);
        stripe(V(117.76f,j*3.55f,2.28f),V(.57f,.51f,3.72f),blue);
        stripe(V(96.05f,j*6.24f,11.19f),V(.37f,.3f,5.53f),j<0?cyan:iris);
        stripe(V(105.08f,j*5.88f,25.41f),V(.38f,.24f,5.8f),j<0?iris:cyan);
    }

    // Raked expressway crossing. The visible edge, railing and pillars
    // converge at a second vanishing point above the lower lane signals.
    auto deck=[](float y,float z) { return V(74.2f+.61f*y,y,8.67f+.155f*y+z); };
    rod(deck(-9,0),deck(9,0),.91f);
    line(deck(-9,-.36f)-V(.65f,0,0),deck(9,-.36f)-V(.65f,0,0),.139f,cyan);
    line(deck(-9,.51f)-V(.65f,0,0),deck(9,.51f)-V(.65f,0,0),.167f,rose);
    rod(deck(-9,1.19f),deck(9,1.19f),.116f);
    for(int j=-6;j<=6;++j) rod(deck(j*1.13f,.26f),deck(j*1.13f,1.21f),.134f);
    for(int j=-1;j<=1;j+=2) {
        float y=j*5.63f;
        V p=deck(y,-.21f);
        band(V(p.x,y,p.z*.5f),V(1.26f,1.01f,p.z));
        rod(p-V(0,0,2.45f),deck(y-j*2.08f,-.35f),.52f);
        stripe(p-V(.68f,0,2.2f),V(.16f,.27f,2.82f),j<0?cyan:rose);
        float lane=j*3.31f;
        shell(deck(lane,1.11f)+V(1.19f,0,0),V(1.65f,3.95f,1.1f));
        stripe(deck(lane,1.48f)+V(.26f,0,0),V(.186f,2.11f,.491f),j<0?frost*.5f:amber*.6f);
    }

    // Cantilevered traffic lights occupy separate lanes. Their amber/green
    // and red signals sit in front of the cooler, more distant underpass.
    for(int j=-1;j<=1;j+=2) {
        float x=j<0?44.61f:48.18f, y=j*2.29f;
        band(V(x,4.91f*j,2.88f),V(.21f,.23f,5.77f));
        band(V(x,j*3.22f,5.72f),V(.19f,3.58f,.21f));
        rod(V(x,j*4.9f,4.91f),V(x,j*3.77f,5.72f),.133f);
        stripe(V(x-.123f,j*4.09f,5.72f),V(.083f,1.51f,.094f),amber);
        shell(V(x-.23f,y,5.49f),V(.31f,1.86f,.879f));
        for(int bulb=0;bulb<3;++bulb) {
            V light=bulb==0?red:(bulb==1?amber:jade);
            float v=y+.52f*(bulb-1);
            band(V(x-.47f,v,5.53f),V(.21f,.508f,.508f));
            stripe(V(x-.595f,v,5.53f),V(.08f,.368f,.368f),light*(bulb==1+j?1.7f:.012f));
        }
        // Repeated edge markers and lane-level traffic provide the lower
        // perspective cues also visible from the high camera.
        for(int i=0;i<5;++i) {
            float u=55.28f+i*7.85f;
            stripe(V(u,j*4.34f,.24f),V(6.77f,.15f,.178f),j<0?blue:rose*.53f);
            stripe(V(u,j*4.39f,1.31f),V(.33f,.31f,.44f),i%2?amber:cyan*.55f);
            band(V(u,j*4.39f,.6f),V(.34f,.34f,1.23f));
        }
    }
    for(int i=0;i<4;++i) {
        float x=58.45f+i*9.62f, y=i%2?-1.71f:1.95f;
        shell(V(x,y,.61f),V(3.92f,2.08f,.85f));
        g.box(V(x+.19f,y,1.15f),V(2.06f,1.84f,.58f),Glass,hull);
        for(int j=-1;j<=1;j+=2)
            stripe(V(x-2.f,y+j*.71f,.696f),V(.154f,.53f,.23f),i%2?frost*2.1f:red*1.7f);
        stripe(V(x-2.f,y,.74f),V(.131f,1.62f,.088f),i%2?frost*.43f:red);
    }
    // Keep the roof below the sight line to the bottom of the outer rail.
    g.box(V(114,0,22.7f),V(17,15,11.2f),Facade,glass[0]);
    band(V(114,0,28.56f),V(17.32f,16.19f,.76f));
    stripe(V(105.23f,0,28.56f),V(.24f,15.84f,.31f),iris);
    for(int j=-1;j<=1;j+=2) {
        float y=9.21f*j;
        g.box(V(111,y,18.36f),V(13.6f,4.89f,36.72f),Facade,glass[2]);
        shell(V(106,y+1.86f*j,19.4f),V(5,1.38f,38.8f));
        stripe(V(103.39f,y+1.79f*j,23.3f),V(.31f,.234f,29.3f),blue);
        stripe(V(103.38f,y+2.28f*j,25.37f),V(.32f,.105f,25.33f),jade*.55f);
        beacon(106,y+1.86f*j,38.8f,3.28f);
        rod(V(108,y,34),V(117,y,42),1.77f);
        rod(V(115,y,34),V(117,y,42),1.36f);
        line(V(106.95f,y,34),V(115.94f,y,42),.21f,cyan);
        band(V(117,y,42),V(3.12f,1.9f,2.81f));
        for(int m=-1;m<=1;++m)
            stripe(V(115.36f,y,42+m*.61f),V(.24f,1.45f,.249f),amber);
        for(int m=0;m<5;++m)
            stripe(V(104.12f,y,32.13f+m*.783f),V(.24f,3.46f,.223f),m==4?cyan:blue*.82f);
    }

    // A tilted ring appears circular from street level. The inner uninterrupted
    // tube and the outer segmented rail occupy separate radii and depths.
    const V centre(118,0,42), vertical(-.324f,0,.946f), depth(.946f,0,.324f);
    auto arc=[&](float a,float r,float offset) {
        return centre+V(0,cosf(a)*r,0)+vertical*(sinf(a)*r)+depth*offset;
    };
    const float tau=6.28318531f;
    for(int i=0;i<48;++i) {
        float a=tau*i/48.f, b=tau*(i+1)/48.f;
        line(arc(a-.005f,6.47f,0),arc(b+.005f,6.47f,0),.57f,
             lerp(V(.55f,9.81f,16.f),V(8.54f,1.21f,14.35f),.5f-.5f*sinf(a)));
    }
    for(int i=0;i<32;++i) {
        float a=tau*i/32.f, b=tau*(i+1)/32.f;
        rod(arc(a-.005f,7.56f,.4f),arc(b+.005f,7.56f,.4f),.92f);
        if(i%4!=0)
            line(arc(a+.009f,7.59f,-.29f),arc(b-.009f,7.59f,-.29f),.256f,
                 (i%8==1?amber:iris)*1.75f);
        else {
            rod(arc(a,7.19f,.02f),arc(a,8.35f,.02f),.59f);
            line(arc(a,7.23f,-.53f),arc(a,8.24f,-.53f),.224f,cyan);
        }
    }
}

} // namespace cl
