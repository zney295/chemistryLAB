Shader "ChemistryLab/ReadableGlass"
{
    Properties
    {
        _Color ("Glass tint", Color) = (0.86, 0.96, 0.98, 0.05)
        _EdgeTint ("Borosilicate rim tint", Color) = (0.64, 0.90, 0.92, 1.0)
        _EdgeOpacity ("Edge opacity", Range(0, 1)) = 0.56
        _SpecPower ("Specular power", Range(16, 512)) = 220
        _ReflectionBoost ("Reflection boost", Range(0, 2)) = 0.72
        [HideInInspector] _SilverMirror ("Silver film", Range(0,1)) = 0
        [HideInInspector] _Condensation ("Condensation", Range(0, 1)) = 0
        [HideInInspector] _SolutionSurfaceWorldY ("Solution Surface", Float) = 0
        [HideInInspector] _NeckWorldY ("Neck", Float) = 0
    }
    SubShader
    {
        Tags { "Queue"="Transparent+100" "RenderType"="Transparent" "IgnoreProjector"="True" }
        ZWrite Off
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

            fixed4 _Color;
            fixed4 _EdgeTint;
            float _EdgeOpacity;
            float _SpecPower;
            float _ReflectionBoost;
            float _SilverMirror, _Condensation, _SolutionSurfaceWorldY, _NeckWorldY;

            struct v2f
            {
                float4 pos : SV_POSITION;
                float3 normal : TEXCOORD0;
                float3 world : TEXCOORD1;
            };

            v2f vert(appdata_base v)
            {
                v2f o;
                o.pos = UnityObjectToClipPos(v.vertex);
                o.normal = UnityObjectToWorldNormal(v.normal);
                o.world = mul(unity_ObjectToWorld, v.vertex).xyz;
                return o;
            }

            float4 frag(v2f i) : SV_Target
            {
                float3 n = normalize(i.normal);
                float3 view = normalize(_WorldSpaceCameraPos - i.world);
                float ndotv = saturate(dot(n, view));

                // Physical Schlick Fresnel for borosilicate glass (IOR ~1.47 -> F0 ~0.04)
                float fresnel = 0.04 + 0.96 * pow(1.0 - ndotv, 4.2);
                float rimWall = pow(1.0 - ndotv, 2.3);

                // Crisp cubemap reflection from HDR room probe
                float3 reflected = reflect(-view, n);
                // Compensate probe parallax at bench height. The room and the hood
                // each have a finite box, with an infinite fallback for the sky.
                if (unity_SpecCube0_ProbePosition.w > 0.0)
                {
                    float3 side = lerp(unity_SpecCube0_BoxMin.xyz, unity_SpecCube0_BoxMax.xyz, step(0, reflected));
                    float3 travel = abs(side - i.world) / max(abs(reflected), 1e-4);
                    float distanceToWall = min(travel.x, min(travel.y, travel.z));
                    reflected = i.world + reflected * distanceToWall - unity_SpecCube0_ProbePosition.xyz;
                }
                float3 envRefl = DecodeHDR(
                    UNITY_SAMPLE_TEXCUBE_LOD(unity_SpecCube0, reflected, 0.4),
                    unity_SpecCube0_HDR
                );

                // Primary daylight key specular + secondary overhead ceiling strip reflection
                float3 keyDir = normalize(_WorldSpaceLightPos0.xyz);
                float3 halfKey = normalize(keyDir + view);
                float specKey = pow(saturate(dot(n, halfKey)), _SpecPower);
                float specBroad = pow(saturate(dot(n, halfKey)), 32.0) * 0.14;

                float3 topDir = normalize(float3(0.08, 0.98, 0.16));
                float3 halfTop = normalize(topDir + view);
                float specTop = pow(saturate(dot(n, halfTop)), _SpecPower * 0.65);

                // Clear center (readable chemical contents) with subtle borosilicate rim thickness
                float3 glassTint = lerp(_Color.rgb, _EdgeTint.rgb, rimWall * 0.72);
                float3 diffuse = glassTint * (0.35 + 0.35 * saturate(dot(n, keyDir) * 0.5 + 0.5));
                float3 specColor = _LightColor0.rgb * (specKey * 1.45 + specBroad)
                                 + float3(0.95, 0.98, 1.0) * specTop * 0.75;

                // Thin, bright reflections from the windows stay distinct from the
                // transmitted solution. Avoid tinting the whole glass cylinder white.
                float highlights = smoothstep(.48, 1.65, max(envRefl.r, max(envRefl.g, envRefl.b)));
                float3 colour = diffuse * (.60 + .40 * rimWall)
                              + envRefl * (.24 + fresnel * _ReflectionBoost)
                              + specColor;

                float alpha = saturate(_Color.a + rimWall * _EdgeOpacity + fresnel * .34 + (specKey + specTop) * .36 + highlights * .14);
                if (_SilverMirror > .001)
                {
                    // The silver grows from the wetted wall just below the contact line.
                    float band = _SolutionSurfaceWorldY + .002 + .008*_SilverMirror;
                    float wet = 1.0-smoothstep(band-.004,band+.002,i.world.y);
                    float silver = wet*smoothstep(0.0,.92,_SilverMirror);
                    float3 metal = (.095 + envRefl*.94)*float3(1,.986,.955) + specColor*.85;
                    colour = lerp(colour,metal,silver);
                    alpha = lerp(alpha,.985,silver);
                }
                if (_Condensation > .001)
                {
                    float neck = smoothstep(_NeckWorldY-.046, _NeckWorldY, i.world.y);
                    float above = smoothstep(_SolutionSurfaceWorldY+.002, _SolutionSurfaceWorldY+.019, i.world.y);
                    float2 fine = float2(i.world.x+i.world.z*.79,i.world.y) * float2(694,513);
                    float2 cell = floor(fine);
                    float seed = frac(sin(dot(cell,float2(127.1,311.7)))*43758.5453);
                    float2 center = .28+.44*frac(float2(seed,seed*9.79)*float2(17.13,7.21));
                    float size = .19+.18*frac(seed*13.71);
                    float2 q = (frac(fine)-center)/size;
                    float aa = min(.75,.5*fwidth(length(q)));
                    float droplets = (1.0-smoothstep(.82-aa,1.0+aa,length(q))) * smoothstep(.32,.79,seed);
                    float2 glint = q-float2(-.27,.4);
                    float sparkle = exp(-dot(glint,glint)*9.0) + .29*saturate(-q.y);
                    colour += sparkle*droplets*neck*above*_Condensation;
                    float patches = .7+.3*sin(fine.x*.033+sin(fine.y*.061))*cos(fine.y*.049);
                    float fog = _Condensation * neck * above * (patches*.33+droplets*.66);
                    colour = lerp(colour,float3(.67,.78,.81)+specColor*.13,fog*.72);
                    alpha = saturate(alpha+fog*.40);
                }
                return float4(colour, alpha);
            }
            ENDCG
        }
    }
    Fallback Off
}
