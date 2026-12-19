// Unit and integration checks. Every pixel here is a ray cast, with no AA,
// no tone mapping and the exact per-light contributions from Point::upgraded.
int validateWater() {
    int checks=0,failed=0;
    auto expect=[&](bool pass,const char* label) {
        checks++;
        if(!pass) {printf("FAIL %s\n",label);++failed;}
    };
    Shader s;
    water.build();
    atlas.build();
    static_assert(sizeof(water.pixels)==262144,"water layout");
    expect(s.waterProfile(1,1,1,0).x==0,"even white override must be dry at zero");
    int nonMonotonic=0,badUnit=0;
    double fraction[3]={};
    float levels[3]={0,.6f,1},maxSeam=0;
    for(int y=0;y<256;y++) for(int x=0;x<256;x++) {
        V p((x+.5f)*.05f-6.4f,(y+.5f)*.05f-6.4f,0);
        Pixel a=waterAt(p,12.8f),b=waterAt(p,1.28f);
        Pixel wrap=waterAt(p+V(-12.8f,12.8f,0),12.8f);
        maxSeam=cl::max(maxSeam,sqrtf(dot(a.rgb-wrap.rgb,a.rgb-wrap.rgb))+fabsf(a.w-wrap.w));
        float prev=0;
        for(int i=0;i<=20;i++) {
            V w=s.waterProfile(a.rgb.x,b.rgb.x,b.w,i*.05f);
            nonMonotonic+=int(!(w.x>=prev && w.x<=1));
            V n=s.waterNormal(a.rgb,b.rgb,w,1);
            badUnit+=int(!(fabsf(dot(n,n)-1)<.00001f && n.z>.95f));
            prev=w.x;
        }
        for(int i=0;i<3;i++) fraction[i]+=s.waterProfile(a.rgb.x,b.rgb.x,b.w,levels[i]).x/65536.;
    }
    printf("tile coverage weighted wet=0/0.6/1: %.6f %.6f %.6f   max_wrap_error=%.8f\n",
           fraction[0],fraction[1],fraction[2],maxSeam);
    expect(!nonMonotonic && !badUnit,"monotone fill and upward unit normals");
    expect(fraction[0]==0 && fraction[1]>.03 && fraction[1]<fraction[2] &&
           fraction[2]>.25 && fraction[2]<.50,"partial fill at maximum wetness");
    expect(maxSeam<.0001f,"repeat across negative coordinates");
    struct Case {int mode,shot,k,flags;float wet;};
    const Case cases[]={{0,5,2,127,0},{0,5,2,127,.6f},{0,5,2,127,1},
                        {0,12,2,127,.6f},{3,8,2,127,1},{4,10,2,127,1},
                        {5,8,2,127,1},{6,8,4,127,1},{1,8,1,127,.6f},{0,5,2,123,1}};
    printf("scene,view,k,flags,wet,ground,no_water,v3_ad_outside,v4_ad_outside,v3_image_outside,v4_image_outside,v4_image_inside,other_changed\n");
    for(auto c:cases) {
        build(9,0,31,c.mode);
        View cam=viewAt(c.shot);cam.init(640);
        prepare(cam.eye,c.k,c.wet,0,Pavement,c.flags);
        int tagErrors=0;
        for(int i=0;i<scene.count;i++) {
            const Block& b=scene.blocks[i]; if(b.kind>=Glow) continue;
            Pixel record[Stride]={};masks.write(record,scene,fx,i,c.k);
            if(b.roadPaint) tagErrors+=record[0].w!=5;
            for(int j=0;j<c.k;j++) {
                int id=fx.rec[i].pick.id[j]; if(id<0) continue;
                auto& l=scene.lights[id];
                tagErrors+=int((record[4+3*j].w<0)!=(l.group==Ad || l.tile>=0));
            }
        }
        expect(!tagErrors,"ad and marking tags survive packing including proxy-only mode");
        int ground=0,dry=0,was=0,now=0,imageWas=0,imageNow=0,inside=0,other=0;
        for(int y=0;y<360;y++) for(int x=0;x<640;x++) {
            Ray r;V d=cam.cast(x+.5f-320,180-y-.5f,r);
            if(r.hit<0 || scene.blocks[r.hit].kind>=Glow) continue;
            Point v3,v4;
            v3.init(r,d,c.wet,0);v4.init(r,d,c.wet,0,true);
            V ad3,ad4,pattern3,pattern4;
            V old=v3.upgraded(r.hit,-d,r.n,0,&ad3,&pattern3);
            V cur=v4.upgraded(r.hit,-d,r.n,0,&ad4,&pattern4);
            if(!v4.ground) {
                other+=int(!(dot(old-cur,old-cur)==0));
                continue;
            }
            ++ground;
            if(v4.cover==0) {
                ++dry;
                was+=int(luma(ad3)>0);
                now+=int(!(dot(ad4,ad4)==0));
                imageWas+=int(luma(pattern3)>0);
                imageNow+=int(!(dot(pattern4,pattern4)==0));
            } else inside+=int(luma(pattern4)>0);
        }
        printf("%d,%d,%d,%d,%.1f,%d,%d,%d,%d,%d,%d,%d,%d\n",c.mode,c.shot,c.k,c.flags,c.wet,
               ground,dry,was,now,imageWas,imageNow,inside,other);
        expect(dry>0 && !now && !imageNow,"no specular sign contribution outside liquid");
        expect(!other,"non-ground receivers are unchanged");
        expect(c.wet>0?dry<ground:dry==ground,"correct dry coverage");
        expect((c.flags&Details) && c.wet>0?inside>0:inside==0,"poster positive/negative control");
    }
    printf("V4: %d checks, %d failures\n",checks,failed);
    return failed?1:0;
}
