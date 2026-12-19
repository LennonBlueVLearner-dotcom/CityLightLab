// Geometry and material regression for the large UE layout. No film pass.
int nightTests() {
    int checks=0,fail=0;
    auto check=[&](bool ok,const char* label){++checks;if(!ok){++fail;printf("FAIL %s\n",label);}};
    atlas.build();water.build();water.prefilterSlopes();
    build(9,0,31,7);
    int count=scene.count,num=scene.n,rotated=0,panels=0,facades=0,invalid=0;
    for(int i=0;i<count;i++) {
        const auto& o=scene.blocks[i];
        rotated+=o.rotated;
        panels+=o.tile>=0;
        facades+=o.kind==Facade;
        if(!(o.size.x>0 && o.size.y>0 && o.size.z>0)) {printf("bad extent %d\n",i);++invalid;}
        if(o.oriented()) {
            bool basis=fabsf(dot(o.right,o.up))<.0001f && fabsf(dot(o.right,o.right)-1)<.0001f &&
                       fabsf(dot(o.up,o.up)-1)<.0001f;
            if(!basis) {printf("bad basis %d\n",i);++invalid;}
            V axisX=crossV(o.right,o.up);
            Rect rect=receiver(o,o.center+axisX*(2.f*o.size.x));
            if(dot(rect.n,axisX)<.9999f) {printf("bad proxy %d\n",i);++invalid;}
        }
    }
    printf("blocks=%d, oriented_solids_and_trim=%d, signs=%d, facade_boxes=%d, light_proxies=%d, hulls=%d\n",
           count,rotated,panels,facades,num,scene.hullCount);
    check(count+5<=Scene::MaxBlocks && num<=Scene::MaxLights && !scene.overflow,"UE capacity including sky");
    check(rotated>200 && panels==10 && facades>0 && !invalid,"positive extents and orthogonal frames");
    printf("view,k,wet,paved_tiles,fine_tiles,ground,sign_image_hits,no_water,ad_outside\n");
    for(int shot=0;shot<NightViewCount;shot++) {
        View cam=viewAt(14+shot);cam.init(320);
        for(int pass=0;pass<4;pass++) {
            int k=pass==0?1:(pass==3?4:2);
            float wet=pass==1?0.f:1.f;
            prepareStaticNight(cam.eye,k,wet,0,Pavement,127);
            check(fx.occ.count==scene.hullCount && !fx.occ.overflow && !masks.fine.overflow &&
                  masks.count<=256 && fx.numPaved<=256,"mask and proxy bounds");
            int seen=0,dry=0,leak=0,posters=0;
            bool finite=true;
            for(int y=0;y<180;y++) for(int x=0;x<320;x++) {
                Ray r;V dir=cam.cast(x+.5f-160,90-y-.5f,r);
                if(r.hit<0 || scene.blocks[r.hit].kind>=Glow) continue;
                Point q;q.init(r,dir,wet,0,true);
                V ad,poster;
                V color=q.upgraded(r.hit,-dir,r.n,0,&ad,&poster);
                finite=finite && dot(color,color)<1.e10f;
                if(!q.ground) continue;
                ++seen;posters+=int(luma(poster)>0);
                if(q.cover==0) {dry++;leak+=int(dot(ad,ad)>0);}
            }
            printf("%d,%d,%.1f,%d,%d,%d,%d,%d,%d\n",14+shot,k,wet,fx.numPaved,masks.fine.count,seen,posters,dry,leak);
            check(finite && !leak && (wet>0 || dry==seen),"finite color and no dry sign reflections");
            if(shot<2 && pass==2) check(posters>120 && dry>0,"wet poster images and dry gaps");
        }
    }
    for(int i=1;i<=12;i++) {
        build(9,0,31,7,i-.02f);
        check(scene.count==count && scene.n==num && !scene.overflow,"constant camera-track topology");
    }
    printf("Night: %d checks, %d failures\n",checks,fail);
    return fail?1:0;
}
