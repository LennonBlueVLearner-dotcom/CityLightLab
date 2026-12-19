// Portable deterministic reference raster (ray/box visibility, same shading as UE).
// Build from project root. See README for the arguments.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "CLUpgrade.h"
#include "CLViews.h"
#include "CLVisibility.h"
#include "CLWaterMap.h"
#include "CLNight.h"
#include "Tests.inl"

namespace {
using namespace cl;
Scene scene;
Upgrade fx;
Atlas atlas;
Visibility masks;
WaterMap water;
Stability tracking;
Pixel waterAt(V p,float span) {
    float x=frac(p.x/span)*256.f-.5f,y=frac(p.y/span)*256.f-.5f;
    auto at=[&](int i,int j)->Pixel{
        int xi=(int(floorf(x))+i)&255,yi=(int(floorf(y))+j)&255;
        const auto* b=water.pixels+4*(xi+256*yi);
        return {V(b[0],b[1],b[2])/255.f,b[3]/255.f};
    };
    auto mix=[](Pixel a,Pixel b,float t)->Pixel{return {lerp(a.rgb,b.rgb,t),lerp(a.w,b.w,t)};};
    return mix(mix(at(0,0),at(1,0),frac(x)),mix(at(0,1),at(1,1),frac(x)),frac(y));
}
Selection selected[4][Scene::MaxBlocks];
struct Node {V lo,hi; int a,b,left,right;};
Node tree[2*Scene::MaxBlocks];
int order[Scene::MaxBlocks], axis, nodes;
int orderCompare(const void* a,const void* b) {
    int i=*(const int*)a,j=*(const int*)b;
    float d=scene.blocks[i].center.at(axis)-scene.blocks[j].center.at(axis);
    return d<0?-1:d>0?1:i-j;
}
V vmin(V a,V b){return V(cl::min(a.x,b.x),cl::min(a.y,b.y),cl::min(a.z,b.z));}
V vmax(V a,V b){return V(cl::max(a.x,b.x),cl::max(a.y,b.y),cl::max(a.z,b.z));}
V magnitude(V p){return V(cl::abs(p.x),cl::abs(p.y),cl::abs(p.z));}
int split(int a,int b) {
    int idx=nodes++;
    Node& n=tree[idx];
    n.a=a;n.b=b;n.left=n.right=-1;
    n.lo=V(1e6f,1e6f,1e6f);n.hi=-n.lo;
    for(int j=a;j<b;j++) {
        const Block& t=scene.blocks[order[j]];
        V extent=!t.oriented()?t.size:magnitude(crossV(t.right,t.up))*t.size.x+
                   magnitude(t.right)*t.size.y+magnitude(t.up)*t.size.z;
        n.lo=vmin(n.lo,t.center-extent*.5f); n.hi=vmax(n.hi,t.center+extent*.5f);
    }
    if(b-a>4) {
        V d=n.hi-n.lo;
        axis=d.z>d.x&&d.z>d.y?2:(d.y>d.x?1:0);
        qsort(order+a,b-a,sizeof(int),orderCompare);
        n.left=split(a,(a+b)/2); n.right=split((a+b)/2,b);
    }
    return idx;
}

struct Ray {
    V origin,inv,n;
    float t=1.e4f;
    int hit=-1;
    bool test(V lo,V hi,int i) {
        V a=(lo-origin)*inv,b=(hi-origin)*inv;
        V u=vmin(a,b),v=vmax(a,b);
        float enter=cl::max(u.x,cl::max(u.y,u.z));
        float leave=cl::min(v.x,cl::min(v.y,v.z));
        if(enter>leave || leave<.001f || enter>=t) return false;
        if(i>=0 && enter>.001f) {
            int d=enter==u.x?0:enter==u.y?1:2;
            t=enter;hit=i;n=axisAt(d)*(inv.at(d)>0?-1.f:1.f);
        }
        return true;
    }
    void trace(int idx) {
        const Node& node=tree[idx];
        if(!test(node.lo,node.hi,-1)) return;
        if(node.left>=0) {trace(node.left);trace(node.right);return;}
        for(int j=node.a;j<node.b;j++) {
            int i=order[j]; const Block& b=scene.blocks[i];
            if(!b.oriented()) test(b.center-b.size*.5f,b.center+b.size*.5f,i);
            else {
                V a=crossV(b.right,b.up);
                auto local=[&](V q) {return V(dot(q,a),dot(q,b.right),dot(q,b.up));};
                Ray side;
                side.t=t;side.origin=local(origin-b.center);
                V dir=local(V(1,1,1)/inv);
                auto safe=[](float x){return fabsf(x)<1.e-12f?1.e12f:1.f/x;};
                side.inv=V(safe(dir.x),safe(dir.y),safe(dir.z));
                side.test(b.size*-.5f,b.size*.5f,i);
                if(side.hit>=0){hit=i;t=side.t;n=a*side.n.x+b.right*side.n.y+b.up*side.n.z;}
            }
        }
    }
};
struct View {
    V eye;
    float yaw,pitch,fov;
    V forward,right,up;
    void init(int w) {
        float d=3.14159265f/180, a=yaw*d, b=pitch*d;
        forward=V(cosf(a)*cosf(b),sinf(a)*cosf(b),sinf(b))*(.5f*w/tanf(.5f*d*fov));
        right=V(-sinf(a),cosf(a),0); up=V(-cosf(a)*sinf(b),-sinf(a)*sinf(b),cosf(b));
    }
    V cast(float x,float y,Ray& r) const {
        V d=unit(forward+right*x+up*y+V(1e-7f,1e-7f,1e-7f));
        r.origin=eye;r.inv=V(1,1,1)/d;r.trace(0);return d;
    }
};
View viewAt(int id) {
    if(id>=14 && id<14+NightViewCount) {
        NightView shot=nightView(id-14);
        return {shot.eye,shot.yaw,shot.pitch,shot.fov};
    }
    switch(id) {
        case 1: return {V(5.2f,5.27f,1.36f),31,0,87};
        case 2: return {V(3.0f,-3.17f,1.04f),-13,-12,83};
        case 3: return {V(1.8f,.72f,1.28f),-5,-10,75};
        case 4: return {V(8.3f,-5.36f,1.55f),-33,4,89};
        case 5: return {V(0,-.4f,1.55f),0,-10,78};
        case 6: return {V(0,-.4f,1.55f),-23,-26,39};
        case 7: return {V(0,-.4f,1.55f),22,-23,35};
        case 8: return {V(0,0,1.55f),0,-5,88};
        case 9: return {V(5.f,-3.25f,2.5f),10,-20,79};
        case 10: return {V(0,0,1.55f),0,-23,35};
        case 11: return {V(0,0,1.55f),0,-19,53};
        case 12: return {V(0,-.4f,1.55f),0,-26,67};
        case 13: return {V(0,0,1.55f),0,-18,75};
        default:return {V(0,-.4f,1.55f),0,4,78};
    }
}
void build(float car,float day,int mask,int mode=-1,float nightTime=0,bool continuous=false) {
    scene.count=scene.n=scene.hullCount=0; scene.overflow=false;
    if(mode<0) Street(scene,car,0);
    else if(mode==7) nightDistrict(scene,nightTime,continuous);
    else if(mode>=3) demoV3(scene,mode);
    else if(mode==2) screenTest(scene);
    else upgradedStreet(scene,car,0,mode==1);
    scene.configure(day,mask);
    if(mode==7) fprintf(stderr,"Night: %d blocks, %d lights, %d hulls\n",scene.count,scene.n,scene.hullCount);
    if(scene.overflow) {fprintf(stderr,"Scene limits exceeded\n");exit(1);}
    nodes=0;
    for(int j=0;j<scene.count;j++) order[j]=j;
    split(0,scene.count);
}
void prepare(V eye,int k,float wet,float day,Strategy policy,int flags) {
    if(!(flags&Oriented)) for(int i=0;i<scene.n;i++) {
        Light& l=scene.lights[i];
        if(l.tile>=0) l.axis=V(0,0,l.height*(l.tile>=16?3.2f/6.82f:.463f));
    }
    fx.update(scene,eye,k,wet,day,policy,flags,true);
    masks.update(scene,fx,eye,k);
}
void prepareStaticNight(V eye,int k,float wet,float day,Strategy policy,int flags) {
    fx.update(scene,eye,k,wet,day,policy,flags,true,true,&tracking,0);
    masks.update(scene,fx,eye,k,&tracking);
}
void update(V eye,int k,float wet,Strategy policy,bool history) {
    for(int j=0;j<scene.count;j++) {
        const auto& b=scene.blocks[j];
        if(b.kind==Glow) continue;
        Selection& dest=selected[policy][j];
        dest=choose(receiver(b,eye),eye,scene.lights,scene.n,k,wet,policy,history?&dest:nullptr);
    }
}
struct Point {
    V p,n,m,f,diff,ref,base;
    float cover=1, ripple=.105f;
    V profile,sky;
    bool ground=false;
    void init(const Ray& ray,V dir,float wet,float day,bool useWater=false) {
        Shader s;
        const Block& b=scene.blocks[ray.hit];
        p=ray.origin+dir*ray.t;
        V albedo=s.pigment(p,b.color,(float)b.kind);
        ground=useWater && (b.kind==Road || b.kind==Marble || (b.kind==Stone && b.roadPaint));
        float sheen=1;
        cover=1;ripple=.105f;profile=V();sky=V();
        if(ground) {
            Pixel big=waterAt(p,12.8f),fine=waterAt(p,1.28f);
            float fade=saturate(1.16f-dot(p-ray.origin,p-ray.origin)*.0075f);
            if(ray.n.z>=.96f) profile=s.waterProfile(big.rgb.x,fine.rgb.x,fine.w,wet);
            float kind=b.kind==Marble?1.f:0.f;
            m=s.waterFinish(profile,kind);
            cover=profile.x; ripple=.77f; sheen=s.waterSheen(profile,kind);
            n=ray.n.z>=.96f?s.waterNormal(big.rgb,fine.rgb,profile,fade):ray.n;
            sky=s.waterSky(profile,n,day);
            if(b.kind!=Marble) albedo=albedo*s.aggregateTint(profile,big.w,fine.w,fade);
        } else {
            m=s.finishAt(p,(float)b.kind,wet);
            n=s.normalAt(p,ray.n,(float)b.kind,wet);
        }
        diff=albedo*m.z;ref=s.mirrorDir(n,-dir);
        f=s.fresnelTint(m,albedo,dot(n,-dir))*sheen;
        base=s.environment(n,ref,m,f,diff,day);
    }
    V shade(const Selection* sel,V& spec,bool residual=true) const {
        V irr=sel&&residual?sel->residual:V();spec=V();Shader s;
        for(int j=0;j<(sel?Slots:scene.n);j++) {
            int i=sel?sel->id[j]:j;
            if(i<0) break;
            const Light& l=scene.lights[i];
            V d=l.center-p;
            irr+=l.color*s.diffuseAt(d,n,l.axis,l.reach);
            spec+=l.color*s.specAt(d,n,ref,m.x,l.axis,l.radius,l.reach);
        }
        spec=spec*f;
        return base+irr*diff+spec;
    }
    V upgraded(int idx,V v,V geometricNormal,float day,V* adOnly=nullptr,V* imageOnly=nullptr,
               const Upgrade& lighting=fx,const Visibility& visibility=masks) const {
        const auto& a=lighting.rec[idx];
        const Block& b=scene.blocks[idx];
        Shader s;
        V irr=a.pick.residual,spec,uv;
        float sun=a.sunlight,best=0,tx=0,ty=0;
        if(a.paved) {
            Pixel c=fieldAt(lighting.field,p);irr=c.rgb;sun=c.w;
            tx=saturate((p.x-b.center.x)/b.size.x+.5f);
            ty=saturate((p.y-b.center.y)/b.size.y+.5f);
        }
        for(int j=0;j<Slots && a.pick.id[j]>=0;j++) {
            const Light& l=scene.lights[a.pick.id[j]];
            V radiance=l.color*a.gain[j];
            V d=l.center-p;
            float vis=1;
            if(a.paved) {
                if(!(lighting.flags&Cached)) vis=s.sharedWeight(float(a.bits[j]),tx,ty);
                if(lighting.flags&(Cached|FineShadows)) vis*=visibility.sample(idx,j,tx,ty);
            }
            if(!a.paved) irr+=radiance*s.diffuseAt(d,n,l.axis,l.reach);
            bool ad=l.group==Ad || l.tile>=0;
            if(ad) vis*=cover;
            if(vis==0) continue;
            float h=s.specAt(d,n,ref,m.x,l.axis,l.radius,l.reach);
            if(l.tile>=0 && (lighting.flags&Details) && (j<2 || l.emitter>=0 || !(lighting.flags&Oriented))) {
                V ray=lerp(s.mirrorDir(geometricNormal,v),ref,ripple);
                V hit;
                if((lighting.flags&Cached) && a.paved && Visibility::skipCard(b,l,lighting.prevEye)) hit=V();
                else if(lighting.flags&Oriented) {
                    V q=s.cardPoint(d,ray,l.right/l.width,l.up/l.height);
                    hit=s.posterUV(float(l.tile),q.x,q.y);
                    hit.z=q.z;
                } else hit=s.reflectedUV(d,ray,l.width,l.height,float(l.tile));
                float k=ground?1.f:s.detailWeight(m.x);
                float w=hit.z*k*vis*cl::max(radiance.x,cl::max(radiance.y,radiance.z))*
                        s.falloff(d,l.axis,l.reach)*2.55f;
                if(lighting.flags&Layers) {
                    if(w>0) {
                        V detail=atlas.sample(hit)*w;
                        spec+=detail;
                        if(adOnly) *adOnly+=detail*f;
                        if(imageOnly) *imageOnly+=detail*f;
                    }
                }
                else if(w>best) {uv=hit;best=w;}
                h*=1.f-k*.84f;
            }
            spec+=radiance*(h*vis);
            if(adOnly && ad) *adOnly+=radiance*(h*vis)*f;
        }
        if(best>0) spec+=atlas.sample(uv)*best;
        return s.environmentLit(n,ref,m,f,diff,day,sun)+irr*diff+sky+spec*f;
    }
};
float srgb(float x) {return x<.0031308f?x*12.92f:1.055f*powf(x,1.f/2.4f)-.055f;}
#include "NightFilm.inl"
int renderPixels(const char* path,int w,int ss,int k,int policy,View cam,float wet,float day,
                 float exposure,int flags,int mode,float seconds,const View* previous=nullptr,float dt=0);
int render(int argc,char** argv) {
    if(argc!=13 && argc!=15 && argc!=16 && argc!=22) {fprintf(stderr,"render OUTPUT.rgb W sqrtSPP K(0=all) POLICY VIEW WET DAY MASK CARX EXPOSURE [FLAGS SCENE [RGBA | X Y Z YAW PITCH FOV SECONDS]]\n");return 1;}
    int w=atoi(argv[3]),ss=atoi(argv[4]),k=atoi(argv[5]);
    int policy=atoi(argv[6]); View cam=viewAt(atoi(argv[7]));
    float wet=(float)atof(argv[8]),day=(float)atof(argv[9]),car=(float)atof(argv[11]),exposure=(float)atof(argv[12]);
    if(w<16||w>7680||ss<1||ss>8||k<0||k>Slots||policy<0||policy>3) return 1;
    int flags=argc>=15?atoi(argv[13]):-1;
    int mode=argc>=15?atoi(argv[14]):-1;
    float seconds=0;
    if(argc==22) {
        if(mode!=7) return 1;
        cam.eye=V(float(atof(argv[15])),float(atof(argv[16])),float(atof(argv[17])));
        cam.yaw=float(atof(argv[18]));cam.pitch=float(atof(argv[19]));cam.fov=float(atof(argv[20]));
        seconds=float(atof(argv[21]));
        if(!(cam.fov>5 && cam.fov<155 && seconds>=0 && seconds<13)) return 1;
    }
    build(car,day,atoi(argv[10]),flags<0?-1:mode,seconds);cam.init(w);
    if(flags>=0) {
        if(!k) return 1;
        if(argc==16) {
            FILE* input=fopen(argv[15],"rb");
            if(!input) return 1;
            bool ok=fread(atlas.pixels,1,sizeof(atlas.pixels),input)==sizeof(atlas.pixels) && fgetc(input)==EOF;
            fclose(input);
            if(!ok) return 1;
        } else atlas.build();
        if(flags&128) water.build();
        if(mode==7 && argc!=22 && flags>=128 && (flags&127)==127) {
            water.prefilterSlopes();
            prepareStaticNight(cam.eye,k,wet,day,(Strategy)policy,flags&127);
        } else prepare(cam.eye,k,wet,day,(Strategy)policy,flags&127);
    } else if(k) update(cam.eye,k,wet,(Strategy)policy,false);
    return renderPixels(argv[2],w,ss,k,policy,cam,wet,day,exposure,flags,mode,seconds);
}
int renderPixels(const char* path,int w,int ss,int k,int policy,View cam,float wet,float day,
                 float exposure,int flags,int mode,float seconds,const View* previous,float dt) {
    const int h=w*9/16;
    Shader s;
    FILE* file=fopen(path,"wb"); if(!file) return 1;
    const bool film=flags==1023 && mode==7;
    FrameSample* frame=film?filmBuffer<FrameSample>(w*h):nullptr;
    const View center=cam;
    const int exposures=film && previous?ss*ss:1;
    for(int slice=0;slice<exposures;slice++) {
    if(exposures>1) {
        // Finite shutter: each spatial stratum samples the real geometry at
        // a different instant. No blending of adjacent images or camera cuts.
        int j=(slice*(exposures-ss+1)+(ss%2?(ss-1)/2:0))%exposures;
        float t=.42f*((j+.5f)/exposures-.5f);
        cam.eye=lerp(center.eye,previous->eye,-t);
        cam.yaw=lerp(center.yaw,previous->yaw,-t);
        cam.pitch=lerp(center.pitch,previous->pitch,-t);
        cam.fov=lerp(center.fov,previous->fov,-t);
        cam.init(w);
        build(9,day,31,7,seconds+t*dt,true);
    }
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
        V total;
        int first=exposures>1?slice:0,stop=exposures>1?slice+1:ss*ss;
        for(int sample=first;sample<stop;sample++) {
            int a=sample/ss,b=sample%ss;
            Ray r; V d=cam.cast(x+(b+.5f)/ss-.5f*w,.5f*h-y-(a+.5f)/ss,r);
            if(film && a==ss/2 && b==ss/2) {
                auto& pix=frame[y*w+x];
                pix.delta=d*r.t;
                pix.n=(r.hit>=0 && scene.blocks[r.hit].kind<Glow)?r.n:V();
            }
            V val;
            if(r.hit<0) val=mode==7?s.nightSky(d,day):s.skyAt(d,day);
            else {
                const Block& box=scene.blocks[r.hit];
                if(box.kind==Facade) val=s.facadeAt(r.origin+d*r.t,r.n,box.color,day);
                else if(box.kind==Glow) val=atlas.emission(box,r.origin+d*r.t);
                else {
                    Point q;q.init(r,d,wet,day,flags>=128);V spec;
                    if(flags==511) {
                        total+=q.ground?lerp(lerp(V(.018f,.02f,.034f),V(.2f,.08f,.025f),q.profile.y),
                                             V(.044f,.7f,.94f),q.cover):V();
                        continue;
                    }
                    val=flags>=0?q.upgraded(r.hit,-d,r.n,day):q.shade(k?&selected[policy][r.hit]:nullptr,spec);
                }
                val=s.haze(val,d*r.t,day);
            }
            if(flags==511) continue;
            total+=film?val*exposure:s.compressCL(val,exposure);
        }
        total=total/float(ss*ss);
        if(film){frame[y*w+x].hdr+=total;continue;}
        for(int c=0;c<3;c++) fputc((int)(255.f*saturate(srgb(total.at(c)))+.5f),file);
    }
    }
    if(film){filmPrint(frame,w,h,file,center,seconds,wet);free(frame);}
    return fclose(file);
}

