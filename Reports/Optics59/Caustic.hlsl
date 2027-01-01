// Custom float3. UV float2. TransmissionRGB, KeyRGB float3.
// KeyRGB already includes direct visibility, cosine and receiver response.
// Set Opacity=1 on additive material. PhaseRad is bounded on CPU.
float2 p=UV*2.0-1.0;
float r=length(p);
float wobble=0.012*saturate(Motion)*sin(8.0*p.y+PhaseRad);
float x=abs(r-0.66-wobble);
float w=max(0.018,fwidth(r));
float ring=1.0-smoothstep(w,2.0*w,x);
float arc=saturate(0.54+0.46*p.x);
float gate=saturate(Contact)*smoothstep(0.0,0.08,FillFraction);
return saturate(TransmissionRGB)*max(KeyRGB,0.0)*max(Gain,0.0)
       *gate*arc*ring*(0.018/w)*(1.0-smoothstep(0.86,1.0,r));
