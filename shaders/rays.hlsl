#include "common.hlsli"
RaytracingAccelerationStructure world : register(t22);
#ifdef ENABLE_SER
struct [raypayload] Payload {
    float3 radiance : write(caller,closesthit,miss) : read(caller);
    float dist : write(caller,closesthit,miss) : read(caller);
    float3 n : write(caller,closesthit,miss) : read(caller);
    float rough : write(caller,closesthit,miss) : read(caller);
};
#else
struct Payload {float3 radiance;float dist;float3 n;float rough;};
#endif

[shader("miss")]
void Miss(inout Payload p){
    p.radiance=ambient(WorldRayDirection());
    p.dist=-1;p.n=0;p.rough=1;
}
[shader("closesthit")]
void SurfaceHit(inout Payload pay,in BuiltInTriangleIntersectionAttributes hit){
    uint i=PrimitiveIndex()*3;
    Vertex a,b,c;
    if(InstanceID()==0){a=city[i];b=city[i+1];c=city[i+2];}
    else {a=fighters[i];b=fighters[i+1];c=fighters[i+2];}
    float2 w=hit.barycentrics;
    float2 uv=a.uv*(1-w.x-w.y)+b.uv*w.x+c.uv*w.y;
    float3 pos=WorldRayOrigin()+WorldRayDirection()*RayTCurrent();
    float3 n=dot(a.normal,WorldRayDirection())>0?-a.normal:a.normal;
    Material m=material(a.color,a.kind,a.rough,a.power,uv,pos);
    float3 radiance=m.base*(.16+emissionIrradiance(pos,n)*.65+m.glow);
    pay.radiance=lerp(radiance,fogColor(WorldRayDirection()),1-exp(-RayTCurrent()*.025));
    pay.dist=RayTCurrent();pay.n=n;pay.rough=m.rough;
}
Payload bounce(float3 o,float3 d,float distance){
    RayDesc ray={o,.009,d,distance};
    Payload p=(Payload)0;
    TraceRay(world,RAY_FLAG_FORCE_OPAQUE,255,0,1,0,ray,p);
    return p;
}
float visibility(float3 o,float3 to){
    float3 delta=to-o;
    float d=length(delta);
    if(d<.085)return 1;
    RayDesc shadow={o,.014,delta/d,d-.064};
    Payload p=(Payload)0;
    TraceRay(world,RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_CLOSEST_HIT_SHADER | RAY_FLAG_FORCE_OPAQUE,255,0,1,0,shadow,p);
    return p.dist<0?1:0;
}
[shader("raygeneration")]
void GlossyRayGen(){
    uint2 index=DispatchRaysIndex().xy;
    float2 uv=(index+.5)/jitter.zw;
    uint2 px=min(uint2(uv*sizes.xy),uint2(sizes.xy)-1);
    float z=depthMap[px];
    float4 ns=normalMap[px];
    float rough=baseMap[px].a;
    float3 p=unproject((px+.5)/sizes.xy,z);
    float3 n=ns.xyz;
    bool local= z<1 && length(p-eye.xyz)<19 && ns.a<1;
    bool glossy=local && rough<=.45;
#ifdef ENABLE_SER
    // An SM 6.9 scheduling hint. A driver may legally leave the order unchanged.
    dx::MaybeReorderThread(uint(local)+uint(glossy),2);
#endif
    float3 reflected=0,gi=0;
    float area=1,hot=1;
    if(local){
        float3 v=safeUnit(p-eye.xyz);
        float2 xi=frac(float2(hash(index+17.29),hash(index.yx+48.71)) + options.z*float2(.75487767,.56984029));
        float3 tangent=safeUnit(cross(n,abs(n.y)<.96?float3(0,1,0):float3(1,0,0)));
        float3 bitangent=cross(n,tangent);
        float3 o=p+n*.016;
        float3 disc=tangent*cos(xi.x*6.2831853)+bitangent*sin(xi.x*6.2831853);
        if(glossy){
            float3 r=normalize(reflect(v,n)+disc*sqrt(xi.y)*(.24*rough*rough));
            Payload first=bounce(o,r,110);
            reflected=first.radiance;
            if(first.dist>0 && first.rough<=.45){
                float3 secondOrigin=o+r*first.dist+first.n*.018;
                float3 d2=normalize(reflect(r,first.n)+disc*(.1*first.rough*first.rough));
                Payload next=bounce(secondOrigin,d2,65);
                float fresnel=pow(1-saturate(dot(-r,first.n)),5);
                reflected+=next.radiance*(.13+.44*fresnel)*(1-first.rough);
            }
        }
        // Cosine-weighted diffuse path. SurfaceHit evaluates the current emitters
        // at the secondary point, including moving edges, windows and signs.
        float3 diffuse=normalize(disc*sqrt(xi.y)+n*sqrt(1-xi.y));
        Payload indirect=bounce(o,diffuse,32);
        gi=min(indirect.radiance,1.15);
        float3 signCentre=float3(1.8,11.4,36);
        area=visibility(o,signCentre+float3((xi-.5)*float2(6.7,4.9),0));
        if(thermal.w>.005 && length(spark.xyz-p)<6)
            hot=visibility(o,spark.xyz+float3((xi.x-.5)*.24,.05,(xi.y-.5)*.24));
    }
    reflectOut[index]=float4(reflected,area);
    indirectOut[index]=float4(gi,hot);
}