struct Metric {
    double error=0,refEnergy=0,kept=0;
    int samples=0;
    void add(V rgb,V ref,V spec,V target) {
        error+=dot(rgb-ref,rgb-ref);samples++;
        refEnergy+=luma(target);kept+=luma(spec);
    }
    void print(const char* name,int k,const char* method) const {
        printf("%s,%d,%s,%d,%.6f,%.4f\n",name,k,method,samples,sqrt(error/(3.*samples)),100.*kept/refEnergy);
    }
};
int benchmark(bool holdout) {
    const char* names[]={"road","marble","glass","iron","stone","total"};
    const char* policies[]={"nearest","centre","footprint","pavement","footprint_no_residual"};
    Shader s;
    printf("surface,k,policy,pixels,rgb_rmse,spec_energy_pct\n");
    for(int k=1;k<=4;k*=2) {
        Metric metrics[6][5]={};
        for(int frame=0;frame<10;frame++) {
            View cam=viewAt(frame%5);
            cam.eye.x+=frame/5*.7f;
            float wet=1.f;
            if(holdout) {
                cam.eye.x+=3.6f;
                cam.eye.y=-cam.eye.y;
                cam.yaw=-cam.yaw+6.f;
                cam.pitch-=4.f;
                wet=frame<5?.55f:1.f;
            }
            cam.init(384);
            build((holdout?15.f:9.f)+frame*.39f,0,31);
            for(int i=0;i<4;i++) update(cam.eye,k,wet,(Strategy)i,false);
            for(int y=0;y<216;y++) for(int x=0;x<384;x++) {
                Ray r; V d=cam.cast(x+.5f-192,108-y-.5f,r);
                if(r.hit<0) continue;
                int kind=scene.blocks[r.hit].kind;
                if(kind>=Glow) continue;
                Point q;q.init(r,d,wet,0);
                V target;
                V ref=s.compressCL(s.haze(q.shade(nullptr,target),d*r.t,0),1);
                for(int m=0;m<5;m++) {
                    V spec;
                    V rgb=s.compressCL(s.haze(q.shade(&selected[m==4?2:m][r.hit],spec,m!=4),d*r.t,0),1);
                    metrics[kind][m].add(rgb,ref,spec,target);
                    metrics[5][m].add(rgb,ref,spec,target);
                }
            }
        }
        for(int i=0;i<6;i++) for(int m=0;m<5;m++) metrics[i][m].print(names[i],k,policies[m]);
    }
    return 0;
}
int cost() {
    build(9,0,31);
    int count=0;
    for(int i=0;i<scene.count;i++) if(scene.blocks[i].kind!=Glow) ++count;
    printf("blocks=%d receivers=%d lights=%d\n",scene.count,count,scene.n);
    volatile int sum=0;
    for(int k=1;k<=4;k*=2) for(int m=0;m<4;m++) {
        const int reps=200;
        update(viewAt(0).eye,k,1,(Strategy)m,false);
        clock_t start=clock();
        for(int i=0;i<reps;i++) {
            update(viewAt(0).eye+V(.005f*i,0,0),k,1,(Strategy)m,true);
            sum+=selected[m][i%count].id[0];
        }
        printf("K=%d policy=%d %.4f ms/update (%d iterations)\n",k,m,1000.*(clock()-start)/CLOCKS_PER_SEC/reps,reps);
    }
    return 0;
}

