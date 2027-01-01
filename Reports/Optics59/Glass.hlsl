// Custom float4. Tint1mm float3; others scalar. One visible wall.
// SilverMirrorCoverage drives roughness only where the deposit exists.
// Use the same M for a separate masked inner metallic coating.
float M = 1.0-step(saturate(SilverMirrorCoverage),min(saturate(Noise01),0.99999));
float n=max(IOR,1.0);
float cosGlass=sqrt(max(1e-4,1.0-(1.0-pow(clamp(NoV,.12,1.),2.))/(n*n)));
float mm=max(0.0,WallMm)*lerp(rcp(cosGlass),1.0,saturate(FastPath));
float3 T=exp(log(clamp(Tint1mm,1e-5,1.0))*mm);
return float4(T,lerp(0.045+0.025*saturate(FastPath),0.095,M));
