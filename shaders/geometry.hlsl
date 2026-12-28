#include "common.hlsli"
float3 rotateBone(Bone b,float3 v){return b.x.xyz*v.x+b.y.xyz*v.y+b.z.xyz*v.z;}
[numthreads(128,1,1)]
void Skin(uint i:SV_DispatchThreadID){
    if(i>=(uint)options.w)return;
    uint heroCount=(uint)selection.x;
    uint sourceIndex=i<heroCount?i:(uint)selection.y+(i-heroCount);
    Vertex v=restPose[sourceIndex];
    Bone b=bones[v.bone],old=lastBones[v.bone];
    v.previous=rotateBone(old,v.pos)+old.t.xyz;
    v.pos=rotateBone(b,v.pos)+b.t.xyz;
    v.normal=safeUnit(b.x.xyz*(v.normal.x/max(.0001,dot(b.x.xyz,b.x.xyz)))+
                      b.y.xyz*(v.normal.y/max(.0001,dot(b.y.xyz,b.y.xyz)))+
                      b.z.xyz*(v.normal.z/max(.0001,dot(b.z.xyz,b.z.xyz))));
    skinned[i]=v;
}
struct Raster {
    float4 clip:SV_Position;
    float3 pos:TEXCOORD0;
    float3 n:TEXCOORD1;
    float4 props:TEXCOORD2;
    float4 previous:TEXCOORD3;
    nointerpolation uint2 code:TEXCOORD4;
};
Raster GVS(uint index:SV_VertexID){
    Vertex v;
    if(drawId==0)v=city[index];else v=fighters[index];
    Raster o;
    o.clip=project(v.pos);o.pos=v.pos;o.n=v.normal;
    o.props=float4(v.uv,v.rough,v.power);
    o.previous=mul(float4(v.previous,1),prevVP);
    o.code=uint2(v.color,v.kind);
    return o;
}
struct GeometryOut {
    float4 base:SV_Target0;
    float4 normal:SV_Target1;
    float2 velocity:SV_Target2;
};
GeometryOut GPS(Raster v){
    float3 p=v.pos;
    float3 n=dot(v.n,eye.xyz-p)<0?-v.n:v.n;
    Material m=material(v.code.x,v.code.y,v.props.z,v.props.w,v.props.xy,p);
    if(v.code.y==1 || v.code.y==10){
        float2 xz=p.xz;
        float a=noise(xz*1.46),b=noise(xz*5.8),c=noise(xz*31);
        float groove=min(abs(frac(xz.x*.625)-.5),abs(frac(xz.y*.625)-.5));
        float seam=1-smoothstep(.001,.005,groove);
        float pool=smoothstep(.2,.62,a*.78+b*.28+.095*c);
        float2 rippleUV=xz*2.7;
        float phase=frac(eye.w*1.22+hash(floor(rippleUV)));
        float2 q=frac(rippleUV)-.5;
        float wave=(length(q)-phase*.48);
        float2 ripple=q*sin(wave*88)*exp(-abs(wave)*35)*(1-phase);
        float2 micro=float2(noise(xz*float2(23,87)),noise(xz*float2(53,19)))-.5;
        n=normalize(n+float3(micro.x,0,micro.y)*lerp(.18,.024,pool)+float3(ripple.x,0,ripple.y)*.17);
        m.base*= (.51+.42*a+.22*c+.31*hash(floor(xz*1024)))*(1-.9*seam);
        m.rough=lerp(.395,.087,pool)+seam*.2;
        if(v.code.y==10)m.rough+=.09;
    }else if(v.code.y==5 || v.code.y==9){
        float grain=noise(float2(p.x*33+p.y*126,p.z*13));
        m.base*=.83+.24*grain;
        m.rough+=.056*grain;
    }else if(v.code.y==7 || v.code.y==6){
        float thread=sin(p.x*691)*sin(p.y*722);
        m.base*=.98+.14*thread;
    }
    GeometryOut o;
    o.base=float4(sqrt(saturate(m.base)),m.rough);
    o.normal=float4(n,m.glow);
    float2 curr=(v.clip.xy-jitter.xy)/sizes.xy;
    o.velocity=options.y!=0 || v.previous.w<.01 ? 0 : clamp((screenUV(v.previous)-curr)*sizes.xy,-sizes.xy,sizes.xy);
    return o;
}
