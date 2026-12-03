Shader "ChemistryLab/WindowGlazing"
{
    Properties
    {
        _MainTex ("Daylight photograph", 2D) = "gray" {}
        _Exposure ("Daylight exposure", Range(0, 3)) = 1.4
    }

    SubShader
    {
        Tags { "Queue" = "Geometry" "RenderType" = "Opaque" }
        Pass
        {
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #include "UnityCG.cginc"

            sampler2D _MainTex;
            float _Exposure;

            struct Varyings
            {
                float4 position : SV_POSITION;
                float3 view : TEXCOORD0;
                float2 panorama : TEXCOORD1;
                float2 pane : TEXCOORD2;
            };

            Varyings vert(appdata_base input)
            {
                Varyings output;
                float3 roomPosition = mul(unity_ObjectToWorld, input.vertex).xyz;
                output.position = UnityObjectToClipPos(input.vertex);
                output.view = WorldSpaceViewDir(input.vertex);
                // Align adjacent panes to one horizon. The opposite wall samples from its own azimuth.
                float side = roomPosition.z >= 0.0 ? 1.0 : -1.0;
                output.panorama = float2(0.5 + side * roomPosition.x * 0.075, 0.50 + (roomPosition.y - 2.03) * 0.19);
                output.pane = input.texcoord.xy;
                return output;
            }

            float4 frag(Varyings input) : SV_Target
            {
                float3 view = normalize(input.view);
                float2 uv = saturate(input.panorama + view.xy * float2(0.044, 0.027));
                float3 daylight = tex2D(_MainTex, uv).rgb * _Exposure;
                float grazing = pow(1.0 - abs(view.z), 3.0);
                float edge = max(abs(input.pane.x - 0.5), abs(input.pane.y - 0.5));
                daylight *= lerp(1.0, 0.88, smoothstep(0.43, 0.5, edge));
                daylight = lerp(daylight, float3(0.22, 0.275, 0.30), 0.11 * grazing);
                return float4(daylight, 1.0);
            }
            ENDCG
        }
    }
}