// Count new identities entering a sorted set. Order-only swaps are irrelevant.
int motionTest() {
    static Selection history[2][Scene::MaxBlocks];
    int added[2]={}, filled[2]={};
    int patches=0;
    for(int t=0;t<90;t++) {
        scene.count=scene.n=0;
        Street(scene,21.f-.22f*t,t/15.f);
        V eye(.055f*t,-.4f+.5f*sinf(.09f*t),1.55f);
        for(int i=0;i<scene.count;i++) {
            const Block& b=scene.blocks[i];
            if(b.kind>=Glow) continue;
            if(t) ++patches;
            for(int j=0;j<2;j++) {
                Selection& last=history[j][i];
                Selection cur=choose(receiver(b,eye),eye,scene.lights,scene.n,2,1,Footprint,
                                     (j&&t)?&last:nullptr);
                for(int slot=0;slot<2;slot++) if(t && cur.id[slot]>=0) {
                    filled[j]++;
                    if(!last.contains(cur.id[slot])) ++added[j];
                }
                last=cur;
            }
        }
    }
    printf("90 updates, %d receiver transitions, K=2\n",patches);
    for(int j=0;j<2;j++) printf("bonus=%d%% new_ids=%d occupied_slots=%d\n",12*j,added[j],filled[j]);
    return 0;
}
#include "UpgradeTests.inl"
#include "V3Tests.inl"
#include "WaterTests.inl"
#include "NightTests.inl"
#include "NightTrack.inl"
#include "StabilityTests.inl"
}
int main(int argc,char** argv) {
    if(argc==3 && !strcmp(argv[1],"stability-cost")) return stabilityCost(argv[2]);
    if(argc==2 && !strcmp(argv[1],"stability-tests")) return stabilityTests();
    if(argc==8 && !strcmp(argv[1],"night-sequence"))
        return nightSequence(argv[2],atoi(argv[3]),atoi(argv[4]),atoi(argv[5]),atoi(argv[6]),atoi(argv[7]));
    if(argc==4 && !strcmp(argv[1],"night-audit")) return nightAudit(argv[2],atoi(argv[3]));
    if(argc>=7 && argc<=9 && !strcmp(argv[1],"gpu")) return gpuExport(argv[2],atoi(argv[3]),atoi(argv[4]),atoi(argv[5]),atoi(argv[6]),argc>=8?atoi(argv[7]):2,argc==9?float(atof(argv[8])):1.f);
    if(argc==2 && !strcmp(argv[1],"v3-tests")) return validateV3();
    if(argc==2 && !strcmp(argv[1],"v4-tests")) return validateWater();
    if(argc==2 && !strcmp(argv[1],"night-tests")) return nightTests();
    if(argc==2 && !strcmp(argv[1],"v3-cost")) return costV3();
    if(argc>1 && !strcmp(argv[1],"test")) return runTests() || featureTests();
    if(argc>1 && !strcmp(argv[1],"edges")) return seams();
    if(argc>1 && !strcmp(argv[1],"upgrade-cost")) return upgradeCost();
    if(argc==3 && !strcmp(argv[1],"atlas")) {
        atlas.build();
        FILE* f=fopen(argv[2],"wb"); if(!f) return 1;
        fwrite(atlas.pixels,1,sizeof(atlas.pixels),f);
        return fclose(f);
    }
    if(argc>1 && !strcmp(argv[1],"bench")) return benchmark(false);
    if(argc>1 && !strcmp(argv[1],"holdout")) return benchmark(true);
    if(argc>1 && !strcmp(argv[1],"motion")) return motionTest();
    if(argc>1 && !strcmp(argv[1],"cost")) return cost();
    if(argc>1 && !strcmp(argv[1],"render")) return render(argc,argv);
    printf("Commands: test | cost | bench | holdout | motion | render | atlas | edges | upgrade-cost | gpu | v3-tests | v3-cost | v4-tests | night-tests\n");return 1;
}
