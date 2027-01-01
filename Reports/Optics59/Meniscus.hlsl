// Custom float3. XY local cm from axis. Upright disk only.
// Return upward local normal. Use on a flat cap, not over bent mesh normals.
float r=length(XY), w=max(WidthCm,1e-4);
float x=saturate((r-RadiusCm+w)/w);
float slope=2.0*RiseCm*x/w;
return normalize(float3(-XY*(slope/max(r,1e-5)),1.0));
