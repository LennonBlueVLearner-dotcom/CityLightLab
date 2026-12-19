// Optional lens pass for offline, full-float prints only. No extra scene
// lighting, secondary reflection rays or edits to the game's V4 shaders.
struct FrameSample { V hdr,delta,n; };
template<class T> T* filmBuffer(int count) {
    // The tiny C-runtime-only Zig build does not link a C++ allocator.
    T* data=static_cast<T*>(malloc(sizeof(T)*size_t(count)));
    if(!data) {fprintf(stderr,"Frame buffer allocation failed\n");exit(1);}
    for(int i=0;i<count;i++) data[i]=T{};
    return data;
}

V mirrorBlur(V* a,int w,int h,int x,int y) {
    return a[(y<0?0:y>=h?h-1:y)*w+(x<0?0:x>=w?w-1:x)];
}
void drizzle(FrameSample* frame,int w,int h,const View& cam,float seconds,float wet) {
    // Fixed world-space drops, 1/72 s shutter. Test against first-hit depth.
    V axisZ=unit(cam.forward);
    float focal=sqrtf(dot(cam.forward,cam.forward));
    unsigned rng=517973;
    auto rand01=[&]() {
        rng=1664525u*rng+1013904223u;
        return (rng>>8)*(1.f/16777216.f);
    };
    for(int i=0;i<16840 && wet>.01f;i++) {
        float x=-4+rand01()*39.f+.53f*seconds;
        float y=-9+18.f*rand01()-.37f*seconds;
        float v=4.f+3.5f*rand01();
        float z=23.f*frac(rand01()-seconds*v/23.f);
        float a=rand01();
        V p=V(x,y,z)-cam.eye;
        float depth=dot(p,axisZ);
        if(depth<1.2f||depth>29 || abs(y)>7.3f)continue;
        float px=.5f*w+dot(p,cam.right)*focal/depth;
        float py=.5f*h-dot(p,cam.up)*focal/depth;
        float span=focal*v/(depth*72.f);
        if(px<0||px>=w||py>=h||py+span<0)continue;
        float energy=(.015f+.2f*a*a)*saturate((26-depth)/23)*saturate((depth-1.2f)/3)*wet;
        V tint=lerp(V(.27f,.76f,1.f),V(1,.33f,.52f),saturate(.5f+y*.22f));
        float du=(-.37f-.53f*(px-w*.5f)/focal)/v;
        for(int j=int(py);j<=int(py+span);j++) {
            float t=(j+.5f-py)/span;
            float u=px+du*t*span;
            if(j<0||j>=h||u<0||u>=w-1||t<0||t>=1) continue;
            int idx=j*w+int(u);
            float profile=4.f*t*(1.f-t);
            for(int c=0;c<2;c++) {
                auto& dst=frame[idx+c];
                if(dot(dst.delta,axisZ)>depth)
                    dst.hdr+=tint*(energy*profile*(1.f-abs(u-int(u)-c)));
            }
        }
    }
}
void filmPrint(FrameSample* frame,int w,int h,FILE* file,const View& cam,float seconds,float wet) {
    drizzle(frame,w,h,cam,seconds,wet);
    V* glow=filmBuffer<V>(w*h);
    V* a=filmBuffer<V>(w*h);
    V* b=filmBuffer<V>(w*h);
    for(int y=0;y<h;y++) for(int x=0;x<w;x++){
        int i=y*w+x;
        FrameSample& px=frame[i];
        V rgb=px.hdr;
        float dist=sqrtf(dot(px.delta,px.delta));
        // Contact shading from the first visible surface at each sample.
        if(dist<38 && dot(px.n,px.n)>.5f) {
            const float tau=6.28318531f;
            float phase=tau*frac(float((x*61+y*43)%97)/97.f);
            float radius=cl::min(.09f*w,.49f*w/(dist+.2f));
            float sum=0;
            float cx=cosf(phase),cy=sinf(phase);
            for(int j=0;j<24;j++) {
                float u=(float(j)+1)/24;
                float r=1.f+radius*u*u;
                int xx=x+int(roundf(cx*r)),yy=y+int(roundf(cy*r));
                float nx=-.73737f*cx-.67549f*cy;
                cy=.67549f*cx-.73737f*cy;cx=nx;
                if(xx<0||xx>=w||yy<0||yy>=h) continue;
                V delta=frame[yy*w+xx].delta-px.delta;
                float d2=dot(delta,delta);
                if(d2<1.2f)
                    sum+=saturate(dot(delta,px.n)*rsqrt(.000018f+d2)-.034f)/(1.f+5.f*d2);
            }
            rgb=rgb*(1.f-cl::min(.8f,sum*(2.45f/24.f)));
        }
        // A cool layer of night air over distant silhouettes.
        float haze=saturate((dist-9.f)*.015f);
        if(dist<1000) rgb=lerp(rgb,V(.028f,.126f,.287f),haze*(.33f+.16f*haze));
        px.hdr=rgb;
        float peak=cl::max(rgb.x,cl::max(rgb.y,rgb.z));
        a[i]=rgb*saturate((peak-.37f)/(.24f+peak));
    }
    // Decimated low pass levels. Bilinear enlargement keeps glows continuous
    // across high contrast, strongly subpixel light strips.
    int sw=w,sh=h;
    for(int level=0;level<8 && sw>=4 && sh>=4;level++) {
        int nw=sw/2,nh=sh/2;
        for(int y=0;y<nh;y++) for(int x=0;x<nw;x++) {
            V v;
            for(int r=-1;r<=2;r++) for(int q=-1;q<=2;q++) {
                float weight=(q==0||q==1?3.f:1.f)*(r==0||r==1?3.f:1.f);
                v+=mirrorBlur(a,sw,sh,2*x+q,2*y+r)*weight;
            }
            b[y*nw+x]=v*(1.f/64);
        }
        constexpr float power[]={.064f,.051f,.041f,.033f,.026f,.021f,.016f,.008f};
        for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
            float ax=(x+.5f)*nw/w-.5f,ay=(y+.5f)*nh/h-.5f;
            int xi=int(floorf(ax)),yi=int(floorf(ay));
            auto sample=[&](int dy,int dx=0){
                return lerp(mirrorBlur(b,nw,nh,xi+dx,yi+dy),mirrorBlur(b,nw,nh,xi+dx+1,yi+dy),frac(ax));
            };
            V sum=lerp(sample(0),sample(1),frac(ay));
            if(level==1 || level==2) {
                // Narrow horizontal lens scatter near the brightest bulbs.
                for(int j=1;j<=7;j++) for(int k=-1;k<=1;k+=2)
                    sum+=lerp(sample(0,j*k),sample(1,j*k),frac(ay))*(.19f/(1+j));
            }
            glow[y*w+x]+=sum*power[level];
        }
        V* tmp=a;a=b;b=tmp;sw=nw;sh=nh;
    }
    auto curve=[](float value) {
        float t=cl::max(0,value-.0032f);
        return saturate(t*(1.45f*t+.17f)/(t*(1.43f*t+.54f)+.29f));
    };
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
        int i=y*w+x;
        float u=2.f*(x+.5f)/w-1,v=2.f*(y+.5f)/h-1;
        float lens=1.f-.185f*(u*u+v*v);
        V c=(frame[i].hdr+glow[i])*V(1.03f,.974f,1.04f)*lens;
        V tone=V(curve(c.x),curve(c.y),curve(c.z));
        for(int j=0;j<3;j++) fputc(int(srgb(tone.at(j))*255.f+.5f),file);
    }
    free(glow);free(a);free(b);
}
