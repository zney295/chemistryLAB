// Standalone test harness only. Do not paste this file into a Custom node.
float2 pathLen(float3 P,float3 D,float4 Shape,float LimitCm,float3 Up,float2 Levels){
#include "Path.hlsl"
}
float4 beer(float2 PathCm,float3 A,float3 B,float Turbidity,float RefCm){
#include "Liquid.hlsl"
}
float4 wall(float3 Tint1mm,float SilverMirrorCoverage,float Noise01,float IOR,float NoV,float WallMm,float FastPath){
#include "Glass.hlsl"
}
float3 cap(float2 XY,float WidthCm,float RadiusCm,float RiseCm){
#include "Meniscus.hlsl"
}
float3 caustic(float2 UV,float3 TransmissionRGB,float3 KeyRGB,float Motion,float PhaseRad,float Contact,float FillFraction,float Gain){
#include "Caustic.hlsl"
}
cbuffer InputData {float4 shape,levels,aqueous,organic,lightRGB,glassTint,properties;};
float4 vs(uint i:SV_VertexID):SV_Position{
    return float4(i==2?3:-1,i==1?3:-1,0,1);
}
struct Quad {float4 pos:SV_Position; float2 uv:TEXCOORD0;};
Quad quadVS(uint i:SV_VertexID,uint n:SV_InstanceID){
    Quad q;
    q.uv=float2(i&1,i>>1);
    float2 px=float2(64+150*(n%10),260+160*(n/10))+128*q.uv;
    q.pos=float4(px/float2(816,-459)+float2(-1,1),0,1);
    return q;
}
float4 quadPS(Quad q):SV_Target{
    return float4(caustic(q.uv,glassTint.rgb,lightRGB.rgb,properties.x,properties.y,properties.z,properties.w,lightRGB.w),1);
}
float4 ps(float4 pos:SV_Position):SV_Target{
    float2 uv=pos.xy/float2(1632,918);
    float3 p=float3(-6,uv.x*10-5,uv.y*10);
    float3 d=normalize(float3(1,0.12*uv.x,0.2*uv.y));
    float3 up=float3(0,0,1);
#if MODE == 1
    return wall(glassTint.rgb,properties.x,uv.x,properties.y,uv.y,properties.z,properties.w);
#elif MODE == 2
    return beer(pathLen(p,d,shape,levels.z,up,levels.xy),aqueous.rgb,organic.rgb,aqueous.w,organic.w);
#elif MODE == 3
    return float4(caustic(uv,glassTint.rgb,lightRGB.rgb,properties.x,properties.y,properties.z,properties.w,lightRGB.w),1);
#elif MODE == 4
    return float4(cap(uv*8-4,0.2,4,0.1),1);
#elif MODE == 5
    // Z 0..10, R 4..2, liquid to 8, lower phase to 6.
    int i=int(pos.x);
    p=float3(-6,0,5); d=float3(1,0,0);
    float lim=20;
    float4 f=float4(0,10,4,2);
    float2 h=float2(8,6);
    if(i==1) p.y=3;
    if(i==2) { p=float3(0,0,12); d=float3(0,0,-1); }
    if(i==3) { p=float3(0,0,-2); d=float3(0,0,1); }
    if(i==4) lim=5;
    if(i==5) h.x=0;
    if(i==6) f.w=4;
    if(i==7) { p=float3(4,0,0); d=normalize(float3(-0.2,0,1)); f.w=6; }
    if(i==8) { p=float3(0,0,12); d=float3(0,0,-1); p.x=3; }
    if(i==9) { up=float3(1,0,0); h=float2(2,-1); }
    if(i==10) return beer(float2(2,3),float3(1,0,0),float3(0,1,0),0,1);
    if(i==11) return beer(float2(0,0),1,1,1,1);
    if(i==12) return float4(caustic(uv,1,1,1,1,1,0,1),1);
    if(i==13) return float4(cap(float2(4,0),0.2,4,0.1),1);
    return float4(pathLen(p,d,f,lim,up,h),0,1);
#else
    return float4(uv,0.1,1);
#endif
}
