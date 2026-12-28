#include "common.hlsli"

float3 highlight(float3 n,float3 v,float3 l,float roughness){
    float3 h=safeUnit(l+v);
    float nh=saturate(dot(n,h)),nv=saturate(dot(n,v)),nl=saturate(dot(n,l));
    float a=roughness*roughness;
    float a2=max(.003,a*a);
    float d=nh*nh*(a2-1)+1;
    float distribution=a2/max(.000001,PI*d*d);
    float k=(roughness+1)*(roughness+1)*.125;
    float geom=nv*nl/max(.00001,(nv*(1-k)+k)*(nl*(1-k)+k));
    float fresnel=.052+.948*pow(1-saturate(dot(v,h)),5);
    return min(6,distribution*geom*fresnel/max(.038,4*nv));
}
void filtered(float2 uv,float3 n,float z,float rough,out float4 refl,out float4 gi){
    float2 st=uv*jitter.zw-.5;
    int2 origin=int2(floor(st));
    float weight=0;
    refl=0;gi=0;
    [unroll]for(int j=0;j<=1;++j){
        [unroll]for(int i=0;i<=1;++i){
            int2 at=clamp(origin+int2(i,j),0,int2(jitter.zw)-1);
            float2 sampleUV=(at+.5)/jitter.zw;
            uint2 coord=(uint2)(sampleUV*sizes.xy);
            float3 other=normalMap[coord].xyz;
            float alignment=saturate(dot(other,n));alignment*=alignment;
            float2 d=1-abs(st-at)*(.99-.24*rough);
            float w=.0003+d.x*d.y*alignment*alignment/(1+abs(depthMap[coord]-z)*3100);
            refl+=rayReflection[at]*w;gi+=rayIndirect[at]*w;weight+=w;
        }
    }
    refl/=weight;gi/=weight;
    float4 diffuse=rayIndirect.SampleLevel(linearClamp,uv+float2(0,1.34)/jitter.zw,0);
    diffuse+=rayIndirect.SampleLevel(linearClamp,uv+float2(1.34,-.67)/jitter.zw,0);
    diffuse+=rayIndirect.SampleLevel(linearClamp,uv+float2(-1.34,-.67)/jitter.zw,0);
    gi=lerp(gi,diffuse/3,.55);
}
[numthreads(8,8,1)]
void Shade(uint2 pixel:SV_DispatchThreadID){
    if(any(pixel>=uint2(sizes.xy)))return;
    float2 uv=(pixel+.5)/sizes.xy;
    uint2 coord=(uint2)clamp((uv+offsetMap[pixel])*sizes.xy,0,sizes.xy-1);
    float2 st=(coord+.5)/sizes.xy;
    float z=depthMap[coord];
    float3 p=unproject(st,z);
    float3 v=safeUnit(eye.xyz-p);
    float3 radiance;
    if(z>=1){
        radiance=sky(-v);
    }else{
        float4 albedo=baseMap[coord];
        float3 c=albedo.rgb*albedo.rgb;
        float rough=albedo.a;
        float4 normal=normalMap[coord];
        float3 n=safeUnit(normal.xyz);
        float dist=length(eye.xyz-p);
        float3 r=reflect(-v,n);
        float4 refl=float4(ambient(r),1),gi=float4(.032,.049,.081,1);
        bool local=dist<19 && normal.a<1;
        if(options.x>.5 && local)filtered(st,n,z,rough,refl,gi);
        if(rough>.45 || !local)refl.xyz=ambient(r);
        float facing=saturate(dot(n,v));
        float rim=pow(1-facing,3);
        float3 key=safeUnit(float3(1.8,11.4,36)-p);
        float3 fill=safeUnit(float3(-7.3,4,0)-p);
        float3 white=safeUnit(float3(2.4,8,-2)-p);
        float3 sun=float3(1,.123,.048)*flicker()*(.065+.935*refl.a);
        float3 lamp=nearestOnSegment(p,blade.xyz,tip.xyz)-p;
        float3 hot=spark.xyz-p;
        float3 light=emissionIrradiance(p,n);
        light-=float3(1,.34,.075)*lampAt(p,n,spark.xyz)*thermal.w*11*(1-gi.a);
        light-=Sun*lampAt(p,n,float3(1.8,11.4,32))*371*flicker()*(1-refl.a);
        float3 ambientLight=float3(.078,.110,.207)*(.68+.32*n.y);
        float3 diffuse=ambientLight+light+sun*saturate(dot(n,key))*1.56;
        diffuse+=float3(.44,.55,.72)*saturate(dot(n,white));
        diffuse+=gi.rgb*.74;
        float3 spec=highlight(n,v,key,rough)*sun*2.7;
        spec+=highlight(n,v,fill,rough)*Cyan*1.53;
        spec+=highlight(n,v,white,rough)*float3(.32,.44,.55);
        spec+=highlight(n,v,safeUnit(lamp),rough)*thermal.rgb*(.53+tip.w*2)/(1+dot(lamp,lamp));
        spec+=float3(1,.29,.08)*highlight(n,v,safeUnit(hot),rough)*thermal.w*gi.a*3/(1+dot(hot,hot));
        spec+=refl.rgb*(.063+.56*rim)*(1-.67*rough);
        if(p.y>.15 && dist<9) spec=min(spec,.81);
        float ao=1;
        if(p.y<.14 && local){
            float2 dx=1/sizes.xy;
            float4 sampleZ=float4(depthMap.SampleLevel(linearClamp,st+float2(dx.x*6,0),0),
                depthMap.SampleLevel(linearClamp,st-float2(dx.x*6,0),0),
                depthMap.SampleLevel(linearClamp,st+float2(0,dx.y*5),0),
                depthMap.SampleLevel(linearClamp,st-float2(0,dx.y*5),0));
            ao=1-.18*dot(smoothstep(.00017,.0014,z-sampleZ),1);
        }
        radiance=(c*max(.001,diffuse)+spec)*ao+c*normal.a;
        radiance+=rim*(.12*Cyan+.13*sun)*saturate(1-rough);
        float fog=1-exp(-dist*(.016+.014*exp(-abs(p.y)*.52)));
        radiance=lerp(radiance,fogColor(-v)*.64,saturate(fog));
        radiance*=1-.29*smoothstep(9.,27.,dist);
    }
    radiance+=additiveMap[pixel].rgb;
    lightOut[pixel]=float4(max(.00001,min(32,radiance)),1);
}

