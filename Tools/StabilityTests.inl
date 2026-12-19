// CPU/packed equivalence and temporal regressions. These run with no camera
// shutter or lens pass. The stock Night UE layout is static between updates.
int stabilityTests() {
    int checks=0,failures=0;
    auto expect=[&](bool pass,const char* name){
        ++checks;if(!pass){++failures;printf("FAIL %s\n",name);}
    };
    auto updateNight=[&](V eye,int k,bool reset,float dt,bool animate=false){
        fx.update(scene,eye,k,1,0,Pavement,127,reset,true,&tracking,dt,animate);
        masks.update(scene,fx,eye,k,&tracking);
    };
    auto digest=[&](int k) {
        unsigned hash=2166136261u;
        auto add=[&](const void* src,size_t bytes){
            const auto* p=static_cast<const unsigned char*>(src);
            for(size_t j=0;j<bytes;j++) hash=(hash^p[j])*16777619u;
        };
        for(int i=0;i<scene.count;i++) {
            Pixel row[Stride]={}; masks.write(row,scene,fx,i,k);
            add(row,sizeof(row));
        }
        add(fx.field,sizeof(fx.field));
        for(int i=0;i<masks.count;i++) for(int y=0;y<16;y++)
            add(masks.pixels+Visibility::offset(i,0,y),16*4);
        return hash;
    };
    printf("History bytes=%zu  receiver rows=%d texels  GPU history images=0\n",sizeof(tracking),Stride);
    static unsigned char original[sizeof(water.pixels)];
    water.build();memcpy(original,water.pixels,sizeof(original));water.prefilterSlopes();
    int surfaceChanges=0,slopes=0;
    for(int i=0;i<256*256*4;i++) if(water.pixels[i]!=original[i]) {
        if(i%4==0 || i%4==3) surfaceChanges++;
        else slopes++;
    }
    expect(!surfaceChanges && slopes>0,"prefilter preserves all basin and grit texels");
    build(9,0,31,7);
    V start=viewAt(15).eye;
    for(int k=1;k<=4;k*=2) {
        int hz=k==1?15:k==2?24:60;
        float dt=1.f/hz;
        updateNight(start,k,true,dt);
        unsigned first=digest(k);
        expect(!tracking.pending,"initial frame has no stale weights");
        bool ids=true,packOk=true,borders=true;
        int reductions=0;
        for(int f=1;f<=18;f++) {
            V eye=start+V(.072f,.025f,.009f)*float(f);
            updateNight(eye,k,false,dt);
            for(int i=0;i<scene.count;i++) {
                auto& rec=fx.rec[i];
                if(scene.blocks[i].kind>=Glow) continue;
                Pixel row[Stride]={};masks.write(row,scene,fx,i,k);
                for(int j=0;j<Slots;j++) {
                    int id=rec.pick.id[j];
                    if(id<0) continue;
                    ids=ids && id<scene.n && j<k;
                    if(j) ids=ids && rec.pick.id[j-1]>=0;
                    for(int t=0;t<j;t++) ids=ids && rec.pick.id[t]!=id;
                    float gain=rec.gain[j];
                    reductions+=gain>0 && gain<1;
                    V error=row[4+3*j].rgb-scene.lights[id].color*gain;
                    packOk=packOk && gain>=0 && gain<=1 && dot(error,error)<1.e-12f;
                    if(rec.paved) {
                        auto& m=tracking.paving[rec.pavement][j];
                        borders=borders && m.id==id;
                        for(int b=0;b<4;b++) {
                            float x=float(b&1),y=float(b>>1);
                            float hard=masks.fine.sample(i,j,x,y);
                            float actual=masks.sample(i,j,x,y);
                            borders=borders && actual<=hard+.004f &&
                                    fabsf((actual-m.weight(x,y)*hard)*gain)<.0041f;
                        }
                    }
                }
            }
        }
        expect(ids,"IDs in budget, contiguous and unique");
        expect(packOk && reductions>0,"CPU and uploaded light gains match during real handoffs");
        expect(borders,"fractional corner masks match identity, clamp to current thin occluders");
        int count=0;
        while(tracking.pending && count++<4*hz) updateNight(fx.prevEye,k,false,dt);
        expect(!tracking.pending,"static camera settles");
        unsigned parked=digest(k);
        updateNight(fx.prevEye,k,false,dt);
        expect(parked==digest(k) && !tracking.pending,"no drift after stopping");
        updateNight(start,k,true,dt);
        expect(first==digest(k),"camera cut fully clears history");
        printf("K=%d  Hz=%d  fractional slots=%d  settle updates=%d\n",k,hz,reductions,count);
    }
    // Independent corner release, including the frame where a neighbour
    // has acquired an ID but the new emitter weight is still zero.
    tracking.begin(true,0);
    tracking.corners(0,0,2,15);
    tracking.boundary(0,0,1,1,0);
    auto& m=tracking.paving[0][0];
    expect(m.partial && m.weight(1,.5f)==0 && m.weight(.5f,.5f)==1,"zero-gain border stays closed");
    tracking.begin(false,1.f/24);
    tracking.corners(0,0,2,14);
    float x=m.open[0];
    expect(x>0 && x<1 && m.partial,"coarse corner smoothly closes");
    tracking.corners(0,0,5,14);
    expect(m.open[0]==0,"no obsolete visibility on reused slot");
    float a=0;
    for(int i=0;i<256;i++) {
        tracking.begin(false,1.f/60);
        a=tracking.follow(a,80);
    }
    expect(a==80 && !tracking.pending,"bright signal converges in finite time");
    // Test actual car movement with first car stationary, then park it.
    build(9,0,31,7,9,true);updateNight(start,2,true,.04f,true);
    prior=fx;
    build(9,0,31,7,9.75f,true);updateNight(start,2,false,.04f,true);
    expect(tracking.fieldPending && memcmp(prior.field,fx.field,sizeof(fx.field))!=0,"moving second car refreshes lighting");
    for(int i=0;i<120 && tracking.pending;i++)updateNight(start,2,false,.04f);
    prior=fx;
    expect(!tracking.pending,"stopped vehicle drains field history");
    updateNight(start,2,true,.04f,true);
    expect(!memcmp(prior.field,fx.field,sizeof(fx.field)),"parked field converges to current scene");
    // Train cells passing a cycle boundary keep their IDs on screen.
    build(9,0,31,7,103.f/24,true);
    View cam={V(6.6f,-5.5f,1.55f),-17.f,1.f,75.f};cam.init(1280);
    Ray ray;cam.cast(600,208,ray);
    int id=ray.hit;
    V center=id<0?V():scene.blocks[id].center;
    build(9,0,31,7,104.f/24,true);
    expect(id>=0 && fabsf(center.x-34.5f)<2 && fabsf(scene.blocks[id].center.y-center.y-.582f*7.09f/24)<.0001f,
           "visible train part moves by one frame across the loop");
    printf("Stability: %d checks, %d failures\n",checks,failures);
    return failures?1:0;
}

