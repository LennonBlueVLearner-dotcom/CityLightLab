// This file is compiled twice: as C++ in cl::Shader and as HLSL in a Custom node.
// No global state. Units: metres, linear RGB, normalized directions.
float3 unit3(float3 d) { return d * rsqrt(max(dot(d,d), 0.000001f)); }
float sq(float x) { return x*x; }
float fifth(float x) { return x * sq(sq(x)); }
float3 mirrorDir(float3 n, float3 v) { return n*(2.0f*dot(n,v)) - v; }

// V4. x = liquid coverage, y = dark damp substrate, z = sub-pixel water edge.
// Saturated weather fills low spots only. No mirror for damp aggregate.
float3 waterProfile(float basin,float fineBasin,float grit,float wet)
{
    float level=basin+.095f*(fineBasin-.5f)+.048f*(grit-.5f)-1.11f+.55f*wet;
    float t=saturate(level*14.f+.5f);
    float pool=t*t*(3.f-2.f*t);
    float damp=saturate((level+.185f)*6.f)*saturate(wet*3.f);
    return float3(pool,damp,4.f*pool*(1.f-pool));
}
float3 waterFinish(float3 w,float kind)
{
    float3 dry=kind<.5f?float3(.44f,.017f,1.f):float3(.118f,.073f,.66f);
    dry.x=lerp(dry.x,.237f,w.y*.85f);
    dry.z*=1.f-.44f*w.y;
    return lerp(dry,float3(.036f,.029f,.204f),w.x);
}
float3 waterNormal(float3 big,float3 fine,float3 w,float fade)
{
    float3 slope=float3(big.y-.5f,big.z-.5f,0.f)*(.046f*w.x)
                +float3(fine.y-.5f,fine.z-.5f,0.f)*(fade*(.165f-.154f*w.x));
    return unit3(slope+float3(0.f,0.f,1.f));
}
float waterSheen(float3 w,float kind)
{
    float dry=kind<.5f?.085f+.12f*w.y:.68f;
    return lerp(dry,1.f,w.x)+.14f*w.z;
}
float aggregateTint(float3 w,float grit,float fineGrit,float fade)
{
    return 1.f+((grit-.5f)*.35f+(fineGrit-.5f)*1.04f*fade)*(1.f-.84f*w.x);
}
// Cool sky glint along the meniscus. Independent of sign lighting.
float3 waterSky(float3 w,float3 n,float day)
{
    float sky=w.z*(.28f+saturate(.55f+8.f*n.x))+w.x*(.24f+abs(n.y)*22.f);
    return float3(.007f,.018f,.029f)*(sky*(1.f+day*3.f));
}

// x = angular width, y = normal-incidence reflectance, z = diffuse scale.
// Surface indices are shared with CLCore.h. Puddles are part of the road.
float3 finishAt(float3 p, float kind, float wet)
{
    if (kind < 0.5f) {
        float w = sin(p.y*3.7f + sin(p.x*2.4f)) + sin(p.x*1.9f + p.y*1.7f)
                + 0.34f*sin(p.x*7.7f-p.y*9.0f) + 0.13f*sin(p.y*27.0f+p.x*21.5f);
        float pool = saturate((w + wet*3.4f - 2.75f)*2.25f)*wet;
        return lerp(float3(0.34f-wet*0.215f, 0.021f, 1.0f-wet*0.34f),
                    float3(0.043f, 0.056f, 0.23f), pool);
    }
    if (kind < 1.5f) return float3(0.118f,0.073f,0.66f);
    if (kind < 2.5f) return float3(0.026f,0.13f,0.32f);
    if (kind < 3.5f) return float3(0.115f,0.52f,0.14f);
    return float3(0.46f,0.018f,1.0f);
}

