#include "common.hlsli"
struct Fx {
    float3 pos:POSITION;
    float type:TEXCOORD0;
    float4 color:COLOR;
    float2 uv:TEXCOORD1;
};
struct Vary {
    float4 clip:SV_Position;
    float4 color:COLOR;
    float2 uv:TEXCOORD0;
    nointerpolation float kind:TEXCOORD1;
};
Vary FxVS(Fx v){
    Vary o;
    o.clip=project(v.pos);o.color=v.color;o.uv=v.uv;o.kind=v.type;return o;
}
struct Layers {
    float4 additive:SV_Target0;
    float2 distortion:SV_Target1;
    float reactive:SV_Target2;
    float composition:SV_Target3;
};
Layers FxPS(Vary i){
    float2 uv=i.uv;
    float center=1-abs(uv.x*2-1);
    float weight=i.kind>=2 ? uv.x*uv.x*(.52+.48*uv.y) : center*(.19+.81*uv.y);
    float alpha=saturate(weight*i.color.a);
    clip(alpha-.017);
    Layers o;
    o.additive=float4(i.color.rgb*alpha,alpha);
    float wave=sin(uv.x*PI*2);
    o.distortion=i.kind==3?float2(wave,cos(uv.y*13))*alpha*.021:0;
    // MAX blending protects a bright spark under an overlapping drop.
    o.reactive=i.kind==0?.85:i.kind==1?1.0:.96;
    o.composition=saturate(alpha*(i.kind==0?1.2:1.75));
    return o;
}