// Same static Night layout and camera track as the UE camera-only update.
// No pixel shading, table packing, UE calls or uploads are timed here.
int stabilityCost(const char* path) {
    FILE* in=fopen(path,"r"); if(!in) return 1;
    static ExposureTrack frames[512];
    ExposureTrack shot;
    int n=0;
    while(n<512 && shot.next(in)) frames[n++]=shot;
    fclose(in);if(!n) return 1;
    build(9,0,31,7);
    printf("round,method,frames,ms_per_update,mean_mask_rows,checksum\n");
    for(int round=0;round<=4;round++) for(int t=0;t<2;t++) {
        bool filtered=(round+t)%2!=0;
        Stability* motion=filtered?&tracking:nullptr;
        unsigned sum=0;
        int rows=0;
        clock_t start=clock();
        for(int i=0;i<n;i++) {
            const ExposureTrack& a=frames[i];
            fx.update(scene,a.cam.eye,2,1,0,Pavement,127,a.cut!=0,true,motion,a.dt);
            masks.update(scene,fx,a.cam.eye,2,motion);
            rows+=masks.dirtyRows;
            sum=sum*33u+unsigned(fx.rec[20].pick.id[0]+1)+unsigned(masks.count);
        }
        double ms=1000.*double(clock()-start)/CLOCKS_PER_SEC/n;
        if(round)printf("%d,%s,%d,%.5f,%.3f,%u\n",round,filtered?"V6":"V5",n,ms,double(rows)/n,sum);
    }
    return 0;
}
