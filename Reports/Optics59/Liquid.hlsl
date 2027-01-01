// Custom float4. PathCm float2, A,B float3, Turbidity, RefCm scalar.
// RGB = direct transmission; alpha = fraction scattered in water.
float2 d=max(PathCm,0.0)/max(RefCm,1e-4);
float3 tau=max(A,0.0)*d.x + max(B,0.0)*d.y;
float Ts=exp(log(max(1.0-saturate(Turbidity),1e-5))*d.x);
return float4(exp(-min(tau,80.0))*Ts,1.0-Ts);
