Shader "ChemistryLab/GasPlume"
{
    Properties
    {
        _Color ("Reviewed Gas Colour", Color) = (1,1,1,1)
        [HideInInspector] _VisualTime ("Vessel clock", Float) = 0
        [HideInInspector] _VesselSurface ("Local Meniscus", Float) = 0
    }
    SubShader
    {
        Tags { "Queue"="Transparent+25" "RenderType"="LabGasPlume" "IgnoreProjector"="True" }
        ZWrite Off ZTest Always Cull Off
        Blend SrcAlpha OneMinusSrcAlpha
        Pass
        {
            CGPROGRAM
            #pragma target 3.5
            #pragma vertex vert
            #pragma fragment frag
            #include "LabGasPlume.cginc"
            ENDCG
        }
    }
    Fallback Off
}
