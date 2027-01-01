#include "UnityCG.cginc"
#define CLOUD_COUNT 20

float4 _Color;
float4 _CloudCenters[CLOUD_COUNT];
float4 _CloudWeights[CLOUD_COUNT];
float4 _CloudRect;
float _CloudCount;
float _VesselSurface, _VisualTime;

float4 HashCorners(float4 h)
{
    h = frac(h*.1031);
    h *= h+33.33;
    return frac(h*(h+h));
}

float ValueNoise(float3 p)
{
    float3 cell = floor(p);
    float3 f = frac(p);
    f = f*f*(3.0-2.0*f);
    float4 h = dot(cell,float3(1,57,113))+float4(0,1,57,58);
    float4 v = lerp(HashCorners(h),HashCorners(h+113),f.z);
    return lerp(lerp(v.x,v.y,f.x),lerp(v.z,v.w,f.x),f.y);
}

float PlumeFbm(float3 p)
{
    float a = ValueNoise(p);
    p = p.zxy*2.13 + a*1.35;
    return .55*a + .30*ValueNoise(p) + .15*ValueNoise(p.yzx*2.07+17.3);
}
UNITY_DECLARE_DEPTH_TEXTURE(_CameraDepthTexture);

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
    float depth = LinearEyeDepth(SAMPLE_DEPTH_TEXTURE_PROJ(_CameraDepthTexture, UNITY_PROJ_COORD(i.screen)));
    float3 ray = normalize(i.eye);
    float3 localRay = normalize(mul((float3x3)unity_WorldToObject,mul((float3x3)UNITY_MATRIX_I_V,ray)));
    float3 origin = mul(unity_WorldToObject,float4(_WorldSpaceCameraPos,1)).xyz;
    float depthSum = 0.0;
    float opacity = 0.0;
    float3 colorSum = 0.0;
    [loop]
    for (int j = 0; j < (int)_CloudCount; j++)
    {
        float4 cloud = _CloudCenters[j];
        float4 weight = _CloudWeights[j];
        // Elongate kernels up the neck and along the outflow. Integrate
        // the projected cross section in the flask's local coordinate system.
        float3 axes = cloud.www * float3(1,1.65,1.18);
        axes.z += min(.027,abs(cloud.z)*.65);
        float3 d = localRay/axes;
        float3 delta = (cloud.xyz-origin)/axes;
        float along = dot(delta,d)/dot(d,d);
        float3 offset = d*along-delta;
        float square = dot(offset,offset);
        if (square >= 1.0 || along < 0.0) continue;
        float chord = sqrt((1.0-square)/dot(d,d));
        float front = along-chord;
        float soft = saturate((depth+ray.z*front)/max(.004,2.0*chord));
        float midY = origin.y+localRay.y*along;
        float span = max(.001,abs(localRay.y)*chord);
        float above = saturate((midY+span-_VesselSurface)/(2.0*span));
        float strength = (1.0-square)*sqrt(1.0-square)*weight.x*soft*above;
        float light = .82+.14*offset.y;
        float3 tint = lerp(_Color.rgb,float3(.89,.94,.96),weight.y);
        depthSum += along*strength;
        colorSum += tint*light*strength;
        opacity += strength;
    }
    clip(opacity-.002);
    // Evaluate turbulence once per covered pixel in a shared advecting field,
    // so consecutive lobes have no independent texture seams.
    float3 p = origin + localRay*(depthSum/max(.001,opacity));
    float3 field = p*39.0 + float3(.31,-1.36,.28)*_VisualTime;
    float noise = PlumeFbm(field);
    float density = smoothstep(.13,.84,noise)*1.13+.21;
    float alpha = min(.87,1.0-exp(-opacity*density));
    #ifdef LAB_COUNT_OVERDRAW
    clip(alpha-.025);
    return float4(1,0,0,1);
    #else
    clip(alpha-.004);
    return float4(colorSum/max(.001,opacity),alpha);
    #endif
}
