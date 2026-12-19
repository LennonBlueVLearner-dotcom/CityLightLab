#pragma once
#include "CLUpgrade.h"

namespace cl {

// Rooftop test court. All three setups use shot 8, the same wet deck,
// railings and skyline. Only the display panels consume local-light slots.
inline void demoV3(Scene& s,int mode) {
    const V steel(.23f,.32f,.44f), navy(.041f,.065f,.13f);
    const V cyan(.025f,1.9f,3.4f), rose(3.2f,.028f,.51f), gold(3.5f,1.09f,.078f);
    auto trim=[&](V center,V size,V color) { s.Box(center,size,Glow,color,Neon); };
    auto metal=[&](V center,V size) { s.Box(center,size,Iron,steel,Base); };
    for(int i=-1;i<14;i++) for(int j=-5;j<5;j++) {
        // Near the rail use narrower patches across the road in both A/B
        // renders. Keep identical row boundaries through the full deck.
        int div=mode==5 && j>=-3 && j<3?2:1;
        for(int d=0;d<div;d++)
            s.Box(V((i+.5f)*1.5f,(j+(d+.5f)/div)*1.6f,-.1f),V(1.5f,1.6f/div,.2f),Road,
                  V(.035f,.052f,.078f),Base);
    }

    if(mode==3) {
        // A fan of tilted displays. The physical planes and their reflected
        // images all fit in the frame; the four normals are different.
        addPanel(s,V(11.65f,-6.90f,3.07f),2.85f,4.23f,4,V(5.7f,1.5f,4.2f),-39,7,12);
        addPanel(s,V(14.20f,-2.35f,3.65f),3.55f,6.00f,0,V(1.2f,4.9f,6.3f),-17,10,-9);
        addPanel(s,V(14.80f, 2.57f,3.60f),3.55f,5.98f,1,V(6.4f,2.2f,3.7f),20,-10,9);
        addPanel(s,V(11.45f, 7.05f,3.04f),2.85f,4.15f,3,V(1.6f,5.7f,5.2f),47,8,-11);
    } else if(mode==4 || mode==6) {
        // Two open emissive screens at different heights. Direct elevations
        // do not overlap, but their virtual images share a large central area.
        addPanel(s,V(5.95f,-.34f,1.05f),1.79f,1.96f,0,V(1.2f,3.9f,4.6f));
        addPanel(s,V(17.8f,.93f,6.22f),5.50f,5.14f,1,V(6.4f,2.1f,3.97f));
        if(mode==6) {
            // Optional K4 stress case. Offset the side screens, leaving
            // a shared four-layer region just below the horizon.
            addPanel(s,V(10.6f,-1.79f,3.21f),4.47f,3.48f,4,V(2.7f,1.1f,3.2f),-8,2,7);
            addPanel(s,V(11.4f,1.82f,3.45f),4.55f,3.65f,10,V(1.6f,2.75f,2.1f),7,2,-7);
        }
        // The stepped lighting gantry frames the two screens without
        // introducing any extra reflecting sources or a solid back panel.
        for(int side=-1;side<=1;side+=2) {
            const V color=side<0?cyan:rose;
            for(int j=0;j<3;j++) {
                float x=12.5f+j*3.5f,y=side*(7.1f-.85f*j),height=4.9f+1.45f*j;
                metal(V(x,y,height*.5f),V(.42f,.46f,height));
                trim(V(x-.218f,y-side*.16f,height*.52f),V(.024f,.069f,height*.93f),color*.68f);
                for(int k=0;k<3;k++)
                    trim(V(x-.219f,y,.36f+.19f*k),V(.025f,.18f,.074f),gold*.55f);
                metal(V(x,y,height+.04f),V(.62f,.78f,.15f));
                trim(V(x-.317f,y,height+.04f),V(.032f,.64f,.057f),color);
            }
        }
    } else if(mode==5) {
        // Deliberately offset the posts from the borders of the four signs.
        // A 1.6 m ground sample grid cannot resolve these narrow shadows.
        addPanel(s,V(14.7f,-6.105f,3.70f),3.96f,6.56f,2,V(6.7f,3.2f,1.4f));
        addPanel(s,V(14.7f,-2.035f,3.70f),3.96f,6.56f,0,V(.9f,5.1f,6.2f));
        addPanel(s,V(14.7f, 2.035f,3.70f),3.96f,6.56f,1,V(6.4f,2.1f,4.3f));
        addPanel(s,V(14.7f, 6.105f,3.70f),3.96f,6.56f,3,V(1.4f,5.8f,4.7f));
        for(int j=-3;j<=3;j++) {
            float y=.39f+j*1.04f;
            metal(V(7.35f,y,1.69f),V(.16f,.16f,3.38f));
            if(!s.overflow) s.blocks[s.count-1].fine=true;
            metal(V(7.35f,y,.095f),V(.27f,.27f,.19f));
            trim(V(7.265f,y,3.24f),V(.018f,.146f,.045f),gold);
            trim(V(7.265f,y,.30f),V(.018f,.146f,.038f),gold*.63f);
        }
    }

    for(int side=-1;side<=1;side+=2) {
        V tint=side<0?cyan:rose;
        float y=side*7.92f;
        metal(V(9.75f,y,.09f),V(22.5f,.16f,.18f));
        trim(V(9.75f,y,.193f),V(22.5f,.109f,.028f),tint*.59f);
        metal(V(14.f,y,.70f),V(14.f,.081f,.061f));
        for(int j=0;j<8;j++) {
            float x=7.f+j*2.f;
            metal(V(x,y,.443f),V(.117f,.131f,.534f));
            trim(V(x,y,.648f),V(.133f,.144f,.057f),tint*.87f);
        }
    }
    metal(V(20.86f,0,.12f),V(.26f,15.85f,.24f));
    for(int side=-1;side<=1;side+=2)
        trim(V(20.704f,side*4.f,.148f),V(.045f,7.89f,.031f),side<0?cyan*.42f:rose*.42f);

    // Distant low-contrast windows and staggered roofs preserve a channel
    // of open night sky behind the central feature.
    for(int j=-9;j<=9;j++) {
        if(j==0) continue;
        int id=j+9;
        float x=27.f+float((id*7)%4)*2.5f;
        float y=3.7f*j;
        float top=5.8f+float((id*17)%8)*1.42f;
        if(j==1 || j==-1) top=5.1f+.5f*j;
        V color=j<0?cyan:rose;
        s.Box(V(x+1.7f,y,top*.5f-2),V(3.4f,3.58f,top+4),Stone,navy,Base);
        metal(V(x+1.7f,y,top+.17f),V(2.8f,2.7f,.35f));
        if(id%3==0) {
            metal(V(x+.55f,y,top+1),V(.086f,.086f,1.7f));
            trim(V(x+.55f,y,top+1.86f),V(.12f,.12f,.17f),rose*.56f);
        }
        if(id%2==0) {
            trim(V(x-.031f,y,top-.097f),V(.074f,3.33f,.114f),color*.19f);
            trim(V(x-.031f,y-1.60f,top*.58f),V(.074f,.093f,top*.81f),color*.109f);
        }
        for(int z=0;z<9;z++) for(int k=-2;k<=2;k++) {
            int code=(id*13+z*7+k*5+z*k+29)%17;
            if(code>6 || top-1.f-1.09f*z<.24f) continue;
            V lamp=code<2?gold:V(.67f,1.25f,2.08f);
            trim(V(x-.03f,y+.62f*k,top-1.f-1.09f*z),V(.063f,.38f,.24f),
                 lamp*(code<3?.085f:.031f));
        }
    }
}
} // namespace cl
