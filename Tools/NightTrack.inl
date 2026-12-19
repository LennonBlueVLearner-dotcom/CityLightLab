#include <stdio.h>
// Input rows start with a shot reset marker. Compare today's visible hits,
// viewpoint, normals, water and light poses twice. Only the lighting tables
// and masks change between the two evaluations.
struct ExposureTrack {
    View cam{},previous{};
    float t=0,dt=0;
    int frame=-1,cut=1;
    bool next(FILE* in) {
        float prev=t;
        previous=cam;
        if(fscanf(in,"%d%f%f%f%f%f%f%f",&cut,&t,&cam.eye.x,&cam.eye.y,&cam.eye.z,&cam.yaw,&cam.pitch,&cam.fov)!=8) return false;
        dt=t-prev;++frame;
        if(frame==0) cut=1;
        return true;
    }
};
Upgrade prior;
Visibility old;
void prepareNight(const ExposureTrack& shot,bool stable) {
    build(9,0,31,7,shot.t,stable);
    V eye=shot.cam.eye;
    if(stable) {
        fx.update(scene,eye,2,1,0,Pavement,127,shot.cut!=0,true,&tracking,shot.dt,true);
        masks.update(scene,fx,eye,2,&tracking);
    } else prepare(eye,2,1,0,Pavement,127);
}
// Worker ranges can start anywhere. Only replay the lighting updates back to
// the last camera cut, never feed encoded video or pixel history to a worker.
int nightSequence(const char* path,int first,int last,int start,int width,int ss) {
    if(start<0 || first<start || first>=last || width<32 || width%32 ||
       width>7680 || ss<1 || ss>8) return 1;
    FILE* in=fopen(path,"r");if(!in) return 1;
    atlas.build();water.build();water.prefilterSlopes();
    ExposureTrack shot;
    while(shot.next(in)) {
        if(shot.frame<start) continue;
        if(start==shot.frame && !shot.cut) break;
        prepareNight(shot,true);
        if(shot.frame<first) continue;
        char filename[48];
        snprintf(filename,sizeof(filename),"%04d.rgb",shot.frame);
        shot.cam.init(width);
        if(renderPixels(filename,width,ss,2,Pavement,shot.cam,1,0,1,1023,7,shot.t,
                        shot.cut?nullptr:&shot.previous,shot.dt)) break;
        if(shot.frame+1==last) {fclose(in);return 0;}
    }
    fclose(in);return 1;
}
int nightAudit(const char* path,int mode) {
    FILE* in=fopen(path,"r");if(!in) return 1;
    ExposureTrack shot;
    atlas.build();water.build();
    if(mode) water.prefilterSlopes();
    constexpr int width=384,height=216;
    printf("frame,group,samples,over32,over64,max_jump,mean_jump,worst_block,worst_over32,old_ids,ids,old_bits,bits,old_face,face,leaks,images\n");
    while(shot.next(in)) {
        auto& cam=shot.cam;cam.init(width);
        if(mode<0) return 1;
        prepareNight(shot,mode!=0);
        if(!shot.cut) {
            struct Stats {
                int count=0,mid=0,large=0,leaks=0,images=0;
                float peak=0;
                double sum=0;
                int blocks[Scene::MaxBlocks]={};
            } groups[3];
            Shader s;
            for(int y=0;y<height;y++) for(int x=0;x<width;x++) {
                Ray r; V d=cam.cast(x+.5f-.5f*width,.5f*height-y-.5f,r);
                int i=r.hit;
                if(i<0 || scene.blocks[i].kind>=Glow) continue;
                Point q;q.init(r,d,1,0,true);
                auto& g=groups[!q.ground?2:q.cover==0?1:0];
                V ad,im;
                V a=q.upgraded(i,-d,r.n,0,nullptr,nullptr,prior,old);
                V b=q.upgraded(i,-d,r.n,0,&ad,&im);
                g.images+=luma(im)>0;
                g.leaks+=q.ground && q.cover==0 && dot(ad,ad)>0;
                V u=s.compressCL(s.haze(a,d*r.t,0),1);
                V v=s.compressCL(s.haze(b,d*r.t,0),1);
                float change=0;
                for(int c=0;c<3;c++)change=cl::max(change,255.f*fabsf(srgb(u.at(c))-srgb(v.at(c))));
                g.count++;g.sum+=change;g.peak=cl::max(g.peak,change);
                if(change>32) {++g.mid;++g.blocks[i];}
                if(change>64) ++g.large;
            }
            for(int k=0;k<3;k++) {
                auto& g=groups[k]; int i=0;
                for(int j=1;j<scene.count;j++)if(g.blocks[j]>g.blocks[i])i=j;
                const auto& a=prior.rec[i];const auto& b=fx.rec[i];
                printf("%d,%s,%d,%d,%d,%.2f,%.5f,%d,%d,%d|%d,%d|%d,%d|%d,%d|%d,%d,%d,%d,%d\n",
                    shot.frame,k==0?"water":k==1?"dry":"object",g.count,g.mid,g.large,g.peak,g.count?g.sum/g.count:0,
                    g.mid?i:-1,g.blocks[i],a.pick.id[0],a.pick.id[1],b.pick.id[0],b.pick.id[1],a.bits[0],a.bits[1],b.bits[0],b.bits[1],
                    a.face,b.face,g.leaks,g.images);
            }
        }
        prior=fx;old=masks;
    }
    fclose(in);
    return shot.frame>0?0:1;
}
