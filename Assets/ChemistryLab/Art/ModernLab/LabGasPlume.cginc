#include "UnityCG.cginc"
#define CLOUD_COUNT 12

float4 _Color;
float4 _CloudCenters[CLOUD_COUNT];
float4 _CloudWeights[CLOUD_COUNT];
float4 _CloudRect;
float _CloudCount;
float _VesselSurface;
sampler2D _CameraDepthNormalsTexture;

struct v2f
{
    float4 pos : SV_POSITION;
    float4 screen : TEXCOORD0;
    float3 eye : TEXCOORD1;
};

v2f vert(appdata_base v)
{
    v2f o;
    float3 center = UnityObjectToViewPos(_CloudRect.xyz);
    o.eye = center + float3(v.vertex.xy*_CloudRect.w,0.0);
    o.pos = mul(UNITY_MATRIX_P,float4(o.eye,1.0));
    o.screen = ComputeScreenPos(o.pos);
    return o;
}

// All puffs are composited in one pass. A pixel through several puffs
// receives one transparent blend and soft intersection with opaque depth.
float4 frag(v2f i) : SV_Target
{
    float depth = DecodeFloatRG(tex2Dproj(_CameraDepthNormalsTexture,UNITY_PROJ_COORD(i.screen)).zw) * _ProjectionParams.z;
    float3 ray = normalize(i.eye);
    float3 localRay = normalize(mul((float3x3)unity_WorldToObject,mul((float3x3)UNITY_MATRIX_I_V,ray)));
    float opacity = 0.0;
    float3 colorSum = 0.0;
    [loop]
    for (int j = 0; j < (int)_CloudCount; j++)
    {
        float4 cloud = _CloudCenters[j];
        float4 weight = _CloudWeights[j];
        float3 center = UnityObjectToViewPos(cloud.xyz);
        float along = dot(center,ray);
        float radius = max(.001,cloud.w);
        float3 offset = (ray*along-center)/radius;
        float square = dot(offset,offset);
        if (square >= 1.0) continue;
        float edge = (1.0-square)*(1.0-square);
        float noise = .81+.11*sin(dot(offset,float3(7,9,5))+weight.z)
                           +.08*sin(dot(offset,float3(-17,13,7))-weight.z*2.7);
        float front = along - sqrt(1.0-square)*radius*.68;
        float soft = saturate((depth + ray.z*front)/max(.012,radius*1.4));
        float above = smoothstep(0.0,.003,cloud.y+localRay.y*(front-along)-_VesselSurface);
        float strength = edge*noise*weight.x*soft*above;
        float3 normal = offset - ray*sqrt(1.0-square);
        float light = .72+.19*dot(normal,float3(.18,.82,.53));
        float3 tint = lerp(_Color.rgb,float3(.89,.94,.96),weight.y);
        colorSum += tint*light*strength;
        opacity += strength;
    }
    float alpha = min(.76,1.0-exp(-opacity));
    #ifdef LAB_COUNT_OVERDRAW
    clip(alpha-.025);
    return float4(1,0,0,1);
    #else
    clip(alpha-.004);
    return float4(colorSum/max(.001,opacity),alpha);
    #endif
}
