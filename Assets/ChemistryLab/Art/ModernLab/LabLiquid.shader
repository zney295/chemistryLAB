Shader "ChemistryLab/ChemicalLiquid"
{
    Properties
    {
        _Color ("Mixed Solution", Color) = (1,1,1,0.24)
        _Glossiness ("Smoothness", Range(0,1)) = .84
        _MeniscusBoost ("Meniscus Highlight", Range(0,1)) = .44
        _Subsurface ("Suspension Scattering", Range(0,1)) = .36
        [HideInInspector] _LiquidBounds ("Bottom, Surface, Surface Radius, Base Radius", Vector) = (0,0,0,0)
        [HideInInspector] _Absorbance ("RGB Absorbance at Reference Path", Vector) = (0,0,0,0)
        [HideInInspector] _BeforePourAbsorbance ("Absorbance Before Pour", Vector) = (0,0,0,0)
        [HideInInspector] _SecondaryAbsorbance ("Incoming Absorbance", Vector) = (0,0,0,0)
        [HideInInspector] _BeforePourColor ("Before Pour", Color) = (1,1,1,1)
        [HideInInspector] _SecondaryColor ("Incoming Reagent", Color) = (1,1,1,1)
        [HideInInspector] _SedimentTint ("Suspended Particles", Color) = (1,1,1,1)
        [HideInInspector] _SurfaceTint ("Oxidized Suspension at Meniscus", Color) = (1,1,1,1)
        [HideInInspector] _SurfaceOxidation ("Oxidized Suspension Coverage", Range(0,1)) = 0
        [HideInInspector] _MixProgress ("Pour Dispersion", Range(0,1)) = 1
        [HideInInspector] _Turbidity ("Suspended Material", Range(0,1)) = 0
        [HideInInspector] _SedimentGradient ("Settling Gradient", Range(0,1)) = 0
        [HideInInspector] _Viscosity ("Relative Viscosity", Float) = 1
        [HideInInspector] _EffervescenceFoam ("Meniscus Foam", Range(0,1)) = 0
        [HideInInspector] _Motion ("Motion", Range(0,1)) = 0
        [HideInInspector] _VisualTime ("Scaled Vessel Time", Float) = 0
        [HideInInspector] _Convection ("Convection", Range(0,1)) = 0
    }
    SubShader
    {
        Tags { "Queue"="Transparent" "RenderType"="Transparent" "IgnoreProjector"="True" }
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

            float4 _Color, _LiquidBounds, _BeforePourColor, _SecondaryColor, _SedimentTint, _SurfaceTint;
            float3 _Absorbance, _BeforePourAbsorbance, _SecondaryAbsorbance;
            float _Glossiness, _MeniscusBoost, _Subsurface, _MixProgress, _Turbidity;
            float _SedimentGradient, _Viscosity, _EffervescenceFoam, _Motion, _VisualTime, _Convection;
            float _SurfaceOxidation;

            struct v2f
            {
                float4 pos : SV_POSITION;
                float3 world : TEXCOORD0;
                float3 normal : TEXCOORD1;
                float3 local : TEXCOORD2;
            };

            v2f vert(appdata_base v)
            {
                v2f o;
                o.pos = UnityObjectToClipPos(v.vertex);
                o.world = mul(unity_ObjectToWorld, v.vertex).xyz;
                o.normal = UnityObjectToWorldNormal(v.normal);
                o.local = v.vertex.xyz;
                return o;
            }

            // Approximate the ray's exit from the tapered inner flask and its two
            // caps. Grazing rays see a shorter path than rays through the centre.
            float OpticalPath(float3 p, float3 d)
            {
                float bottom = _LiquidBounds.x;
                float surface = _LiquidBounds.y;
                float slope = (_LiquidBounds.z - _LiquidBounds.w) / max(.002, surface - bottom);
                float radius = max(length(p.xz), _LiquidBounds.w + slope * (p.y - bottom));
                float radialSlope = slope * d.y;
                float a = dot(d.xz,d.xz) - radialSlope * radialSlope;
                float b = dot(p.xz,d.xz) - radius * radialSlope;
                float c = dot(p.xz,p.xz) - radius * radius;
                float side = .15;
                if (a > .0001)
                    side = max(0.0, (-b + sqrt(max(0.0, b*b - a*c))) / a);
                float cap = d.y < -.0001 ? (p.y - bottom) / -d.y
                          : d.y > .0001 ? (surface + .00055 - p.y) / d.y : .15;
                return clamp(min(side, cap), .00025, .15);
            }

            float4 frag(v2f i) : SV_Target
            {
                float3 view = normalize(_WorldSpaceCameraPos - i.world);
                float3 n = normalize(i.normal);
                float3 light = normalize(_WorldSpaceLightPos0.xyz);
                float3 topLight = normalize(float3(.07, .98, .17));
                float height = saturate((i.local.y - _LiquidBounds.x) / max(.001, _LiquidBounds.y - _LiquidBounds.x));
                float top = smoothstep(.4,.96,n.y) * smoothstep(.82,.99,height);
                float time = _VisualTime / sqrt(max(1.0, _Viscosity));
                float2 position = i.local.xz;
                float2 ripple = float2(sin(dot(position,float2(225,117)) - time*6.0),
                                       cos(dot(position,float2(-149,210)) + time*4.5));
                n = normalize(n + float3(ripple.x,0,ripple.y) * top * _Motion * (.013 + .014*_Convection));

                float3 baseColor = _Color.rgb;
                float3 absorption = _Absorbance;
                float mixNoise = 0.0;
                if (_MixProgress < .999)
                {
                    float angle = height*5.5 + time*3.1;
                    float2 streakCenter = float2(cos(angle), sin(angle)) * (.013 + .003*sin(height*12));
                    float spread = lerp(.006,.051,smoothstep(0.0,1.0,_MixProgress));
                    float2 relative = position - streakCenter;
                    float trail = exp(-dot(relative,relative) / (spread*spread));
                    float pouredDepth = smoothstep(0.0,.35,height - (1.0-_MixProgress*1.87) + .16);
                    mixNoise = trail * pouredDepth;
                    float homogenized = smoothstep(.28,1.0,_MixProgress);
                    baseColor = lerp(lerp(_BeforePourColor.rgb,_SecondaryColor.rgb,mixNoise),baseColor,homogenized);
                    absorption = lerp(lerp(_BeforePourAbsorbance,_SecondaryAbsorbance,mixNoise),absorption,homogenized);
                }

                float definedBounds = step(.001,_LiquidBounds.w);
                float3 ray = normalize(mul((float3x3)unity_WorldToObject,-view));
                float path = OpticalPath(i.local,ray) / .09;
                float3 transmission = exp2(-3.321928 * absorption * path);
                float clarity = dot(transmission, float3(.25,.5,.25));
                float bottomCloud = pow(1.0-height,1.8);
                float suspension = saturate(_Turbidity * lerp(1.0,.18 + .96*bottomCloud,_SedimentGradient));
                suspension *= .84 + .28*mixNoise + .06*sin(i.local.y*112 + position.x*67 + time*_Motion*_Convection);
                float scattering = saturate(1.0 - exp(-3.2 * suspension * path));

                float rim = pow(1.0 - saturate(dot(n,view)), 3.0);
                float shine = lerp(26.0,185.0,_Glossiness);
                float spec = pow(saturate(dot(n,normalize(light+view))),shine) * (.24+.37*_Glossiness);
                float specTop = pow(saturate(dot(n,normalize(topLight+view))),shine*.64) * top*.35;
                float3 env = DecodeHDR(UNITY_SAMPLE_TEXCUBE_LOD(unity_SpecCube0,
                    reflect(-view,n),lerp(4.5,.85,_Glossiness)), unity_SpecCube0_HDR);
                float radialEdge = smoothstep(.80,.994,length(position)/max(.001,_LiquidBounds.z));
                float meniscus = max(rim*.16,radialEdge*top*.31) * _MeniscusBoost;

                float foamRim = smoothstep(.902,.997,length(position)/max(.001,_LiquidBounds.z));
                float flecks = sin(dot(position,float2(890.0,1140.0))+2.8*sin(position.y*430.0))
                             * cos(dot(position,float2(-1470.0,933.0)));
                float foam = _EffervescenceFoam * top * foamRim * smoothstep(-.19,.75,flecks);
                float3 suspensionTint = lerp(_SedimentTint.rgb,_SurfaceTint.rgb,
                    _SurfaceOxidation*smoothstep(.67,1.0,height));
                float3 tint = lerp(baseColor, suspensionTint, scattering * (.68+.27*_Subsurface));
                float diffuse = .62+.20*saturate(dot(n,light));
                float3 color = tint*diffuse + env*(.047+rim*.13) + _LightColor0.rgb*(spec+specTop)
                             + meniscus + float3(.92,.96,1.0)*foam*.39;
                float opticalAlpha = .042 + (1.0-clarity)*.76 + scattering*.72;
                float opacity = lerp(_Color.a,opticalAlpha,definedBounds);
                return float4(color,saturate(opacity + meniscus*.46 + spec*.19 + foam*.58));
            }
            ENDCG
        }
    }
    Fallback Off
}
