Shader "ChemistryLab/ChemicalLiquid"
{
    Properties
    {
        _Color ("Mixed Solution", Color) = (1,1,1,0.24)
        _Glossiness ("Smoothness", Range(0,1)) = .84
        _MeniscusBoost ("Meniscus Highlight", Range(0,1)) = .44
        _Subsurface ("Suspension Scattering", Range(0,1)) = .36
        [HideInInspector] _LiquidBounds ("Bottom, Surface, Surface Radius, Base Radius", Vector) = (0,0,0,0)
        [HideInInspector] _OrganicLayerFraction ("Upper phase height", Range(0,1)) = 0
        [HideInInspector] _OrganicLayerColor ("Upper phase", Color) = (1,1,1,1)
        [HideInInspector] _OrganicLayerAbsorbance ("Upper optical depth", Vector) = (0,0,0,0)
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
        [HideInInspector] _PourImpact ("Pour surface displacement", Range(0,1)) = 0
        [HideInInspector] _VisualTime ("Scaled Vessel Time", Float) = 0
        [HideInInspector] _Convection ("Convection", Range(0,1)) = 0
    }
    SubShader
    {
        Tags { "Queue"="Transparent" "RenderType"="Transparent" "IgnoreProjector"="True" }
        ZWrite Off
        Cull Back
        CGINCLUDE
            float _OrganicLayerFraction;
            float4 _OrganicLayerColor;
            float3 _OrganicLayerAbsorbance;
            #include "UnityCG.cginc"
            #include "Lighting.cginc"

            float4 _Color, _LiquidBounds, _BeforePourColor, _SecondaryColor, _SedimentTint, _SurfaceTint;
            float3 _Absorbance, _BeforePourAbsorbance, _SecondaryAbsorbance;
            float _Glossiness, _MeniscusBoost, _Subsurface, _MixProgress, _Turbidity;
            float _SedimentGradient, _Viscosity, _EffervescenceFoam, _Motion, _VisualTime, _Convection;
            float _SurfaceOxidation, _PourImpact;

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
                o.local = v.vertex.xyz;
                if (_PourImpact > 0 && v.normal.y > .8)
                {
                    float r = length(v.vertex.xz);
                    r += min(.002, r*.10) * sin(v.vertex.x * 135.0 + v.vertex.z * 62.0 + 8.0 * _VisualTime);
                    float edge = 1.0 - smoothstep(.55,.96,r / max(.001,_LiquidBounds.z));
                    float age = _VisualTime - r * 6.2;
                    float envelope = edge * _PourImpact * smoothstep(0,.06,age) / sqrt(max(1.0,_Viscosity));
                    float phase = 34.0 * age;
                    v.vertex.y += .00165 * envelope * sin(phase);
                    v.normal.xz += .28 * envelope * cos(phase) * v.vertex.xz / max(.004,r);
                }
                o.pos = UnityObjectToClipPos(v.vertex);
                o.world = mul(unity_ObjectToWorld, v.vertex).xyz;
                o.normal = UnityObjectToWorldNormal(v.normal);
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

            float Noise(float2 p)
            {
                float2 cell = floor(p);
                float2 f = frac(p);
                f = f*f*(3.0-2.0*f);
                float4 h = dot(cell,float2(127.1,311.7)) + float4(0,127.1,311.7,438.8);
                float4 v = frac(sin(h)*43758.5453);
                return lerp(lerp(v.x,v.y,f.x),lerp(v.z,v.w,f.x),f.y);
            }

            float Eddies(float3 p, float time)
            {
                float2 q = float2(p.x+.61*p.z,p.y-.37*p.z)*83.0;
                q += float2(Noise(q+time*.43),Noise(q.yx-time*.55))*1.7;
                return .68*Noise(q)+.32*Noise(q*2.17-time*.31);
            }

            // Split the ray at the phase boundary, including rays entering through
            // the upper cap and leaving below it. Absorbances are optical depths.
            float3 Transmission(v2f i, float3 view, float height, out float cachedEddies, out float hasEddies)
            {
                float3 ray = normalize(mul((float3x3)unity_WorldToObject,-view));
                float path = OpticalPath(i.local,ray);
                float depth = max(.001,_LiquidBounds.y-_LiquidBounds.x);
                float3 absorption = _Absorbance;
                cachedEddies = 0.0;
                hasEddies = 0.0;
                if (_MixProgress < .999)
                {
                    float t = _VisualTime / sqrt(max(1.0,_Viscosity));
                    float curl = Eddies(i.local,t);
                    cachedEddies = curl;
                    hasEddies = 1.0;
                    float a = height*5.1+t*3.8+curl*4.0;
                    float2 q = i.local.xz + float2(cos(a),sin(a))*.013*_MixProgress;
                    float spread = .004+.052*smoothstep(.0,.88,_MixProgress);
                    float plume = exp(-dot(q,q)/(spread*spread)) * (.46+1.1*curl);
                    plume *= smoothstep(-.15,.19,height-1.0+_MixProgress*1.72+.23*curl);
                    absorption = lerp(lerp(_BeforePourAbsorbance,_SecondaryAbsorbance,saturate(plume)),
                        absorption,smoothstep(.23,1.0,_MixProgress));
                }
                float dy = path*ray.y;
                float lineY = _LiquidBounds.y-depth*_OrganicLayerFraction;
                float oil = saturate((i.local.y + max(0.0,dy) - lineY)/max(.00001,abs(dy)));
                oil *= step(.0001,_OrganicLayerFraction);
                return exp(-max(0.0,lerp(absorption,_OrganicLayerAbsorbance,oil)) * (path/.09));
            }

            // Destination multiplication attenuates the actual bench, solids and
            // particles behind the flask independently in R, G and B.
            float4 attenuate(v2f i) : SV_Target
            {
                if (_LiquidBounds.w < .001) return float4(1,1,1,1);
                float height = saturate((i.local.y - _LiquidBounds.x) / max(.001, _LiquidBounds.y - _LiquidBounds.x));
                float unusedEddies;
                float unusedFlag;
                float3 trans = Transmission(i,normalize(_WorldSpaceCameraPos-i.world),height,unusedEddies,unusedFlag);
                #ifdef UNITY_COLORSPACE_GAMMA
                    trans = LinearToGammaSpace(trans);
                #endif
                return float4(trans,1);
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

                if (_LiquidBounds.w < .001)
                    return float4(_Color.rgb*_Color.a,_Color.a);
                float cachedEddies;
                float hasEddies;
                float3 trans = Transmission(i,view,height,cachedEddies,hasEddies);
                float boundary = height - (1.0-_OrganicLayerFraction);
                float hasLayer = smoothstep(0,.015,_OrganicLayerFraction)*(1.0-smoothstep(.98,1,_OrganicLayerFraction));
                float interfaceRim = hasLayer*(1.0-top)*(1.0-smoothstep(.002,.009+fwidth(boundary),abs(boundary)));
                float oil = smoothstep(-.004,.004,boundary)*step(.0001,_OrganicLayerFraction);
                float cloud = (hasEddies > .5 && _Motion >= .99) ? cachedEddies : Eddies(i.local,time*_Motion);
                float settling = 1.0-smoothstep(.0,1.2,height+_SedimentGradient*.82-cloud*.38);
                float scattering = 1.0-exp(-_Turbidity*settling*(.26+1.45*cloud)*(1.0-oil));
                float rim = pow(1.0 - saturate(dot(n,view)), 5.0);
                float shine = lerp(26.0,185.0,_Glossiness);
                float spec = pow(saturate(dot(n,normalize(light+view))),shine) * (.24+.37*_Glossiness);
                float specTop = pow(saturate(dot(n,normalize(topLight+view))),shine*.64) * top*.35;
                float3 env = DecodeHDR(UNITY_SAMPLE_TEXCUBE_LOD(unity_SpecCube0,
                    reflect(-view,n),lerp(4.5,.85,_Glossiness)), unity_SpecCube0_HDR);
                float radialEdge = smoothstep(.80,.994,length(position)/max(.001,_LiquidBounds.z));
                float meniscus = (top*radialEdge*.18 + .22*interfaceRim)*_MeniscusBoost;
                float foamNoise = Noise(position*623.0+time*.73);
                float foam = _EffervescenceFoam*top*smoothstep(.68,.98,length(position)/max(.001,_LiquidBounds.z)
                    +.16*foamNoise)*(.29+.63*foamNoise);
                float crest = top*_PourImpact*smoothstep(.06,.26,abs(dot(n.xz,float2(.81,-.58))))*(1.0-radialEdge);
                float3 suspensionTint = lerp(_SedimentTint.rgb,_SurfaceTint.rgb,
                    _SurfaceOxidation*smoothstep(.67,1.0,height));
                float sheen = saturate((_MeniscusBoost-.39)*3.5);
                float fresnel = (.019+.044*sheen+.019*oil)+rim*.45;
                float caustic = exp(-abs(height-.095-.055*cloud)*29.0);
                float chroma = max(trans.r,max(trans.g,trans.b))-min(trans.r,min(trans.g,trans.b));
                float3 body = trans * (.14*chroma + caustic*(.032+.14*chroma));
                float3 reflections = env*fresnel + _LightColor0.rgb*(spec+specTop)*(.75+sheen*.58)
                    + lerp(float3(.87,.95,1),_OrganicLayerColor.rgb,oil)*meniscus + crest*.22;
                float veil = saturate(scattering + foam*(1.0-scattering));
                float3 scatter = lerp(suspensionTint*(.65+.25*_Subsurface),float3(.86,.94,1),foam);
                return float4(lerp(body,scatter,veil)+reflections,saturate(veil+fresnel+meniscus));
            }
        ENDCG
        Pass
        {
            Blend DstColor Zero
            ColorMask RGB
            CGPROGRAM
            #pragma target 3.0
            #pragma vertex vert
            #pragma fragment attenuate
            ENDCG
        }
        Pass
        {
            Tags { "LightMode"="ForwardBase" }
            Blend One OneMinusSrcAlpha
            CGPROGRAM
            #pragma target 3.0
            #pragma vertex vert
            #pragma fragment frag
            ENDCG
        }
    }
    Fallback Off
}
