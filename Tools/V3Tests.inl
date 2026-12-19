// Export the same first-hit geometry to every candidate, in local metres.
// The Python D3D11 harness converts the light and paving tables to half.
int gpuExport(const char* folder,int w,int shot,int mode,int flags,int k,float wet) {
    if(w<64 || w>4096 || mode<0 || mode>7 || (k!=1 && k!=2 && k!=4) ||
       (flags!=7 && flags!=63 && flags!=127)) return 1;
    int h=w*9/16;
    View cam=viewAt(shot); cam.init(w);
    build(9,0,31,mode);atlas.build();
    if(mode==7 && flags==127) {
        // Same first-frame light priority and packed visibility as Night V4.
        prepareStaticNight(cam.eye,k,wet,0,Pavement,flags);
    } else prepare(cam.eye,k,wet,0,Pavement,flags);
    static Pixel table[64*1024];
    static_assert(sizeof(Pixel)==16,"GPU layout");
    for(int i=0;i<scene.count;i++) {
        if(flags==7) fx.write(table+i*Stride,scene,i,k);
        else masks.write(table+i*Stride,scene,fx,i,k);
    }
    auto openFile=[&](const char* name) {
        char path[2048];
        if(snprintf(path,sizeof(path),"%s/%s",folder,name)>=int(sizeof(path))) exit(2);
        FILE* file=fopen(path,"wb");
        if(!file) {fprintf(stderr,"Cannot open %s\n",path);exit(2);}
        return file;
    };
    auto dump=[&](const char* name,const void* data,size_t bytes) {
        FILE* f=openFile(name);
        if(fwrite(data,1,bytes,f)!=bytes || fclose(f)) exit(2);
    };
    dump("table.bin",table,sizeof(table));
    dump("field.bin",fx.field,sizeof(fx.field));
    dump("fine.bin",masks.pixels,sizeof(masks.pixels));
    dump("atlas.bin",atlas.pixels,sizeof(atlas.pixels));
    water.build();
    if(mode==7 && flags==127) water.prefilterSlopes();
    dump("water.bin",water.pixels,sizeof(water.pixels));
    FILE* file=openFile("eye.txt");
    fprintf(file,"%.8f %.8f %.8f\n",cam.eye.x,cam.eye.y,cam.eye.z);
    fclose(file);
    file=openFile("pixels.bin");
    int visible=0;
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
        Ray r;V d=cam.cast(x+.5f-.5f*w,.5f*h-y-.5f,r);
        bool hit=r.hit>=0 && scene.blocks[r.hit].kind<Glow;
        Pixel data[2]={{hit?r.origin+d*r.t:V(),hit?float(r.hit):-1.f},{r.n,0}};
        visible+=int(hit);
        if(fwrite(data,sizeof(data),1,file)!=1) exit(2);
    }
    printf("Scene %d flags %d, %d receivers visible, %d tiles (%d fine)\n",mode,flags,visible,
           masks.count,masks.fine.count);
    return fclose(file);
}

