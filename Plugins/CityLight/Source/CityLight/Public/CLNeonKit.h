#pragma once
#include "CLCore.h"

namespace cl {
// A rigid kit of instanced prisms. Yaw turns X towards Y, pitch lifts X.
struct NeonKit {
    Scene& s;
    void box(V p,V extent,int kind,V rgb,int group=Base,float yaw=0,float pitch=0,float roll=0) {
        s.Box(p,extent,kind,rgb,group);
        if(s.overflow || (yaw==0 && pitch==0 && roll==0)) return;
        float a=yaw*.01745329252f,b=pitch*.01745329252f,c=roll*.01745329252f;
        V r(-sinf(a),cosf(a),0),z(-cosf(a)*sinf(b),-sinf(a)*sinf(b),cosf(b));
        Block& obj=s.blocks[s.count-1];
        obj.rotated=true;
        obj.right=r*cosf(c)+z*sinf(c);
        obj.up=z*cosf(c)-r*sinf(c);
    }
    void emit(V p,V extent,V color,int group=Neon,float yaw=0,float pitch=0,float roll=0) {
        box(p,extent,Glow,color,group,yaw,pitch,roll);
    }
    void beam(V p,V q,float width,float height,int kind,V color,int group=Base) {
        V d=q-p;
        float len=sqrtf(dot(d,d));
        if(len<.0001f) return;
        s.Box((p+q)*.5f,V(len,width,height),kind,color,group);
        if(s.overflow) return;
        Block& obj=s.blocks[s.count-1];
        obj.rotated=true;
        obj.right=(d.x*d.x+d.y*d.y>1.e-10f)?unit(V(-d.y,d.x,0)):V(0,1,0);
        obj.up=unit(crossV(d,obj.right));
    }
    void lamp(V p,V axis,float radius,V color,float reach,int group=Neon,V dir=V()) {
        s.Lamp(p,axis,radius,color,reach,dir,group);
    }
};
} // namespace cl
