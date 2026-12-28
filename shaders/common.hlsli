#ifndef KS_COMMON
#define KS_COMMON
struct Vertex {
    float3 pos; uint color;
    float3 normal; uint kind;
    float2 uv; float rough; float power;
    float3 previous; uint bone;
};
struct Bone {float4 x,y,z,t;};
cbuffer Frame : register(b0){
    row_major float4x4 vp,prevVP,invVP;
    float4 eye;              // xyz and simulation seconds
    float4 front;            // xyz and near
    float4 viewUp;           // xyz and far
    float4 viewRight;        // xyz and fov
    float4 sizes;            // render xy / output zw
    float4 jitter;           // render pixels xy / rt size zw
    float4 blade;            // xyz and kelvin
    float4 tip;              // xyz and normalized heat
    float4 thermal;          // linear artistic spectrum and spark activity
    float4 spark;            // moving centroid of hot particles
    float4 options;          // rt on, history reset, frame, skin vertex count
    float4 effects;          // damage, dash, charge, menu
    float4 selection;        // player count, first active opponent vertex
};
cbuffer Draw : register(b1){uint drawId;}
Texture2D<float4> baseMap : register(t0);
Texture2D<float4> normalMap : register(t1);
Texture2D<float2> motionMap : register(t2);
Texture2D<float> depthMap : register(t3);
Texture2D<float4> rayReflection : register(t4);
Texture2D<float4> rayIndirect : register(t5);
Texture2D<float4> additiveMap : register(t6);
Texture2D<float2> offsetMap : register(t7);
Texture2D<float4> hdrMap : register(t8);
Texture2D<float4> superRes : register(t9);
Texture2D<float4> glowMap : register(t10);
Texture2D<float> signage : register(t11);
Texture2D<float> glyphs : register(t12);
Texture2D<float4> hud : register(t13);
Texture2D<float> reactiveMap : register(t14);
Texture2D<float> compositionMap : register(t15);
StructuredBuffer<Vertex> city : register(t17);
StructuredBuffer<Vertex> fighters : register(t18);
StructuredBuffer<Vertex> restPose : register(t19);
StructuredBuffer<Bone> bones : register(t20);
StructuredBuffer<Bone> lastBones : register(t21);
RWTexture2D<float4> reflectOut : register(u0);
RWTexture2D<float4> indirectOut : register(u1);
RWTexture2D<float4> lightOut : register(u2);
RWTexture2D<float4> bloomOut : register(u3);
RWStructuredBuffer<Vertex> skinned : register(u7);
SamplerState linearClamp:register(s0);
static const float3 Sun=float3(1,.058,.019);
static const float3 Cyan=float3(.05,.58,.96);
static const float PI=3.14159265;
float3 rgb(uint c){return float3((c>>16)&255,(c>>8)&255,c&255)/255.;}
float luminance(float3 c){return dot(c,float3(.2126,.7152,.0722));}
float hash(float2 p){
    float3 p3=frac(p.xyx*float3(.1031,.1030,.0973));
    p3+=dot(p3,p3.yzx+33.33);
    return frac((p3.x+p3.y)*p3.z);
}
float noise(float2 p){
    float2 a=floor(p),b=frac(p);b=b*b*(3-2*b);
    return lerp(lerp(hash(a),hash(a+float2(1,0)),b.x),lerp(hash(a+float2(0,1)),hash(a+1),b.x),b.y);
}
float2 screenUV(float4 clip){return clip.xy/max(clip.w,.0001)*float2(.5,-.5)+.5;}
float4 project(float3 p){
    float4 q=mul(float4(p,1),vp);q.xy+=jitter.xy*float2(2,-2)/sizes.xy*q.w;return q;
}
float3 unproject(float2 uv,float depth){
    float4 q=mul(float4((uv-jitter.xy/sizes.xy)*float2(2,-2)+float2(-1,1),depth,1),invVP);
    return q.xyz/max(q.w,.00001);
}
float3 safeUnit(float3 v){return v*rsqrt(max(.0000001,dot(v,v)));}
float3 ambient(float3 dir){
    float horizon=pow(saturate(1-abs(dir.y)),4);
    float sun=pow(saturate(dot(dir,normalize(float3(.035,.255,1)))),11);
    float cityGlow=pow(saturate(dot(dir,normalize(float3(-.84,.22,.38)))),4);
    return float3(.008,.015,.039)+horizon*float3(.095,.14,.197)+sun*float3(.86,.12,.064)+cityGlow*float3(.012,.19,.27);
}
float3 fogColor(float3 ray){
    return ambient(ray)*.73+float3(.009,.014,.028);
}
float3 sky(float3 r) {
    float clouds=noise(r.xz*4.3/max(.09,abs(r.y)) + eye.w*.004);
    return ambient(r)*(.59+.6*clouds);
}
float3 nearestOnSegment(float3 p,float3 a,float3 b){
    float3 v=b-a;return a+v*saturate(dot(p-a,v)/max(.0001,dot(v,v)));
}
float flicker(){
    return .94+.04*sin(eye.w*7)+.02*sin(eye.w*19)-.18*step(.982,hash(floor(eye.ww*13)));
}
float lampAt(float3 p,float3 n,float3 lightPosition){
    float3 l=lightPosition-p;
    float d2=max(dot(l,l),.001);
    return saturate(dot(n,l)*rsqrt(d2))/(1+d2);
}
// Emissive sign clusters, blade segment and spark centroid. No lightmaps.
float3 emissionIrradiance(float3 p,float3 n){
    float3 lit=Sun*lampAt(p,n,float3(1.8,11.4,32))*371*flicker();
    lit+=float3(.98,.073,.024)*lampAt(p,n,float3(0,4.27,12.5))*58;
    lit+=float3(.76,.032,.018)*lampAt(p,n,float3(0,4.3,-12.5))*45;
    lit+=Cyan*lampAt(p,n,float3(-8.1,3.3,clamp(p.z,-7.,7.)))*19;
    lit+=float3(.16,.76,.98)*lampAt(p,n,float3(8.1,3.3,clamp(p.z,-7.,7.)))*15;
    lit+=thermal.rgb*lampAt(p,n,nearestOnSegment(p,blade.xyz,tip.xyz))*(1.9+tip.w*6);
    lit+=float3(1,.34,.075)*lampAt(p,n,spark.xyz)*thermal.w*11;
    return lit;
}
struct Material {float3 base;float rough;float glow;};
Material material(uint color,uint kind,float rough,float power,float2 tex,float3 p){
    Material m;
    float3 c=rgb(color);
    m.base=c*c;m.rough=rough;m.glow=0;
    if(kind==2){ // facade, lit rooms and black spandrels
        float2 uv=tex*float2(.91,.70)+power;
        float2 f=frac(uv);
        float h=hash(floor(uv));
        float block=hash(floor(uv/float2(5,3)));
        float mask=step(.16,f.x)*step(f.x,.87)*step(.25,f.y)*step(f.y,.79)*step(.48,h+.19*block);
        float3 lampColor=block<.18?float3(1,.32,.073):block>.8?float3(.46,.79,1):float3(.066,.37,.59);
        m.base=lerp(m.base*(.4+.68*h),lampColor,mask);
        m.glow=mask*(.13+.91*h*h)*(.34+.68*block)*(.46+.54*step(.36,f.y));
    }else if(kind==3 || kind==11 || kind==15){
        m.base=c*c;m.glow=power;
        if(kind==11)m.glow*=.62+.38*smoothstep(.03,.13,frac(p.y*18));
        if(kind==15)m.glow*=.94+.06*sin(eye.w+p.y);
    }else if(kind==4){
        uint index=(uint)power;
        float2 atlas=(clamp(tex,.002,.998)+float2(index%4,index/4))*.25;
        float f=signage.SampleLevel(linearClamp,atlas,0);
        float bars=step(.485,abs(tex.x-.5))+.5*step(.49,abs(tex.y-.5));
        m.glow=(f*3.48+.034+bars*.76)*flicker()*(.81+.19*sin(p.y*107+eye.w*2));
        m.base=c*c;
    }else if(kind==8){m.base=thermal.rgb;m.glow=power+tip.w*3;}
    return m;
}
#endif
