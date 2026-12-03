Shader "ChemistryLab/Precipitate"
{
    Properties
    {
        _Color ("Core / Sediment", Color) = (1,1,1,1)
        _Opacity ("Opacity", Range(0,1)) = 1
        [Enum(Granular,0,Gelatinous,1,Flocculent,2,FinePowder,3,Crystalline,4)]
        _Morphology ("Morphology", Float) = 3
        _Metallic ("Metallic", Range(0,1)) = 0
        _Glossiness ("Smoothness", Range(0,1)) = .35
        _CoatingColor ("Deposit", Color) = (1,1,1,1)
        _CoatingCoverage ("Deposit Coverage", Range(0,1)) = 0
        _CoatingGloss ("Deposit Smoothness", Range(0,1)) = .6
        _OxidationColor ("Surface Oxidation", Color) = (1,1,1,1)
        _Oxidation ("Surface Oxidation Coverage", Range(0,1)) = 0
        [HideInInspector] _ZWrite ("Depth Write", Float) = 0
        [HideInInspector] _SurfaceEffect ("Incident surface effect", Float) = 0
    }
    SubShader
    {
        Tags { "Queue"="Transparent-9" "RenderType"="Transparent" "IgnoreProjector"="True" }
        ZWrite [_ZWrite]
        Cull Back
        Blend SrcAlpha OneMinusSrcAlpha
        Pass
        {
            Tags { "LightMode"="ForwardBase" }
            CGPROGRAM
            #pragma target 3.0
            #pragma vertex vert
            #pragma fragment frag
            #include "UnityCG.cginc"
            #include "Lighting.cginc"

            float4 _Color, _CoatingColor, _OxidationColor;
            float _Opacity, _Morphology, _Metallic, _Glossiness, _CoatingCoverage, _CoatingGloss, _Oxidation;
            float _SurfaceEffect;

            struct v2f
            {
                float4 pos : SV_POSITION;
                float3 normal : TEXCOORD0;
                float3 world : TEXCOORD1;
                float3 local : TEXCOORD2;
            };

            v2f vert(appdata_base v)
            {
                v2f o;
                o.pos = UnityObjectToClipPos(v.vertex);
                o.normal = UnityObjectToWorldNormal(v.normal);
                o.world = mul(unity_ObjectToWorld,v.vertex).xyz;
                o.local = v.vertex.xyz;
                return o;
            }

            float3 Hash(float3 p)
            {
                p = frac(p * float3(.1031,.1030,.0973));
                p += dot(p,p.yxz+33.33);
                return frac((p.xxy+p.yxx)*p.zyx);
            }

            float4 frag(v2f i) : SV_Target
            {
                if (_SurfaceEffect > .5)
                {
                    float radius = length(i.local.xz);
                    float turbulence = .09*sin(dot(i.local.xz,float2(24.0,16.0)))
                        + .07*cos(dot(i.local.xz,float2(-19.0,31.0)));
                    if (_SurfaceEffect < 1.5)
                    {
                        float ash = (1.0-smoothstep(.25,.91,radius+turbulence))*(.77+turbulence);
                        return float4(_Color.rgb,ash*_Opacity);
                    }
                    float ripple = smoothstep(.63,.77,radius) * (1.0-smoothstep(.79,.93,radius+turbulence*.40));
                    return float4(_Color.rgb,ripple*_Opacity);
                }
                float3 n = normalize(i.normal);
                float3 v = normalize(_WorldSpaceCameraPos-i.world);
                float3 l = normalize(_WorldSpaceLightPos0.xyz);
                float3 overhead = normalize(float3(.14,.99,.11));
                float3 cells = i.world * 570.0;
                float3 grain = Hash(floor(cells));
                float crystal = step(3.5,_Morphology);
                float gel = 1.0-step(.5,abs(_Morphology-1.0));
                float floc = 1.0-step(.5,abs(_Morphology-2.0));

                // Deposit grows in patches on the surface of the original fragment.
                float depositPattern = .50+.29*sin(i.local.x*33.0+i.local.z*8.0)+.20*sin(i.local.y*24.0);
                float deposited = smoothstep(depositPattern-.13,depositPattern+.07,_CoatingCoverage);
                float surfaceNoise = .83+.17*grain.x - floc*.12*sin(cells.x*.24+sin(cells.z*.32));
                float3 baseColor = lerp(_Color.rgb,_CoatingColor.rgb,deposited);
                baseColor = lerp(baseColor,_OxidationColor.rgb,_Oxidation*smoothstep(.3,.95,n.y));
                float metallic = lerp(_Metallic,.89,deposited);
                float smoothness = lerp(_Glossiness,_CoatingGloss,deposited);
                float sparkle = max(crystal,deposited*smoothstep(.66,.86,_CoatingGloss));
                float2 gelRelief = float2(sin(cells.x*.26+sin(cells.z*.43)),cos(cells.z*.30+sin(cells.x*.38)));
                float3 facetNormal = normalize(n+(grain-.5)*lerp(.10,.87,sparkle)
                    +float3(gelRelief.x,0,gelRelief.y)*gel*.13);
                float fresnel = pow(1.0-saturate(dot(v,n)),4.0);
                float spec = pow(saturate(dot(facetNormal,normalize(l+v))),lerp(13.0,124.0,smoothness));
                float glint = pow(saturate(dot(facetNormal,normalize(overhead+v))),104.0);
                float aliasFade = 1.0-saturate(max(length(ddx(cells)),length(ddy(cells)))*.40);
                float3 reflected = DecodeHDR(UNITY_SAMPLE_TEXCUBE_LOD(unity_SpecCube0,
                    reflect(-v,facetNormal),lerp(4.0,1.0,smoothness)), unity_SpecCube0_HDR);
                float body = .50+.47*saturate(dot(n,l))+.14*gel*pow(saturate(dot(v,-l)),2.0);
                float wetDepth = smoothstep(0.0,.83,i.local.y);
                float wetDensity = .86+.14*gelRelief.x*gelRelief.y;
                float3 color = baseColor*body*lerp(surfaceNoise,wetDensity,gel);
                color += reflected*lerp(.11,baseColor*.72,metallic)*(fresnel*.56+.44);
                color += (lerp(float3(.92,.96,1),baseColor,metallic*.66)*spec*.36
                    + lerp(float3(1,1,1),baseColor,.44)*glint*aliasFade*sparkle*1.26);
                float alpha = saturate(_Opacity*lerp(1.0,lerp(.42,1.0,wetDepth)*wetDensity,gel) + gel*fresnel*.07);
                return float4(color,alpha);
            }
            ENDCG
        }
    }
    Fallback Off
}
