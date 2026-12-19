#pragma once
#include "CLNeonKit.h"

namespace cl {

// Metres. Work in a mirrored coordinate system with positive depth into
// either shop. A lit object is not necessarily a light source.
inline void arcade(NeonKit& g)
{
    const V ink(.055f,.071f,.108f), blue(.123f,.174f,.252f), ice(.22f,.34f,.42f);
    const V tin(.42f,.485f,.53f), coal(.086f,.09f,.107f), steel(.243f,.264f,.293f);
    const V pearl(.712f,.697f,.595f), timber(.394f,.165f,.073f), clay(.41f,.078f,.049f);
    const V amber(4.8f,1.12f,.118f), rice(3.85f,2.12f,.825f), mint(.013f,2.67f,1.8f);
    const V coral(4.43f,.063f,.087f), violet(.98f,.093f,3.6f), pearlLit(1.76f,2.84f,3.5f);
    const float bays[]={-3,3.2f,8,14,19.6f,25.8f,31,38.5f,46.5f,55};
    for (int side=-1; side<=1; side+=2) {
        const float k=float(side);
        const bool east=side>0;
        const V neon=east ? V(4.6f,.01f,.52f):V(.013f,2.25f,4.42f);
        const V accent=east ? violet:mint;
        const int market=east?3:2;
        auto pos=[&](float x,float y,float z) {return V(x,k*y,z);};
        auto block=[&](float x,float y,float z,float a,float b,float h,V c,int m=Stone) {
            g.box(pos(x,y,z),V(a,b,h),m,c);
        };
        auto neonBox=[&](float x,float y,float z,float a,float b,float h,V c) {
            g.emit(pos(x,y,z),V(a,b,h),c);
        };
        auto rod=[&](V a,V b,float d,V c,int m=Iron) {
            g.beam(a,b,d,d,m,c,m==Glow?Neon:Base);
        };
        auto lamp=[&](float x,float y,float z,float span,float radius,V c,float reach) {
            g.lamp(pos(x,y,z),V(span,0,0),radius,c,reach);
        };

        for (int i=0; i<9; ++i) {
            const float w=bays[i+1]-bays[i], x=bays[i]+w*.5f, l=bays[i]+.21f;
            const int style=(i*7+(east?2:0))%5;
            const bool open=i==market, nearShop=i>=1 && i<=5;
            const V strip=(style==1?accent:(style==4 ? (east?amber:pearlLit):neon));
            const V wall=style%2 ? blue:steel*.61f;
            const float face=7.71f+.147f*style;
            const float sill=8.21f+.33f*(style%3);

            // A recessed base, cantilever and two independently set back floors.
            const float rear=open?9.89f:face+.14f;
            block(x,(14+rear)*.5f,1.78f,w,14-rear,3.26f,open?timber:ink);
            block(x,8.977f,.18f,w,2.79f,.06f,steel);
            block(x,(14+face)*.5f,5.665f,w,14-face,4.51f,wall);
            block(x,(14+sill)*.5f,11.96f,w,14-sill,8.08f,wall*.76f,Facade);
            block(x,face+.5f,7.834f,w-.03f,2.12f,.23f,coal,Iron);
            block(x,face-.067f,5.566f,w-.66f,.156f,2.89f,blue*.57f,Glass);
            block(x,face-.18f,4.116f,w-.33f,.46f,.166f,tin,Iron);
            block(l,face-.082f,5.572f,.285f,.376f,4.31f,wall*.76f);
            block(l,7.61f,1.81f,.316f,.488f,3.32f,steel,Iron);
            block(l,7.61f,.51f,.4f,.544f,.61f,wall);
            if (!open) {
                const float z=2.785f+.095f*(style%3);
                block(x,face,1.753f,w-.197f,.307f,2.846f,ice*.42f,Glass);
                block(x,face-.133f,.344f,w-.095f,.56f,.267f,wall);
                block(x+1,face-.185f,1.792f,.092f,.126f,2.675f,steel,Iron);
                block(x,face-.17f,z,w-.306f,.19f,.114f,ink,Iron);
                // Staggered blade canopies. Long illuminated edges are intermittent.
                const float edge=nearShop ? (style%2?6.34f:6.784f):7.25f;
                block(x,edge*.5f+4.27f,3.298f,w-.162f,8.54f-edge,.284f,wall,Iron);
                block(x,edge,3.357f,w-.093f,.158f,.129f,steel,Iron);
                neonBox(x+.098f,edge-.045f,3.222f,w*(style%2?.731f:.932f),.061f,.057f,strip*.78f);
                if (nearShop || i==7)
                    lamp(x,edge-.13f,3.129f,w*.397f,.117f,strip*1.21f,11.f);
                if (nearShop) {
                    block(x-.12f,face-.195f,1.572f,.065f,.13f,2.22f,blue,Iron);
                    block(x-.64f,face-.177f,1.417f,.036f,.117f,1.891f,tin,Iron);
                    block(x+.856f,face-.27f,1.252f,.034f,.106f,.516f,pearl,Iron);
                    neonBox(x+.448f,face-.197f,2.11f,.553f,.061f,.035f,pearlLit*.44f);
                    for (int j=0;j<3;++j)
                        neonBox(x+.343f,face-.198f,1.97f-j*.069f,.339f-j*.052f,.056f,.022f,strip*.46f);
                    neonBox(l-.046f,7.347f,1.833f,.039f,.05f,1.69f,strip*.427f);
                    for (int a=-1;a<=1;a+=2) {
                        const float p=x+w*.384f*a;
                        rod(pos(p,edge+.135f,3.423f),pos(p,face-.047f,3.95f),.058f,steel);
                        block(p,face-.236f,5.578f,.178f,.254f,2.733f,steel,Iron);
                    }
                    if (i%2==0)
                        neonBox(x,edge+.33f,3.135f,w*.503f,.133f,.064f,pearlLit*.585f);
                }
            }

            if (nearShop) {
                // Service walkways, exposed coolant lines and mechanical floors.
                block(x,face-.323f,7.148f,w-.21f,.763f,.138f,steel,Iron);
                for(int j=0;j<4;++j)
                    block(x+(j-1.5f)*w*.227f,face-.145f,5.62f,.096f,.125f,2.77f,coal,Iron);
                for(int a=0; a<2; ++a) {
                    const V c=a==0 ? (east ? clay:ice):tin;
                    block(x,face-.277f,3.661f+a*.209f,w-.12f,.139f,.134f,c,Iron);
                    block(l+.23f+a*.23f,face-.304f,6.093f,.116f,.117f,4.02f,c,Iron);
                }
                if (style%2==0) {
                    block(x,face-.721f,7.918f,w-.36f,.067f,.071f,tin,Iron);
                    block(x,face-.716f,7.497f,w-.36f,.045f,.037f,steel,Iron);
                    for(int j=-2;j<=2;++j)
                        block(x+j*(w-.52f)*.25f,face-.716f,7.561f,.059f,.066f,.783f,steel,Iron);
                } else {
                    for (int j=0; j<5; ++j)
                        block(x+.48f,face-.257f,6.39f-j*.21f,w*.576f,.32f,.095f,steel,Iron);
                    neonBox(x+.48f,face-.219f,6.62f,w*.523f,.1f,.048f,strip*.42f);
                }
            }
            if (i==2 || i==4) {
                // Condenser, screened turbine and low voltage box.
                const float u=x+.875f, y=face-.467f;
                block(u,y,4.835f,1.696f,.686f,1.058f,steel);
                block(u-.253f,y-.354f,4.835f,.963f,.082f,.936f,coal,Iron);
                for (int j=0;j<7;++j) {
                    const float f=.897598f*j;
                    rod(pos(u-.253f,y-.411f,4.835f),
                        pos(u-.253f+.398f*cosf(f),y-.411f,4.835f+.398f*sinf(f)),.108f,steel);
                }
                block(u-.253f,y-.484f,4.835f,.212f,.061f,.209f,tin,Iron);
                for (int j=0;j<6;++j)
                    block(u+.5f,y-.373f,5.169f-j*.131f,.406f,.093f,.045f,ink);
                block(u+.924f,y,4.693f,.158f,.35f,.62f,blue,Iron);
                neonBox(u+.931f,y-.18f,4.923f,.082f,.056f,.039f,amber);
            }
        }

        // A two-level food stand. Light from below the hood reaches the
        // pavement, while the inner source lights the shelf and prep area.
        {
            const float x=(bays[market]+bays[market+1])*.5f;
            const V trim=east ? clay:blue, hot=east ? coral:amber;
            block(x,7.892f,3.24f,5.42f,3.65f,.173f,coal,Iron);
            block(x,6.177f,3.202f,5.47f,.217f,.321f,trim);
            block(x,6.223f,3.388f,5.49f,.371f,.073f,steel,Iron);
            neonBox(x,6.105f,3.023f,5.18f,.117f,.055f,east?coral:neon);
            for (int a=-1;a<=1;a+=2) {
                block(x+a*2.655f,8.895f,1.793f,.213f,2.011f,3.208f,ink);
                block(x+a*2.47f,6.443f,1.716f,.128f,.127f,3.13f,timber);
                rod(pos(x+a*2.47f,6.426f,2.29f),pos(x+a*2.47f,7.237f,3.141f),.084f,timber,Stone);
            }
            block(x,7.542f,.638f,4.534f,.638f,.943f,timber);
            block(x,7.506f,1.111f,4.728f,.926f,.091f,pearl);
            block(x,7.187f,.297f,4.51f,.17f,.12f,coal,Iron);
            block(x,7.096f,.541f,4.605f,.069f,.072f,tin,Iron);
            for (int j=-8;j<=8;++j)
                block(x+j*.25f,7.224f,.68f,.054f,.108f,.763f,trim);
            neonBox(x,7.174f,1.039f,4.486f,.048f,.042f,amber*.48f);
            block(x,9.448f,.65f,4.932f,.893f,.9f,steel,Iron);
            block(x,9.401f,1.139f,5.048f,1.084f,.123f,tin,Iron);
            for (int j=0;j<2;++j) {
                const float z=1.724f+j*.524f;
                block(x,9.632f,z,4.954f,.564f,.073f,timber);
                neonBox(x,9.372f,z-.047f,4.8f,.104f,.037f,rice*.7f);
                // Small transmittance and a wrap-around paper label keep the
                // bottle silhouettes readable in the deeply recessed shelf.
                for (int n=0;n<9;++n) {
                    const int id=(n+3*j+(east?1:0))%4;
                    const float u=x-2.088f+n*.51f+(n%2?.094f:-.057f);
                    const float h=.216f+.031f*id, d=.125f+.009f*((n+j)%3);
                    const V glass=(id==0?mint:(id==1?amber:(id==2?coral:pearlLit)))*.041f;
                    const V paper=(id==1 ? coral:(id==3 ? mint:rice))*.243f;
                    neonBox(u,9.534f,z+.037f+h*.5f,d,d,h,glass);
                    neonBox(u,9.534f,z+.083f+h,d*.47f,d*.47f,.097f,glass*1.42f);
                    neonBox(u,9.534f,z+.03f+h*.48f,d+.009f,d+.01f,h*.468f,paper);
                }
            }
            // Small lit drinks board on the far return, facing down the alley.
            const float board=x+2.518f;
            block(board,8.532f,1.841f,.09f,.836f,.992f,timber);
            neonBox(board-.061f,8.532f,1.841f,.037f,.764f,.914f,rice*.57f);
            neonBox(board-.087f,8.538f,2.143f,.021f,.491f,.081f,clay*.8f);
            neonBox(board-.088f,8.532f,2.044f,.021f,.678f,.024f,clay*.67f);
            for(int j=0;j<3;++j) {
                const float p=1.926f-.194f*j;
                neonBox(board-.085f,8.677f-.023f*j,p,.019f,.298f+.046f*j,.051f,ink*.7f);
                neonBox(board-.085f,8.308f,p,.019f,.143f,.069f,clay);
            }
            lamp(board-.34f,8.387f,1.888f,.097f,.216f,rice*.532f,4.38f);
            for (int j=-1;j<=1;++j) {
                const float u=x+j*1.117f+.123f;
                block(u,6.611f,.222f,.394f,.376f,.133f,coal,Iron);
                block(u,6.611f,.513f,.108f,.109f,.561f,tin,Iron);
                block(u,6.611f,.818f,.416f,.395f,.093f,trim);
                // Raised porcelain bowl, dark broth, paired chopsticks, cruet.
                block(u,7.345f,1.185f,.154f,.141f,.058f,ice);
                block(u,7.345f,1.242f,.236f,.216f,.065f,pearl);
                block(u,7.345f,1.277f,.207f,.185f,.009f,timber,Glass);
                for(int a=-1;a<=1;a+=2)
                    rod(pos(u-.023f+a*.024f,7.37f,1.278f),
                        pos(u+.093f+a*.048f,7.433f,1.502f),.014f,timber,Stone);
                block(u+.247f,7.442f,1.234f,.092f,.097f,.155f,clay);
                block(u+.247f,7.442f,1.338f,.053f,.054f,.061f,coal,Iron);
            }
            for (int j=-2;j<=2;++j) {
                const float u=x+j*.901f;
                block(u,7.48f,2.729f,.816f,.069f,.76f,east?clay:lerp(blue,clay,.37f));
                neonBox(u,7.438f,2.393f,.812f,.021f,.024f,amber*.199f);
                neonBox(u,7.424f,2.614f,.32f,.049f,.054f,rice*.46f);
                neonBox(u,7.424f,2.727f,.16f,.049f,.038f,rice*.46f);
            }
            // Lanterns are built from a warm core with ribbed rims.
            for (int j=-1;j<=1;++j) {
                const float u=x+j*1.565f, z=j==0?2.599f:2.492f;
                block(u,6.505f,2.937f,.04f,.04f,.433f,ink);
                neonBox(u,6.505f,z,.339f,.325f,.528f,hot);
                neonBox(u,6.505f,z,.417f,.413f,.404f,hot*.694f+rice*.132f);
                for(int a=-1;a<=1;a+=2) {
                    block(u,6.505f,z+a*.275f,.273f,.259f,.069f,coal);
                    block(u,6.505f,z+a*.134f,.427f,.422f,.019f,timber);
                }
            }
            lamp(x,6.363f,2.449f,1.64f,.213f,hot*.84f+rice*.365f,9);
            lamp(x,8.537f,2.691f,1.841f,.271f,rice*1.162f,5.4f);
        }

        // A street-facing vending cabinet, yawed to catch the viewer.
        {
            const float x=east ? 10.48f:17.376f;
            const float y=6.863f;
            auto vend=[&](float u,float v,float z,float a,float b,float h,V c,int m) {
                const V p=pos(x+.89101f*u-.45399f*v,y+.45399f*u+.89101f*v,z);
                g.box(p,V(a,b,h),m,c,m==Glow?Neon:Base,27.f*k);
            };
            vend(0,0,1.208f,.73f,1.301f,1.996f,east?clay:blue,Stone);
            vend(0,0,.222f,.837f,1.381f,.145f,coal,Iron);
            vend(0,0,2.202f,.824f,1.385f,.113f,steel,Iron);
            vend(-.379f,0,1.535f,.06f,1.124f,1.022f,pearlLit*.163f,Glow);
            vend(-.42f,0,2.045f,.079f,1.24f,.099f,neon,Glow);
            for (int row=0;row<3;++row) {
                const float z=1.095f+row*.309f;
                vend(-.437f,0,z,.113f,1.146f,.063f,coal,Iron);
                for (int j=-2;j<=2;++j) {
                    const int key=(j+2+row*2)%4;
                    vend(-.463f,j*.196f,z+.145f,.079f,.119f,.208f,
                         (key==0?amber:(key==1?mint:(key==2?coral:violet)))*.49f,Glow);
                    vend(-.51f,j*.196f,z+.129f,.024f,.133f,.065f,pearl,Stone);
                }
            }
            vend(-.384f,-.105f,.631f,.11f,.813f,.279f,ink,Iron);
            vend(-.442f,-.105f,.751f,.057f,.783f,.044f,tin,Iron);
            vend(-.404f,.421f,.797f,.131f,.188f,.339f,coal,Iron);
            vend(-.481f,.421f,.847f,.035f,.116f,.069f,mint,Glow);
            vend(.151f,-.66f,1.319f,.112f,.055f,1.38f,neon,Glow);
            lamp(x-.478f,y-.416f,1.486f,.18f,.297f,neon*.693f+pearlLit*.27f,6.5f);
        }
        // Accent light from a small maintenance booth further down the block.
        const float u=east ? 22.51f:27.299f;
        block(u,7.365f,1.367f,2.109f,.595f,2.421f,ink,Iron);
        block(u,7.014f,1.434f,1.78f,.183f,1.644f,blue,Glass);
        for (int j=-1;j<=1;++j)
            neonBox(u+j*.593f,6.901f,1.52f,.074f,.074f,1.142f,accent*.719f);
        block(u,7.109f,2.702f,2.387f,1.202f,.254f,steel,Iron);
        lamp(u,6.76f,1.51f,.616f,.197f,accent,7);
    }
}

} // namespace cl
