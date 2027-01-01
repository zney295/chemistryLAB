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

            float Noise2D(float2 p)
            {
                float2 cell = floor(p);
                float2 f = frac(p);
                f = f*f*(3.0-2.0*f);
                float a = lerp(Hash(float3(cell,0)).x,Hash(float3(cell+float2(1,0),0)).x,f.x);
                float b = lerp(Hash(float3(cell+float2(0,1),0)).x,Hash(float3(cell+1,0)).x,f.x);
                return lerp(a,b,f.y);
            }

            float4 frag(v2f i) : SV_Target
            {
                if (_SurfaceEffect > .5)
                {
                    float radius = length(i.local.xz);
                    float2 p = i.local.xz;
                    float soot = .55*Noise2D(p*4.8)+.30*Noise2D(p*13.1)+.15*Noise2D(p*38.3);
                    float fade = 1.0-smoothstep(.64,.99,radius);
                    if (_SurfaceEffect < 1.5)
                    {
                        float ash = exp(-3.7*radius*radius)*(.46+.64*soot)*fade;
                        float3 charred = lerp(_Color.rgb,float3(.17,.098,.049),radius*soot);
                        return float4(charred,saturate(ash)*_Opacity);
                    }
                    float front = (radius-.77+(soot-.5)*.07)/.086;
                    return float4(_Color.rgb,exp(-front*front)*_Opacity*fade*smoothstep(.61,.7,radius));
                }
                float3 n = normalize(i.normal);
                float3 v = normalize(_WorldSpaceCameraPos-i.world);
                float3 l = normalize(_WorldSpaceLightPos0.xyz);
                float3 overhead = normalize(float3(.14,.99,.11));
                float3 cells = i.world * 570.0;
                float3 grain = Hash(floor(cells + .37*sin(cells.zxy)));
                float crystal = step(3.5,_Morphology);
                float gel = 1.0-step(.5,abs(_Morphology-1.0));
                float floc = 1.0-step(.5,abs(_Morphology-2.0));

                // Deposit grows in patches on the surface of the original fragment.
                float2 patchUV = i.local.xz+float2(.55,-.62)*i.local.y;
                float depositPattern = .14+.51*Noise2D(patchUV*6.3)+.26*grain.g;
                float deposited = smoothstep(depositPattern-.09,depositPattern+.07,_CoatingCoverage);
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
                float body = .62+.40*saturate(dot(n,l))+.23*crystal+.16*deposited+.14*gel*pow(saturate(dot(v,-l)),2.0);
                float wetDepth = smoothstep(0.0,.83,i.local.y);
                float wetDensity = .86+.14*gelRelief.x*gelRelief.y;
                float3 color = baseColor*body*lerp(surfaceNoise,wetDensity,gel);
                color += reflected*lerp(.11,baseColor*.72,metallic)*(fresnel*.56+.44);
                color += (lerp(float3(.92,.96,1),baseColor,metallic*.66)*spec*.36
                    + lerp(float3(1,1,1),baseColor,.44)*glint*aliasFade*sparkle*1.26);
                color += baseColor*deposited*(.18+.65*reflected)
                    + sparkle*aliasFade*pow(saturate(dot(facetNormal,normalize(v+overhead))),37.0)
                    * float3(1,.84,.46)*.75;
                float alpha = saturate(_Opacity*lerp(1.0,lerp(.36,.86,wetDepth)*wetDensity,gel) + gel*fresnel*.07);
                return float4(color,alpha);
            }
            ENDCG
        }
    }
    Fallback Off
}