float3 normalAt(float3 p, float3 n, float kind, float wet)
{
    if (kind < 0.5f) {
        float a = sin(p.x*62.0f + p.y*13.1f + sin(p.x*24.0f));
        float b = sin(p.y*44.7f - p.x*33.5f);
        return unit3(n + float3(a+0.52f*b,b*0.53f,0.0f)*(0.031f-0.016f*wet));
    }
    return n;
}
float3 pigment(float3 p, float3 albedo, float kind)
{
    if (kind > 0.5f && kind < 1.5f) {
        float veins = abs(sin(p.x*4.3f+p.y*8.0f+sin(p.x*6.5f+sin(p.y*16.0f))));
        float joint = min(abs(frac(p.x*0.8f)-0.5f),abs(frac(p.y*0.8f)-0.5f));
        return albedo * ((0.88f + 0.12f*saturate(veins*6.0f)) * (0.6f + 0.4f*saturate(joint*95.0f)));
    }
    return albedo;
}
float3 fresnelTint(float3 m, float3 albedo, float nv)
{
    float fr = m.y + (1.0f-m.y)*fifth(1.0f-saturate(nv));
    return (m.y > 0.4f ? albedo * 1.4f : float3(1.0f,1.0f,1.0f)) * fr;
}

// Cone lights store a unit forward axis instead of a half-segment; reach is negative.
float falloff(float3 d, float3 axis, float signedReach)
{
    float d2 = dot(d,d);
    float window = saturate(1.0f - d2/max(0.01f,signedReach*signedReach));
    float cone = signedReach < 0.0f ? saturate((-dot(axis,d)*rsqrt(max(d2,0.0001f))-0.80f)*6.2f) : 1.0f;
    return sq(window*cone);
}
float diffuseAt(float3 d, float3 n, float3 axis, float signedReach)
{
    float d2 = dot(d,d);
    return falloff(d,axis,signedReach) * saturate(dot(d,n)*rsqrt(max(d2,0.0001f)))
           * (0.91f/(1.0f+0.39f*d2));
}

// Project the luminous segment onto the plane perpendicular to the reflection ray.
// A bounded rational lobe blurs the closest point; no image-space history or depth tap.
float specAt(float3 d, float3 n, float3 r, float width, float3 axis, float radius, float signedReach)
{
    float3 perp = axis-r*dot(axis,r);
    float t = clamp(-dot(perp,d)/max(dot(perp,perp),0.00001f),-1.0f,1.0f);
    float3 q = d + axis*(signedReach < 0.0f ? 0.0f : t);
    float d2 = max(0.0001f,dot(q,q));
    float cosA = dot(q,r)*rsqrt(d2);
    float size2 = radius*radius / d2;
    float width2 = width*width + size2;
    float shape = width2/(width2+max(0.0f,2.0f*(1.0f-cosA)));
    float energy = (size2+0.0012f)/(width2+0.0012f);
    return falloff(q,axis,signedReach) * sq(shape) * energy * saturate(dot(n,q)*8.0f) * 2.8f;
}
float3 diskDir(float day)
{
    return unit3(float3(0.92f,0.025f-day*0.11f,0.386f+day*0.07f));
}
float3 skyAt(float3 ray, float day)
{
    float3 horizon = lerp(float3(0.031f,0.081f,0.226f),float3(1.3f,1.64f,2.02f),day);
    float3 top = lerp(float3(0.003f,0.009f,0.045f),float3(0.15f,0.48f,1.3f),day);
    float d = max(0.0f,1.0f-dot(ray,diskDir(day)));
    float3 disk = lerp(float3(0.67f,0.85f,1.0f),float3(1.0f,0.84f,0.58f),day);
    return lerp(horizon,top,saturate(ray.z*2.2f)) + disk * ((0.00027f+day*0.009f)/(0.002f+d) + 5.0f*saturate((0.00019f-d)*40000.0f));
}
float3 environmentLit(float3 n, float3 r, float3 m, float3 f, float3 diffuseColor, float day, float sunVisibility)
{
    float3 ambient = lerp(float3(0.034f,0.07f,0.162f),float3(0.62f,0.74f,0.98f),day);
    float3 direct = lerp(float3(0.051f,0.098f,0.19f),float3(2.0f,1.74f,1.23f),day);
    float3 l = diskDir(day);
    float nl = saturate(dot(n,l))*sunVisibility;
    float w2 = m.x*m.x+0.0004f;
    float sun = sq(w2/(w2+max(0.0f,2.0f-2.0f*dot(l,r)))) * (0.08f/(0.003f+w2));
    float3 sky = ambient * (0.15f+0.84f*saturate(2.0f*r.z));
    return diffuseColor*(ambient*(0.67f+0.33f*n.z)+direct*nl) + f*(sky+direct*(sun*nl));
}
float3 environment(float3 n, float3 r, float3 m, float3 f, float3 diffuseColor, float day)
{
    return environmentLit(n,r,m,f,diffuseColor,day,1.0f);
}