[numthreads(8,8,1)]
void Bloom(uint2 p:SV_DispatchThreadID){
    if(any(p>=uint2(sizes.xy*.25)))return;
    float2 uv=(p+.5)/(sizes.xy*.25);
    float3 sum=0;
    [unroll]for(int i=0;i<4;++i){
        float2 delta=float2((i&1)?1:-1,(i&2)?1:-1);
        float3 c=hdrMap.SampleLevel(linearClamp,uv+delta/sizes.xy,0).rgb;
        sum+=max(0,c-.56);
    }
    bloomOut[p]=float4(sum*.25,1);
}

struct Full {float4 pos:SV_Position;float2 uv:TEXCOORD0;};
Full FullVS(uint index:SV_VertexID){
    Full o;o.uv=float2((index<<1)&2,index&2);
    o.pos=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;
}
float3 film(float3 x){return saturate((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14));}
float4 FinalPS(Full i):SV_Target{
    float2 uv=i.uv;
    float2 q=uv-.5;
    float edge=dot(q,q);
    float3 c=superRes.SampleLevel(linearClamp,uv,0).rgb;
    float3 bloom=0;
    [unroll]for(int j=0;j<8;++j){
        float t=2.399963*j;
        float2 dir=float2(cos(t),sin(t))*(float(j)+1.2)/sizes.xy;
        bloom+=glowMap.SampleLevel(linearClamp,uv+dir,0).rgb*.054;
        bloom+=glowMap.SampleLevel(linearClamp,uv-dir*3.4,0).rgb*.032;
    }
    c+=bloom*.51;
    c*=1-.81*edge;
    c+=effects.x*float3(1,.012,.008)*smoothstep(.10,.51,edge);
    c+=effects.y*Cyan*edge*.6+effects.z*thermal.rgb*edge*.26;
    c*=1-(1-effects.w)*.69*(1-smoothstep(.025,.204,min(uv.y,1-uv.y)));
    c=pow(film(c*.83),1./2.2);
    c=lerp(c,c*float3(.078,.125,.19)+float3(.008,.015,.032),effects.w*(1-smoothstep(.22,.585,uv.x)));
    c*=1-effects.w*.48*(1-smoothstep(.0,.13,min(uv.y,1-uv.y)));
    c+=float3(.009,.013,.024);
    c+=(hash(i.pos.xy+frac(options.z*.071))-.5)*.009;
    if(drawId==0){
        float4 layer=hud.SampleLevel(linearClamp,uv,0);
        c=layer.rgb+c*(1-layer.a);
    }
    return float4(saturate(c),1);
}
struct UIIn {float2 pointXY:POSITION;float2 uv:TEXCOORD0;float4 tint:COLOR;};
struct UIParam {float4 clip:SV_Position;float2 uv:TEXCOORD0;float4 tint:COLOR;};
UIParam UIVS(UIIn i){
    UIParam o;o.clip=float4(i.pointXY/float2(960,-540)+float2(-1,1),0,1);
    o.uv=i.uv;o.tint=i.tint;return o;
}
float4 UIPS(UIParam i):SV_Target{
    float alpha=i.tint.a*(i.uv.x<0?1:glyphs.SampleLevel(linearClamp,i.uv,0));
    return float4(i.tint.rgb*alpha,alpha);
}
float4 ComposePS(Full i):SV_Target{
    int3 address=int3(uint2(i.pos.xy),0);
    float4 ui=hud.Load(address);
    // Both callback textures are SDR UNORM. The generated frame contains
    // valid RGB but its alpha is unspecified. The window output is opaque.
    return float4(ui.rgb+superRes.Load(address).rgb*(1-ui.a),1);
}
