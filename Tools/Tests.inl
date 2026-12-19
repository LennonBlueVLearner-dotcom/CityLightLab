#pragma once
#include <stdio.h>
#include "../Plugins/CityLight/Source/CityLight/Public/CLStreet.h"

// Deterministic host-side tests for the same selection and shading code used by UE.
namespace cl_tests {
using namespace cl;
inline bool closeV(V a, V b) {
    return fabsf(a.x-b.x)<0.00003f && fabsf(a.y-b.y)<0.00003f && fabsf(a.z-b.z)<0.00003f;
}

inline int run() {
    int checks=0, failures=0;
    auto check=[&](bool ok, const char* label) {
        ++checks;
        if(!ok) { ++failures; printf("FAIL: %s\n",label); }
    };
    const V white(1,1,1), up(0,0,1), eye(-2,0,2);
    const Block slab={V(0,0,-.1f),V(8,4,.2f),white*.05f,Glass};
    const Rect floorFace=receiver(slab,eye);
    check(closeV(floorFace.n,up) && closeV(floorFace.c,V()),"horizontal receiver");
    Light src={V(7,3,4),V(),white,.1f,20};
    check(closeV(specularAnchor(floorFace,eye,src),V(1,1,0)),"mirror point on floor");
    src.center=V(30,-18,2);
    check(closeV(specularAnchor(floorFace,eye,src),V(4,-2,0)),"corner clamp");
    const V observer(-1,1,2);
    const Rect wall=receiver({V(2.5f,2,3),V(1,8,6),white,Glass},observer);
    src.center=V(-4,7,5);
    check(closeV(wall.n,V(-1,0,0)) && closeV(specularAnchor(wall,observer,src),V(2,3,3)),
          "translated facade with negative normal");

    // Projected diagonal y=x+1. Minimize x*x/16 + y*y/4 in patch space.
    src.center=V(2,2,2); src.axis=V(4,4,0);
    check(closeV(specularAnchor(floorFace,eye,src),V(-.8f,.2f,0)),"segment patch metric");
    src.center=V(1,0,.5f); src.axis=V(0,0,1.5f);
    for(int end=0;end<2;++end) {
        check(closeV(specularAnchor(floorFace,V(2,0,2),src),V(1,0,0)),"segment plane clip");
        src.axis=-src.axis;
    }
    Light culled[]={
        {V(0,0,-1),V(0,0,.9f),white,.1f,20}, {V(0,0,30),V(),white,.1f,1},
        {V(0,0,1),V(),V(),.1f,10}, {V(0,0,-.1f),-up,white,.1f,-10}
    };
    const Selection none=choose(floorFace,eye,culled,4,Slots,1,Nearest);
    check(none.id[0]<0 && closeV(none.residual,V()),"back, out of reach, disabled, back spot");

    const V top(0,0,2);
    Light pair[]={{V(0,0,.5f),V(),white*.04f,.1f,20},{V(4,0,2),V(),white,.1f,20}};
    check(choose(floorFace,top,pair,2,1,1,Nearest).id[0]==0 &&
          choose(floorFace,top,pair,2,1,1,Centre).id[0]==0 &&
          choose(floorFace,top,pair,2,1,1,Footprint).id[0]==1,
          "off-centre highlight survives a one-light budget");
    pair[0]=pair[1];
    const Selection old=choose(floorFace,top,pair,2,1,1);
    check(old.id[0]==0,"stable tie order");
    pair[1].color=white*1.05f;
    check(choose(floorFace,top,pair,2,1,1).id[0]==1 &&
          choose(floorFace,top,pair,2,1,1,Footprint,&old).id[0]==0,"hysteresis holds small lead");
    pair[1].color=white*1.20f;
    check(choose(floorFace,top,pair,2,1,1,Footprint,&old).id[0]==1,"hysteresis releases large lead");

    Light many[7];
    V total;
    for(int i=0;i<7;++i) {
        many[i]={V(.5f*i,1,2),V(),V(.1f*i,1,.3f),.2f,12};
        total+=incident(many[i],floorFace.c,up);
    }
    const Strategy variants[]={Nearest,Centre,Footprint,Pavement};
    for(Strategy mode:variants) for(int k=1;k<=Slots+1;++k) {
        const Selection pick=choose(floorFace,eye,many,7,k,1,mode);
        V sum=pick.residual;
        bool valid=true;
        for(int j=0;j<Slots;++j) {
            int id=pick.id[j];
            if(j>=k) { valid=valid && id==-1; continue; }
            if(id<0 || id>=7) { valid=false; continue; }
            if(j>0 && pick.score[j]>pick.score[j-1]) valid=false;
            for(int prev=0;prev<j;++prev) if(pick.id[prev]==id) valid=false;
            sum+=incident(many[id],floorFace.c,up);
        }
        check(valid,"bounded unique sorted slots");
        check(closeV(sum,total) && closeV(positive(pick.residual),pick.residual),
              "centre diffuse RGB = selected + residual");
    }

    Shader shader;
    check(shader.falloff(up,-up,-5)>0 && shader.falloff(up,up,-5)==0 &&
          shader.falloff(up,V(1,0,0),-5)==0,"spot direction and cutoff");
    check(shader.falloff(up,V(),5)>shader.falloff(up*2,V(),5) &&
          shader.falloff(up*5,V(),5)==0 && shader.falloff(up*6,V(),5)==0,"distance window");
    check(shader.diffuseAt(V(),up,V(),1)==0 && shader.specAt(V(),up,up,.1f,V(),.1f,1)==0,
          "coincident point has finite zero contribution");
    check(shader.specAt(V(1,0,2),up,up,.04f,V(1,0,0),.1f,10)>
          shader.specAt(V(1,0,2),up,up,.04f,V(),.1f,10),"segment catches mirror ray");
    check(shader.finishAt(V(),Road,1).x<shader.finishAt(V(),Road,0).x,"wet patch narrows lobe");
    check(luma(shader.skyAt(up,1))>luma(shader.skyAt(up,0)),"day and night sky");

    static Scene before,after;
    Scene& lamp=before;
    lamp.count=lamp.n=0;
    lamp.Lamp(top,V(5,0,0),.17f,V(2,3,4),10,V(0,0,-3),Car);
    check(closeV(lamp.lights[0].axis,-up) && lamp.lights[0].reach==-10 &&
          closeV(specularAnchor(floorFace,eye,lamp.lights[0]),V(-1,0,0)),"spot normalized and projected as point");
    Selection one=choose(floorFace,top,lamp.lights,1,Slots,1);
    check(one.id[0]==0 && closeV(one.residual,V()),"one light without double counting");
    one.residual=V(.3f,.4f,.5f);
    Pixel row[Stride+1];
    for(Pixel& px:row) px={white,-100};
    pack(row,slab,one,lamp.lights,Slots);
    check(closeV(row[0].rgb,slab.color) && row[0].w==float(Glass) &&
          closeV(row[1].rgb,one.residual),"pack material and residual");
    check(closeV(row[2].rgb,top) && row[2].w==.17f && closeV(row[3].rgb,-up) &&
          row[3].w==-10 && closeV(row[4].rgb,V(2,3,4)),"pack spot fields");
    for(int i=1;i<Slots;++i)
        check(closeV(row[4+3*i].rgb,V()) && row[3+3*i].w>0,"active empty slot clears stale energy");
    check(2+3*Slots<=Stride && row[Stride].w==-100 && TextureWidth%Stride==0,"row boundary");

    // Moving the lead car must preserve indices used for history and texture addressing.
    before.count=before.n=after.count=after.n=0;
    before.overflow=after.overflow=false;
    Street(before,12,0);
    Street(after,-8,5);
    bool stable=!before.overflow && !after.overflow && before.n==after.n && before.count==after.count;
    int materials=0, emitters=0, proxies=0, moved=0, movedSpots=0;
    for(int i=0;i<before.count;++i) {
        const Block& a=before.blocks[i]; const Block& b=after.blocks[i];
        materials|=1<<a.kind;
        if(a.kind==Glow) emitters|=1<<a.group;
        stable=stable && a.kind==b.kind && a.group==b.group && closeV(a.size,b.size) && closeV(a.color,b.color);
        if(!closeV(a.center,b.center)) {
            ++moved;
            stable=stable && closeV(b.center-a.center,V(-20,0,0));
        }
    }
    for(int i=0;i<before.n;++i) {
        const Light& a=before.lights[i]; const Light& b=after.lights[i];
        proxies|=1<<a.group;
        stable=stable && a.group==b.group && closeV(a.axis,b.axis) && closeV(a.color,b.color)
               && a.radius==b.radius && a.reach==b.reach;
        if(!closeV(a.center,b.center)) {
            ++movedSpots;
            stable=stable && a.group==Car && a.reach<0 && closeV(b.center-a.center,V(-20,0,0));
        }
    }
    const int groups=(1<<Streetlight)|(1<<Ad)|(1<<Neon)|(1<<Car);
    const int surfaces=(1<<Road)|(1<<Marble)|(1<<Glass)|(1<<Iron);
    check(stable && moved>0 && movedSpots==2,"scene indexing and moving headlights");
    check((materials&surfaces)==surfaces && (emitters&groups)==groups && (proxies&groups)==groups,
          "all receiver and local source families");
    after.configure(0,1<<Car);
    bool masked=true;
    for(int i=0;i<after.n;++i)
        masked=masked && closeV(after.lights[i].color,before.lights[i].group==Car?before.lights[i].color:V());
    for(int i=0;i<after.count;++i) {
        const Block& b=before.blocks[i];
        masked=masked && closeV(after.blocks[i].color,b.kind==Glow && b.group!=Car?V():b.color);
    }
    check(masked,"emissive geometry and proxies share the enable mask");
    printf("CityLight tests: %d checks, %d failures (%d blocks, %d lights)\n",
           checks,failures,before.count,before.n);
    return failures?1:0;
}
} // namespace cl_tests

inline int runTests() { return cl_tests::run(); }
