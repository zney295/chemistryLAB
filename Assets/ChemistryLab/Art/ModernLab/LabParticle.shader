Shader "ChemistryLab/ReactionParticle"
{
    Properties
    {
        _Morphology ("Particle type", Float) = 0
        _MainTex ("Mask", 2D) = "white" {}
        _Color ("Tint", Color) = (1,1,1,1)
    }
    SubShader
    {
        Tags { "Queue"="Transparent-4" "RenderType"="Transparent" "IgnoreProjector"="True" }
        ZWrite Off
        Blend SrcAlpha OneMinusSrcAlpha
        Cull Off
        Pass
        {
            CGPROGRAM
            #pragma target 3.0
            #pragma vertex vert
            #pragma fragment frag
            #include "UnityCG.cginc"
            float _Morphology;
            sampler2D _MainTex; fixed4 _Color;
            struct appdata { float4 vertex:POSITION; fixed4 color:COLOR; float2 uv:TEXCOORD0; };
            struct v2f { float4 pos:SV_POSITION; fixed4 color:COLOR; float2 uv:TEXCOORD0; };
            v2f vert(appdata v) { v2f o; o.pos=UnityObjectToClipPos(v.vertex); o.color=v.color*_Color; o.uv=v.uv; return o; }
            fixed4 frag(v2f i):SV_Target
            {
                float2 p = 2.0*i.uv-1.0;
                if (_Morphology < .5)
                {
                    float r = length(p);
                    float aa = max(.025,fwidth(r));
                    float edge = 1.0-smoothstep(.87-aa,.87+aa,r);
                    float rim = smoothstep(.55,.86,r);
                    float2 glint = p-float2(-.31,.49);
                    float highlight = exp(-dot(glint,glint)*54.0);
                    float bounce = exp(-abs(r-.68)*18.0)*saturate(-p.y);
                    float3 glass = lerp(float3(.12,.27,.32),i.color.rgb,saturate(.46+p.y+.52*bounce));
                    return float4(glass+highlight*1.2+bounce*.55,
                        edge*saturate(.045+rim*.54+highlight*.96+bounce*.45)*i.color.a);
                }
                if (_Morphology > 3.5)
                {
                    // Screen-space UV basis tracks each billboard's actual rotation.
                    float2 axis = float2(ddx(p.x),ddy(p.x));
                    axis /= max(length(axis),.00001);
                    float tilt = axis.y*.88;
                    p.y /= max(.24,1.0-abs(tilt)*.84);
                    float side = max(abs(p.y),dot(abs(p),float2(.8660254,.5)));
                    float aa = max(.018,fwidth(side)*.63);
                    float edge = 1.0-smoothstep(.78-aa,.78+aa,side);
                    float3 normal = normalize(float3(axis.x*tilt,axis.y*tilt,1.0-abs(tilt)));
                    float3 halfDir = normalize(float3(.18,.43,1)+UNITY_MATRIX_V[1].xyz*.22);
                    float glint = pow(saturate(dot(normal,halfDir)),34.0);
                    float bevel = smoothstep(.56,.76,side)*saturate(p.y+.6);
                    return float4(i.color.rgb*(.87+.26*axis.x+.4*bevel)+float3(1,.86,.43)*glint*1.8,
                        edge*i.color.a*.94);
                }
                float4 mask = tex2D(_MainTex,i.uv);
                return float4(i.color.rgb*(.54+.58*mask.r),mask.a*i.color.a);
            }
            ENDCG
        }
    }
    Fallback Off
}
