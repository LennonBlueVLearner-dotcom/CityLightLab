// Included in preview.cpp so the metrics run exactly its shading code.
struct EdgeStats {
    double jump=0,square=0,brightness=0,reference=0;
    int along=0,band=0,bin[1001]={};
    void add(V a,V b) {
        V e=a-b;
        float d=sqrtf(dot(e,e)/3.f);
        ++along;jump+=d;
        ++bin[int(saturate(d)*1000+.5f)];
    }
    void error(V a,V ref) {
        square+=dot(a-ref,a-ref);
        brightness+=luma(a);reference+=luma(ref);
        ++band;
    }
    void report(int flags) {
        int p=0,total=0;
        while(p<1000 && total+bin[p]<along*.95) {total+=bin[p];++p;}
        printf("%d,%d,%.7f,%.4f,%d,%.7f,%.4f\n",flags,along,jump/along,p*.001,
            band,sqrt(square/(3.*band)),100.*brightness/reference);
    }
};
Point roadSample(int idx,V p,V eye,float wet) {
    Ray ray;
    ray.origin=eye;ray.hit=idx;ray.n=V(0,0,1);V d=p-eye;ray.t=sqrtf(dot(d,d));
    Point q;q.init(ray,unit(d),wet,0);
    return q;
}
int seams() {
    atlas.build();
    printf("flags,paired_points,mean_rgb_jump,p95_rgb_jump,band_points,band_rgb_rmse,band_luma_pct\n");
    const int opts[]={0,1,6,7};
    Shader shader;
    for(int n:opts) {
        EdgeStats stats;
        for(int frame=0;frame<5;frame++) {
            build(9.f+frame*.7f,0,31,0);
            V eye(.33f*frame,-.4f+frame*.3f,1.55f);
            fx.update(scene,eye,2,1,0,Pavement,n,true);
            auto color=[&](int idx,V p,bool exact) {
                V spec;
                Point q=roadSample(idx,p,eye,1);
                V rgb=exact?q.shade(nullptr,spec):q.upgraded(idx,unit(eye-p),V(0,0,1),0);
                return shader.compressCL(shader.haze(rgb,p-eye,0),1);
            };
            for(int i=0;i<scene.count;i++) {
                const Block& a=scene.blocks[i];
                if(a.kind!=Road) continue;
                for(int j=i+1;j<scene.count;j++) {
                    const Block& b=scene.blocks[j];
                    int tag=contact(a,b);
                    if(!tag) continue;
                    int axisIndex=tag<=2?0:1;
                    int other=1-axisIndex;
                    float start=cl::max((a.center-a.size*.5f).at(other),(b.center-b.size*.5f).at(other));
                    float end=cl::min((a.center+a.size*.5f).at(other),(b.center+b.size*.5f).at(other));
                    V side=axisAt(axisIndex)*((tag&5)?-1.f:1.f);
                    int count=int((end-start)*24.f+.5f);
                    for(int sample=0;sample<count;sample++) {
                        V p=axisAt(axisIndex)*a.center.at(axisIndex)+side*(.5f*a.size.at(axisIndex))+
                            axisAt(other)*lerp(start,end,(sample+.5f)/count);
                        if(p.x<eye.x+1.f || p.x>eye.x+24.f || fabsf(p.y-eye.y)>.81f*(p.x-eye.x)) continue;
                        stats.add(color(i,p,false),color(j,p,false));
                        if(n<2) for(int sign=-1;sign<=1;sign+=2) {
                            V q=p+side*(.12f*sign);
                            stats.error(color(sign<0?i:j,q,false),color(i,q,true));
                        }
                    }
                }
            }
        }
        if(n<2) stats.report(n);
        else printf("%d,%d,%.7f,,0,,\n",n,stats.along,stats.jump/stats.along);
    }
    return 0;
}
Upgrade full;
int featureTests() {
    int fails=0,num=0;
    auto check=[&](bool v,const char* what) {++num;if(!v) { ++fails;printf("FAIL %s\n",what); }};
    Shader s;
    V eye(0,-.4f,1.55f),n(0,0,1);
    for(int mask=0;mask<16;++mask) {
        bool ok=true;
        for(int t=0;t<4;t++)
            ok=ok && s.sharedWeight(float(mask),float(t%2),float(t/2))==float((mask>>t)&1);
        check(ok,"bilinear mask corners");
    }
    check(fabsf(s.sharedWeight(4,.25f,.8f)-.6f)<1.e-5f,"interior shadow weight");
    atlas.build();
    build(9,0,31,0);
    fx.update(scene,eye,2,1,0,Pavement,7,true);
    printf("V2 street: blocks=%d lamps=%d paved=%d blockers=%d\n",scene.count,scene.n,fx.numPaved,fx.occ.count);
    check(!fx.occ.overflow && scene.n==64 && fx.numPaved>100,"scene limits");
    check(fx.occ.visibility(V(8,-1.92f,.65f),V(15,-1.92f,.65f))==0,"car casts");
    check(fx.occ.visibility(V(11,-6.705f,5.41f),V(13.44f,-6.705f,5.41f))==1,"panel front");
    check(fx.occ.visibility(V(16,-6.705f,5.41f),V(13.44f,-6.705f,5.41f))==0,"panel back");
    int cards=0;
    for(int i=0;i<scene.n;i++) {
        const Light& l=scene.lights[i]; if(l.tile<0) continue;
        ++cards;
        float scale=eye.z/(eye.z+l.center.z);
        V p=lerp(eye,V(l.center.x,l.center.y,-l.center.z),scale);
        V uv=s.reflectedUV(l.center-p,s.mirrorDir(n,unit(eye-p)),l.width,l.height,float(l.tile));
        V expect=s.posterUV(float(l.tile),.5f,.5f);
        check(dot(uv-expect,uv-expect)<.000001f,"mirror targets correct tile");
    }
    check(cards==8,"8 individual displays");
    // Original first two signs. Count ideal planar mirror points where the
    // corresponding proxy is present, before occlusion or roughness weighting.
    for(int budget=1;budget<=2;budget++) {
        full.update(scene,eye,budget,1,0,Pavement,7,true);
        int covered=0,total=0;
        for(int i=0;i<scene.n;i++) {
            const Light& l=scene.lights[i];
            if(l.tile<0 || l.tile>1) continue;
            for(int y=0;y<16;y++) for(int z=0;z<16;z++) {
                V q=l.center+V(0,((y+.5f)/16-.5f)*l.width,((z+.5f)/16-.5f)*l.height);
                q.z=-q.z;
                V p=lerp(eye,q,eye.z/(eye.z-q.z));
                for(int j=0;j<scene.count;j++) {
                    const Block& b=scene.blocks[j];
                    if(b.kind!=Road || fabsf(b.center.x-p.x)>b.size.x*.5f ||
                       fabsf(b.center.y-p.y)>b.size.y*.5f) continue;
                    if(full.rec[j].pick.contains(i)) ++covered;
                    ++total;
                    break;
                }
            }
        }
        printf("K=%d mirror points with selected proxy: %d/%d\n",budget,covered,total);
        check(total==512 && covered>=490,"nearby poster coverage");
    }
    for(int i=0;i<16;i++) {
        V uv=s.posterUV(float(16+i/8),((i%4)+.5f)/4.f,((i/4)%2+.5f)/2.f);
        V expect=s.posterUV(float(i),.5f,.5f);
        check(dot(uv-expect,uv-expect)<.000001f,"grouped tile center");
        bool valid=true;V lo(1,1,1),hi;
        for(int v=0;v<=50;v++) for(int u=0;u<=50;u++) {
            V xy=s.posterUV(float(i),u/50.f,v/50.f);
            valid=valid && int(xy.x*4)==i%4 && int(xy.y*4)==i/4;
            V c=atlas.sample(xy);lo=vmin(lo,c);hi=vmax(hi,c);
        }
        check(valid && dot(hi-lo,hi-lo)>.5f,"gutter & contrast");
    }
    check(fx.fieldDirty,"first field");
    fx.update(scene,eye+V(1,0,0),2,1,0,Pavement,7,false);
    check(!fx.fieldDirty,"camera reuses field");
    build(16,0,31,0);
    fx.update(scene,eye,2,1,0,Pavement,7,false);
    check(fx.fieldDirty && fx.occ.visibility(V(8,-1.92f,.65f),V(15,-1.92f,.65f))==1,"car moves away");
    // Verify the incremental mask against an uncached update with identical history.
    const float steps[]={15.9f,9.f,1.f,-4.f,26.f};
    for(float x : steps) {
        full=fx;
        build(x,0,31,0);
        fx.update(scene,eye,2,1,0,Pavement,7,false);
        full.update(scene,eye,2,1,0,Pavement,7,false,false);
        bool same=true;
        for(int i=0;i<scene.count;i++) if(scene.blocks[i].kind<Glow) {
            const auto& a=fx.rec[i]; const auto& b=full.rec[i];
            same=same && a.sunlight==b.sunlight && dot(a.pick.residual-b.pick.residual,a.pick.residual-b.pick.residual)<1.e-8f;
            for(int j=0;j<2;j++) same=same && a.pick.id[j]==b.pick.id[j] && a.bits[j]==b.bits[j];
        }
        for(int i=0;i<FieldW*FieldH;i++) {
            V delta=fx.field[i].rgb-full.field[i].rgb;
            same=same && dot(delta,delta)<1.e-9f && fx.field[i].w==full.field[i].w;
        }
        check(same,"car cache reproduces full rebuild");
    }
    for(int k=1;k<=4;k*=2) {
        bool bounds=true;
        for(int features=0;features<8;features++) {
            fx.update(scene,eye,k,.97f,0,Pavement,features,true);
            for(int i=0;i<scene.count;i++) {
                Pixel tex[Stride+1];tex[Stride].w=-1234;
                fx.write(tex,scene,i,k);
                bounds=bounds && tex[Stride].w==-1234;
                if(scene.blocks[i].kind>=Glow) continue;
                for(int j=0;j<k;j++) {
                    float mask=tex[4+3*j].w;
                    bounds=bounds && mask>=0 && mask<=255 && mask==floorf(mask);
                }
            }
        }
        check(bounds,"stride, mask and K");
    }
    build(9,0,31,1);
    fx.update(scene,eye,2,1,0,Pavement,7,true);
    check(scene.n==2 && scene.lights[0].tile==16 && scene.lights[1].tile==17,"gallery budget");
    build(9,0,31,2);
    fx.update(scene,eye,2,1,0,Pavement,7,true);
    check(fx.occ.visibility(V(3,-1.7f,0),V(15,-1.7f,3.64f))==0,"screen shadow");
    check(fx.occ.visibility(V(3,2.f,0),V(15,2.f,3.64f))==1,"beside screen");
    build(9,0,0,1);
    fx.update(scene,eye,2,1,0,Pavement,7,true);
    check(luma(scene.lights[0].color)==0 && fx.rec[0].pick.id[0]<0,"sign switch");
    printf("Upgrade: %d checks, %d failures\n",num,fails);
    return fails?1:0;
}
int upgradeCost() {
    printf("scenario,flags,trial,ms_per_update\n");
    const int modes[]={0,7};
    const int reps=100;
    volatile int sink=0;
    for(int trial=0;trial<5;trial++) for(int motion=0;motion<2;motion++) for(int m:modes) {
        int flags=trial%2?7-m:m;
        build(9,0,31,0);
        V eye(0,-.4f,1.55f);
        fx.update(scene,eye,2,1,0,Pavement,flags,true);
        clock_t t=clock();
        for(int step=0;step<reps;step++) {
            if(motion) {
                scene.n=scene.count=0;
                upgradedStreet(scene,18.f-.12f*step,0,false);
            }
            fx.update(scene,eye+V(motion?0.f:.015f*step,0,0),2,1,0,Pavement,flags,false);
            sink+=fx.rec[step].pick.id[0];
        }
        printf("%s,%d,%d,%.4f\n",motion?"car":"camera",flags,trial+1,1000.*(clock()-t)/CLOCKS_PER_SEC/reps);
    }
    return 0;
}