// Reference: independent slab intersections on open segments, not the
// projected scanlines used by the mask builder.
bool blockedBy(V p,V q,const Block& b) {
    float a=.00001f,z=.99999f;
    for(int i=0;i<3;i++) {
        float d=q.at(i)-p.at(i), c=b.center.at(i)-p.at(i),h=.5f*b.size.at(i);
        if(fabsf(d)<1.e-8f) {if(fabsf(c)>h) return false; continue;}
        float x=(c-h)/d,y=(c+h)/d;
        a=cl::max(a,cl::min(x,y));z=cl::min(z,cl::max(x,y));
    }
    return a<z;
}
int validateV3() {
    int checks=0,fail=0;
    auto test=[&](bool ok,const char* name){checks++;if(!ok){printf("FAIL %s\n",name);fail++;}};
    Shader s;
    V eye(0,0,1.55f);
    atlas.build();
    // Cover 360 degrees, arbitrary tilts and rolls, both sides and grazing rays.
    int poses=0; float worst=0;
    for(int a=0;a<16;a++) for(int b=-4;b<=4;b++) for(int c=0;c<6;c++) {
        scene.n=scene.count=0;
        addPanel(scene,V(3,1,2),3,4,0,V(1,1,1),22.5f*a,22.5f*b,c*60.f);
        const auto& l=scene.lights[0];
        V n=crossV(l.right,l.up), d=n*5.f+l.right*.42f;
        bool ok=dot(n,n)>.9999f;
        for(int y=0;y<3;y++) for(int x=0;x<3;x++) {
            float u=.07f+.43f*x,v=.07f+.43f*y;
            V dir=unit(d+l.right*((u-.5f)*l.width)+l.up*((.5f-v)*l.height));
            V q=s.cardPoint(d,dir,l.right/l.width,l.up/l.height);
            worst=cl::max(worst,cl::max(fabsf(q.x-u),fabsf(q.y-v)));
            ok=ok && q.z>.999f && s.cardPoint(-d,-dir,l.right/l.width,l.up/l.height).z==0;
        }
        test(ok,"orientation, UV, backface");poses++;
    }
    printf("poses=%d samples=%d max_uv_error=%.8f\n",poses,poses*9,worst);
    test(worst<.00001f,"pose precision");
    for(int mode=0;mode<7;mode++) {
        build(9,0,31,mode);
        for(int budget=1;budget<=4;budget*=2) {
            prepare(eye,budget,1,0,Pavement,127);
            bool ok=!scene.overflow && !masks.fine.overflow && masks.count<=256 &&
                    fx.numPaved>0 && fx.numPaved<=256;
            for(int i=0;i<scene.count;i++) {
                Pixel p[Stride+1]={};p[Stride].w=-999;
                masks.write(p,scene,fx,i,budget);
                ok=ok && p[Stride].w==-999;
                if(scene.blocks[i].kind>=Glow || !fx.rec[i].paved) continue;
                if(masks.tile[i]>=0) ok=ok && p[0].w==-1.f-2*masks.tile[i]-scene.blocks[i].kind;
                for(int j=0;j<budget;j++) if(fx.rec[i].pick.id[j]>=0) {
                    for(int t=0;t<5;t++) {
                        float x=(3*t+2)/15.f,y=(15-2*t)/15.f;
                        float a=masks.sample(i,j,x,y);
                        float ref=masks.fine.sample(i,j,x,y)*s.sharedWeight(float(fx.rec[i].bits[j]),x,y);
                        ok=ok && fabsf(a-ref)<.0041f;
                    }
                }
            }
            test(ok,"packed table, tile coverage and channel addressing");
        }
    }
    build(9,0,31,6);prepare(eye,4,1,0,Pavement,127);
    int four=0;
    for(int n=0;n<fx.numPaved;n++) {
        int i=fx.paved[n];const auto& b=scene.blocks[i];
        Pixel table[Stride]={};masks.write(table,scene,fx,i,4);
        for(int y=0;y<64;y++) for(int x=0;x<64;x++) {
            float u=(x+.5f)/64,v=(y+.5f)/64;
            V p=b.center+V((u-.5f)*b.size.x,(v-.5f)*b.size.y,.5f*b.size.z);
            int hits=0;
            for(int j=0;j<4;j++) {
                const auto& pos=table[2+j*3]; if(pos.w>=0 || pos.w<-18) continue;
                V right=table[3+j*3].rgb,up;
                if(j<2) up=table[14+j].rgb;
                else {
                    int id=int(right.x)+64*int(right.y);
                    if(id<0||id>=scene.count||scene.blocks[id].tile!=int(-pos.w-1)) continue;
                    Pixel emitter[Stride]={};masks.write(emitter,scene,fx,id,4);
                    right=emitter[2].rgb;up=emitter[3].rgb;
                }
                if(s.cardPoint(pos.rgb-p,p-V(0,0,-eye.z),right,up).z>.99f &&
                   masks.sample(i,j,u,v)>.05f) hits++;
            }
            if(hits==4) four++;
        }
    }
    printf("K4 packed projection, four simultaneous layers at %d sample points\n",four);
    test(four>0,"four-layer packed projection");
    const int featureSets[]={7,63,127};
    for(int flags:featureSets) {
        build(9,0,31,5);prepare(eye,2,1,0,Pavement,flags);
        double sum[2]={};int count[2]={};
        int poles[64],np=0;
        for(int i=0;i<scene.count;i++) if(scene.blocks[i].fine && np<64) poles[np++]=i;
        for(int a=0;a<fx.numPaved;a++) {
            int i=fx.paved[a];const auto& r=fx.rec[i];const Block& b=scene.blocks[i];
            for(int y=0;y<64;y++) for(int x=0;x<64;x++) {
                float u=(x+.5f)/64,v=(y+.5f)/64;
                V p=b.center+V((u-.5f)*b.size.x,(v-.5f)*b.size.y,.5f*b.size.z);
                V dir=p-V(0,0,-eye.z);
                for(int j=0;j<2 && r.pick.id[j]>=0;j++) {
                    const Light& l=scene.lights[r.pick.id[j]];
                    V hit=s.cardPoint(l.center-p,dir,l.right/l.width,l.up/l.height);
                    if(hit.z<.99f) continue;
                    V q=l.center+l.right*((hit.x-.5f)*l.width)+l.up*((.5f-hit.y)*l.height);
                    bool shadow=false;
                    for(int k=0;k<np;k++) if(blockedBy(p,q,scene.blocks[poles[k]])) {shadow=true;break;}
                    float weight=masks.sample(i,j,u,v);
                    if(!(flags&Cached)) weight*=s.sharedWeight(float(r.bits[j]),u,v);
                    sum[shadow]+=weight;count[shadow]++;
                }
            }
        }
        printf("rail flags=%d covered=%d open=%d leak=%.6f open_visibility=%.6f\n",flags,
               count[1],count[0],sum[1]/count[1],sum[0]/count[0]);
        test(count[1]>500 && count[0]>5000 && (flags==7 || (sum[1]<.55*count[1] && sum[0]>.90*count[0])),
             "thin blockers suppress covered paths while keeping open paths");
    }
    for(int flags:featureSets) {
        build(9,0,31,4);prepare(eye,2,1,0,Pavement,flags);
        int common=0,both=0;
        for(int n=0;n<fx.numPaved;n++) {
            int i=fx.paved[n];const auto& b=scene.blocks[i];const auto& r=fx.rec[i];
            for(int y=0;y<64;y++) for(int x=0;x<64;x++) {
                float u=(x+.5f)/64,v=(y+.5f)/64;
                V p=b.center+V((u-.5f)*b.size.x,(v-.5f)*b.size.y,.5f*b.size.z);
                int hits=0,kept=0;
                for(int id=0;id<scene.n;id++) {
                    const Light& l=scene.lights[id];
                    V uv=s.cardPoint(l.center-p,p-V(0,0,-eye.z),l.right/l.width,l.up/l.height);
                    if(uv.z<.99f) continue;
                    hits++;
                    for(int j=0;j<2;j++) if(r.pick.id[j]==id && (!(flags&Cached) || !Visibility::skipCard(b,l,eye))) {
                        float vis=masks.sample(i,j,u,v);
                        if(!(flags&Cached)) vis*=s.sharedWeight(float(r.bits[j]),u,v);
                        if(vis>.05f) kept++;
                    }
                }
                if(hits==2) {common++;if(kept==2 && (flags&Layers)) both++;}
            }
        }
        printf("overlap flags=%d two_active=%d/%d\n",flags,both,common);
        test(common>100 && (flags==7?both==0:both>.9*common),"two layers");
    }
    printf("V3: %d checks, %d failures\n",checks,fail);
    return fail?1:0;
}
int costV3() {
    // Only the moving car includes regeneration. No UE conversions/uploads.
    printf("scene,motion,flags,trial,ms_per_update,mean_mask_bytes\n");
    const int flags[]={7,63,127},modes[]={0,0,5};
    volatile float sink=0;
    for(int t=0;t<6;t++) for(int m=0;m<3;m++) for(int n=0;n<3;n++) {
        int f=flags[(t+n)%3],sceneId=modes[m];
        build(9,0,31,sceneId);
        V eye(0,sceneId==0?-.4f:0,1.55f);
        prepare(eye,2,1,0,Pavement,f);
        int bytes=0,steps=96;
        clock_t start=clock();
        for(int step=0;step<steps;step++) {
            if(m==1) {
                scene.n=scene.count=0;
                upgradedStreet(scene,18.f-.12f*step,0,false);
            }
            V e=eye+V(m==1?0:.015f*step,0,0);
            fx.update(scene,e,2,1,0,Pavement,f,false);
            if(f!=7) {
                masks.update(scene,fx,e,2);
                bytes+=masks.dirtyRows*1024;
            }
            for(int i=0;i<scene.count;i++) if(scene.blocks[i].kind<Glow) {
                Pixel p[Stride]={};
                if(f==7) fx.write(p,scene,i,2);
                else masks.write(p,scene,fx,i,2);
                sink+=p[0].w+p[2].w+p[14].w+p[15].w+p[5].w;
            }
        }
        printf("%d,%s,%d,%d,%.6f,%d\n",sceneId,m==1?"car":"eye",f,t+1,
               1000.*(clock()-start)/CLOCKS_PER_SEC/steps,bytes/steps);
    }
    return 0;
}