// Unit UV at the front of an X-facing display. Two grouped ranges address
// eight adjacent tiles each. Clamp inside duplicated gutters before filtering.
float3 posterUV(float tile, float u, float v)
{
    float x = saturate(u);
    float y = saturate(v);
    float id = tile;
    if(tile >= 16.0f) {
        x = min(3.99999f,x*4.0f);
        y = min(1.99999f,y*2.0f);
        id = (tile-16.0f)*8.0f + floor(y)*4.0f + floor(x);
        x=frac(x);
        y=frac(y);
    }
    return float3((frac(id*.25f)*512.0f + 3.5f + x*121.0f)/512.0f,
                  (floor(id*.25f)*128.0f + 3.5f + y*121.0f)/512.0f,
                  saturate(min(min(u,1.0f-u),min(v,1.0f-v))*100.0f));
}
// Direct geometric intersection, using a less perturbed normal for lettering.
float3 panelPoint(float3 d,float3 ray,float width,float height)
{
    float distanceToCard = d.x/max(.0001f,ray.x);
    float u=.5f+(ray.y*distanceToCard-d.y)/width;
    float v=.5f-(ray.z*distanceToCard-d.z)/height;
    return float3(u,v,(ray.x>.001f && d.x>0.0f)?saturate(min(min(u,1.0f-u),min(v,1.0f-v))*100.0f):0.0f);
}
float3 reflectedUV(float3 d,float3 ray,float width,float height,float tile)
{
    float3 p=panelPoint(d,ray,width,height);
    float3 uv=posterUV(tile,p.x,p.y);
    uv.z=p.z;
    return uv;
}
float maskBit(float bits,float scale) {return floor(frac(bits*scale)*2.0f);}
// U and V are the unit basis divided by the full width and height.
// Their cross product points into the display. No normalization is needed.
float3 cardPoint(float3 d,float3 ray,float3 uAxis,float3 vAxis)
{
    float3 a=uAxis, b=vAxis;
    float3 plane=float3(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);
    float den=dot(plane,ray), dist=dot(plane,d);
    float3 local=ray*(dist/max(den,1.e-8f))-d;
    float u=dot(local,a), v=-dot(local,b);
    float inside=saturate((.5f-max(abs(u),abs(v)))*100.f);
    return float3(.5f+u,.5f+v,(den>1.e-8f && dist>0.f)?inside:0.f);
}
// Low nibble is corner visibility. High nibble marks edges without this ID.
float sharedWeight(float bits,float x,float y)
{
    if(bits==15.0f) return 1.0f;
#ifdef __cplusplus
    float a=lerp(maskBit(bits,.5f),maskBit(bits,.25f),x);
    float b=lerp(maskBit(bits,.125f),maskBit(bits,.0625f),x);
    float edge=min(min(x+1.0f-maskBit(bits,.03125f),2.0f-x-maskBit(bits,.015625f)),
                   min(y+1.0f-maskBit(bits,.0078125f),2.0f-y-maskBit(bits,.00390625f)));
#else
    // Same low/high mask as C++, decoded in two groups of four lanes.
    float4 lanes=bits*float4(.5,.25,.125,.0625);
    float4 corners=floor(frac(lanes)*2);
    float4 borders=floor(frac(lanes*(1.0/16.0))*2);
    float2 pairCL=lerp(corners.xz,corners.yw,x);
    float a=pairCL.x,b=pairCL.y;
    float4 edgeCL=float4(x+1,2-x,y+1,2-y)-borders;
    float edge=min(min(edgeCL.x,edgeCL.y),min(edgeCL.z,edgeCL.w));
#endif
    float t=saturate(edge*6.0f);
    return lerp(a,b,y)*t*t*(3.0f-2.0f*t);
}
float detailWeight(float width)
{
    return saturate((.20f-width)*6.3f);
}
float3 haze(float3 color, float3 toPoint, float day)
{
    float k = dot(toPoint,toPoint)*0.00014f;
    return lerp(color,lerp(float3(0.019f,0.048f,0.131f),float3(0.95f,1.14f,1.5f),day),k/(1.0f+k));
}
// Emissive facade material. World-aligned mullions and discrete room lights.
float paneHash(float u,float v)
{
    float3 p=float3(frac(u*.1031f),frac(v*.103f),frac(u*.0973f));
    float q=dot(p,float3(p.y+33.33f,p.z+33.33f,p.x+33.33f));
    return frac((p.x+p.y+q*2.f)*(p.z+q));
}
float3 facadeAt(float3 p,float3 n,float3 tint,float day)
{
    float wide=abs(n.x)>abs(n.y)?p.y:p.x;
    float seed=floor((abs(n.x)>abs(n.y)?p.x:p.y)*2.31f);
    float u=wide*(.62f+.33f*frac(seed*.257f));
    float v=p.z*.384f;
    float x=frac(u),y=frac(v);
    float row=floor(v);
    float id=floor(u)+seed*4.f;
    float groupLight=paneHash(floor(id*.24f),row);
    float r=paneHash(id,row);
    float3 base=tint*(.024f+.062f*r+.027f*groupLight+.18f*day);
    if(abs(n.z)>.55f || x<.058f || y<.086f) return base*.45f;
    if(y>.775f) return base*(.45f+.55f*saturate((y-.89f)*16.f));
    if(x<.16f || x>.915f || y<.21f) return base;
    if(groupLight*.58f+r*.42f<.641f) return base*(.57f+.5f*y);
    float warmth=paneHash(id+15.f,row-31.f);
    float3 lit=warmth>.785f?float3(1.5f,.596f,.176f):lerp(float3(.039f,.49f,1.2f),float3(.55f,.81f,1.f),warmth);
    if(warmth<.16f) lit=float3(.41f,.17f,1.14f);
    float shade=frac(x*2.67f)<.042f?.09f:1.f;
    if(groupLight>.76f && y<.57f) shade*=.23f;
    return base+lit*tint*(.5f+5.f*r)*(.35f+.8f*y)*shade*(1.f-.73f*day);
}
float3 nightSky(float3 ray,float day)
{
    float3 axis=unit3(float3(118.f,0.f,40.45f));
    float d=max(0.f,1.f-dot(axis,ray));
    float sun=day>.5f?0.f:saturate((.000326f-d)*180000.f);
    float3 base=lerp(float3(.15f,.032f,.18f),float3(.015f,.029f,.13f),saturate(ray.z*1.58f));
    return lerp(base,skyAt(ray,day),day)+float3(.44f,.77f,1.f)*(.0036f/(d+.0027f)+sun*3.f);
}
float3 compressCL(float3 rgb, float exposure)
{
    float3 x = rgb*exposure;
    return x/(x+float3(1.0f,1.0f,1.0f));
}
