Shader "ChemistryLab/WorldInk"
{
    Properties
    {
        _MainTex ("Glyph atlas", 2D) = "white" {}
    }

    SubShader
    {
        Tags { "Queue" = "Transparent" "RenderType" = "Transparent" "IgnoreProjector" = "True" }
        ZWrite Off
        ZTest LEqual
        Cull Off
        Blend SrcAlpha OneMinusSrcAlpha

        Pass
        {
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #include "UnityCG.cginc"

            sampler2D _MainTex;

            struct Varyings
            {
                float4 position : SV_POSITION;
                float2 uv : TEXCOORD0;
                fixed4 tint : COLOR;
            };

            Varyings vert(appdata_full input)
            {
                Varyings output;
                output.position = UnityObjectToClipPos(input.vertex);
                output.uv = input.texcoord.xy;
                output.tint = input.color;
                return output;
            }

            fixed4 frag(Varyings input) : SV_Target
            {
                return fixed4(input.tint.rgb, input.tint.a * tex2D(_MainTex, input.uv).a);
            }
            ENDCG
        }
    }
}
