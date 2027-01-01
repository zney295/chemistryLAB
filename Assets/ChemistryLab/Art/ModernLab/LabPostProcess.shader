Shader "ChemistryLab/PostProcess"
{
    Properties
    {
        _MainTex ("Source", 2D) = "white" {}
        _BloomTex ("Bloom", 2D) = "black" {}
        _AoTex ("AO", 2D) = "white" {}
        _Exposure ("Exposure", Range(0.5, 2.0)) = 1.04
        _BloomThreshold ("Bloom Threshold", Range(0.5, 3.0)) = 1.12
        _BloomSoftKnee ("Bloom Soft Knee", Range(0.05, 1.0)) = 0.45
        _BloomIntensity ("Bloom Intensity", Range(0.0, 1.5)) = 0.22
        _AoStrength ("AO Strength", Range(0.0, 1.5)) = 0.52
        _AoRadius ("AO Radius", Range(0.05, 1.0)) = 0.28
        _Saturation ("Saturation", Range(0.5, 1.5)) = 1.07
        _Contrast ("Contrast", Range(0.8, 1.3)) = 1.04
        _Vignette ("Vignette", Range(0.0, 0.5)) = 0.10
    }

    CGINCLUDE
    #include "UnityCG.cginc"

    sampler2D _MainTex;
    float4 _MainTex_TexelSize;
    sampler2D _BloomTex;
    float4 _BloomTex_TexelSize;
    sampler2D _AoTex;
    float4 _AoTex_TexelSize;
    sampler2D _CameraDepthNormalsTexture;

    float2 _ViewScale;
    float _Exposure;
    float _BloomThreshold;
    float _BloomSoftKnee;
    float _BloomIntensity;
    float _AoStrength;
    float _AoRadius;
    float _Saturation;
    float _Contrast;
    float _Vignette;

    struct v2f
    {
        float4 pos : SV_POSITION;
        float2 uv : TEXCOORD0;
    };

    v2f vert(appdata_img v)
    {
        v2f o;
        o.pos = UnityObjectToClipPos(v.vertex);
        o.uv = v.texcoord;
        return o;
    }

    // Fast deterministic spatial hash (no external noise texture required)
    float hash12(float2 p)
    {
        float3 p3 = frac(float3(p.xyx) * 0.1031);
        p3 += dot(p3, p3.yzx + 33.33);
        return frac((p3.x + p3.y) * p3.z);
    }

    // Decode linear eye depth & view-space normal from Unity DepthNormals buffer
    void SampleDepthNormal(float2 uv, out float eyeDepth, out float3 viewNormal)
    {
        float4 dn = tex2D(_CameraDepthNormalsTexture, uv);
        float depth01;
        DecodeDepthNormal(dn, depth01, viewNormal);
        eyeDepth = depth01 * _ProjectionParams.z;
    }

    // Pass 0: Lightweight screen-space contact AO
    fixed4 fragAO(v2f i) : SV_Target
    {
        float centerDepth;
        float3 centerNormal;
        SampleDepthNormal(i.uv, centerDepth, centerNormal);

        // Skip distant background / sky
        if (centerDepth > 26.0 || centerDepth < 0.05)
        {
            return fixed4(1, 1, 1, 1);
        }

        float angle = hash12(i.uv * _ScreenParams.xy) * 6.2831853;
        float ca = cos(angle), sa = sin(angle);
        float2x2 rot = float2x2(ca, -sa, sa, ca);

        // Project a world-space radius, limiting the footprint on nearby hands/glass.
        float2 viewRay = (i.uv - .5) * _ViewScale;
        float radius = min(_AoRadius, centerDepth * _ViewScale.y * .052);
        float2 texel = radius / (centerDepth * _ViewScale);

        static const float2 KERNEL[12] = {
            float2( 0.24,  0.14), float2(-0.18,  0.29), float2(-0.34, -0.11), float2( 0.12, -0.37),
            float2( 0.56,  0.21), float2(-0.26,  0.58), float2(-0.62, -0.25), float2( 0.29, -0.64),
            float2( 0.88, -0.22), float2( 0.19,  0.91), float2(-0.92,  0.18), float2(-0.24, -0.89)
        };

        float occ = 0.0;
        float bias = .0009 + centerDepth * .00065;

        [unroll]
        for (int k = 0; k < 12; k++)
        {
            float2 offs = mul(rot, KERNEL[k]) * texel;
            float2 suv = saturate(i.uv + offs);
            float sampleDepth;
            float3 sampleNormal;
            SampleDepthNormal(suv, sampleDepth, sampleNormal);

            // Only neighbours above the local tangent plane can occlude it.
            // Unity view space looks along -Z. Reject coplanar slopes and distant silhouettes.
            float dz = centerDepth - sampleDepth;
            float3 delta = float3((suv - i.uv) * _ViewScale * sampleDepth - viewRay * dz, dz);
            float d2 = max(dot(delta, delta), 1e-7);
            float horizon = saturate((dot(centerNormal, delta) - bias) * rsqrt(d2) - .045);
            float falloff = saturate(1.0 - d2 / (radius * radius));
            occ += horizon * falloff;
        }

        float ao = 1.0 - min(.56, occ * (_AoStrength * 2.8 / 12.0));
        // Smooth distance fade so far room walls stay clean
        ao = lerp(ao, 1.0, smoothstep(14.0, 24.0, centerDepth));
        return fixed4(ao, ao, ao, 1.0);
    }

    // Pass 1: Edge-preserving separable bilateral AO blur
    float2 _BlurDir;
    fixed4 fragAOBlur(v2f i) : SV_Target
    {
        float centerDepth;
        float3 centerNormal;
        SampleDepthNormal(i.uv, centerDepth, centerNormal);

        float sum = tex2D(_MainTex, i.uv).r * 0.28;
        float wSum = 0.28;

        static const float WEIGHTS[3] = { 0.22, 0.10, 0.04 };
        [unroll]
        for (int k = 1; k <= 3; k++)
        {
            float2 d = _BlurDir * _MainTex_TexelSize.xy * (k * 1.4);
            [unroll]
            for (int s = -1; s <= 1; s += 2)
            {
                float2 suv = saturate(i.uv + d * s);
                float sd;
                float3 sn;
                SampleDepthNormal(suv, sd, sn);
                float depthWeight = exp(-abs(centerDepth - sd) * (20.0 / max(centerDepth, .5)));
                float w = WEIGHTS[k - 1] * depthWeight * saturate(dot(centerNormal, sn));
                sum += tex2D(_MainTex, suv).r * w;
                wSum += w;
            }
        }
        float ao = sum / max(wSum, 1e-4);
        return fixed4(ao, ao, ao, 1.0);
    }

    // Pass 2: HDR Bloom Prefilter (soft knee threshold, ignores UI <= 1.0)
    float4 fragBloomPrefilter(v2f i) : SV_Target
    {
        float3 c = tex2D(_MainTex, i.uv).rgb;
        c = min(c, 12.0); // clamp fireflies
        float br = max(c.r, max(c.g, c.b));
        float knee = _BloomThreshold * _BloomSoftKnee + 1e-5;
        float soft = clamp(br - _BloomThreshold + knee, 0.0, 2.0 * knee);
        soft = (soft * soft) / (4.0 * knee + 1e-5);
        float contrib = max(soft, br - _BloomThreshold) / max(br, 1e-5);
        return float4(c * contrib, 1.0);
    }

    // Pass 3: 4-tap box downsample (anti-flicker Kawase)
    float4 fragDownsample(v2f i) : SV_Target
    {
        float2 d = _MainTex_TexelSize.xy;
        float3 c = tex2D(_MainTex, i.uv + float2(-d.x, -d.y)).rgb
                 + tex2D(_MainTex, i.uv + float2( d.x, -d.y)).rgb
                 + tex2D(_MainTex, i.uv + float2(-d.x,  d.y)).rgb
                 + tex2D(_MainTex, i.uv + float2( d.x,  d.y)).rgb;
        return float4(c * 0.25, 1.0);
    }

    // Pass 4: 9-tap tent upsample (additive blend onto previous mip)
    float4 fragUpsample(v2f i) : SV_Target
    {
        float2 d = _MainTex_TexelSize.xy * 1.25;
        float3 c = tex2D(_MainTex, i.uv).rgb * 4.0
                 + (tex2D(_MainTex, i.uv + float2(-d.x, 0)).rgb
                  + tex2D(_MainTex, i.uv + float2( d.x, 0)).rgb
                  + tex2D(_MainTex, i.uv + float2(0, -d.y)).rgb
                  + tex2D(_MainTex, i.uv + float2(0,  d.y)).rgb) * 2.0
                 + tex2D(_MainTex, i.uv + float2(-d.x, -d.y)).rgb
                 + tex2D(_MainTex, i.uv + float2( d.x, -d.y)).rgb
                 + tex2D(_MainTex, i.uv + float2(-d.x,  d.y)).rgb
                 + tex2D(_MainTex, i.uv + float2( d.x,  d.y)).rgb;
        return float4(c * (1.0 / 16.0), 1.0);
    }

    // Narkowicz ACES Filmic Tone Mapping
    float3 ACESFilm(float3 x)
    {
        const float a = 2.51;
        const float b = 0.03;
        const float c = 2.43;
        const float d = 0.59;
        const float e = 0.14;
        return saturate((x * (a * x + b)) / (x * (c * x + d) + e));
    }

    // Pass 5: Composite (Contact AO + HDR Bloom + ACES Tone Mapping + Lab Color Grading + Vignette)
    float4 fragComposite(v2f i) : SV_Target
    {
        float4 src = tex2D(_MainTex, i.uv);
        float3 col = src.rgb;

        // Apply contact AO selectively so bright emissives/speculars are preserved
        if (_AoStrength > 0.001)
        {
            float2 depthUV = i.uv;
            #if UNITY_UV_STARTS_AT_TOP
                if (_MainTex_TexelSize.y < 0) depthUV.y = 1.0 - depthUV.y;
            #endif
            float ao = tex2D(_AoTex, depthUV).r;
            float lum = dot(col, float3(0.2126, 0.7152, 0.0722));
            float aoMask = lerp(ao, 1.0, smoothstep(0.65, 1.35, lum));
            col *= aoMask;
        }

        // Add soft multi-mip HDR bloom
        if (_BloomIntensity > 0.001)
        {
            float3 bloom = tex2D(_BloomTex, i.uv).rgb;
            col += bloom * _BloomIntensity;
        }

        // Exposure & subtle architectural daylight warmth/cool split-tone balance
        col *= _Exposure;
        col = ACESFilm(col);

        // Clean laboratory micro-contrast & natural chemical color saturation (Linear space)
        float postLum = dot(col, float3(0.2126, 0.7152, 0.0722));
        col = max(lerp(float3(postLum, postLum, postLum), col, _Saturation), 0.0);
        col = saturate(pow(max(col, 1e-5), _Contrast));

        // Subtle optical vignette
        float2 centered = i.uv - 0.5;
        float vig = 1.0 - dot(centered, centered) * (_Vignette * 2.4);
        col *= saturate(vig);

        return float4(col, src.a);
    }
    ENDCG

    SubShader
    {
        Cull Off ZWrite Off ZTest Always

        // 0: SSAO
        Pass
        {
            CGPROGRAM
            #pragma target 3.0
            #pragma vertex vert
            #pragma fragment fragAO
            ENDCG
        }
        // 1: Bilateral AO Blur
        Pass
        {
            CGPROGRAM
            #pragma target 3.0
            #pragma vertex vert
            #pragma fragment fragAOBlur
            ENDCG
        }
        // 2: Bloom Prefilter
        Pass
        {
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment fragBloomPrefilter
            ENDCG
        }
        // 3: Bloom Downsample
        Pass
        {
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment fragDownsample
            ENDCG
        }
        // 4: Bloom Upsample (Additive)
        Pass
        {
            Blend One One
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment fragUpsample
            ENDCG
        }
        // 5: Final Composite + ACES Tone Mapping
        Pass
        {
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment fragComposite
            ENDCG
        }
    }
    Fallback Off
}
