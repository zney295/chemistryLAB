// Custom float2. P,D: float3 in local cm, unit D toward scene.
// Shape = float4(bottomZ,topZ,bottomRadius,topRadius), LimitCm: scalar.
// Up: unit local liquid plane normal. Levels = float2(surface,phase boundary)
// in dot(Up,X) cm. Output = (aqueous cm, upper-phase cm).
float h = Shape.y - Shape.x;
if (h <= 0 || LimitCm <= 0) return float2(0,0);
float lo = 0, hi = LimitCm;
if (abs(D.z) > 1e-7) {
    float2 t = (Shape.xy - P.z) / D.z;
    lo = max(lo,min(t.x,t.y));
    hi = min(hi,max(t.x,t.y));
} else if (P.z < Shape.x || P.z >= Shape.y) return float2(0,0);
// Clip to the wet half-space before solving the radial inequality.
float s = dot(Up,P), v = dot(Up,D);
if (abs(v) > 1e-7) {
    float tf = (Levels.x-s)/v;
    if (v > 0) hi = min(hi,tf); else lo = max(lo,tf);
} else if (s > Levels.x) return float2(0,0);
if (hi <= lo) return float2(0,0);
// Rebase to reduce cancellation; solve a*u^2 + 2*b*u + c <= 0, u in [0,1].
float3 X = P + D*lo, W = D*(hi-lo);
float k = (Shape.w-Shape.z)/h;
float r = Shape.z + k*(X.z-Shape.x), dr = k*W.z;
float a = dot(W.xy,W.xy)-dr*dr;
float b = dot(X.xy,W.xy)-r*dr;
float c = dot(X.xy,X.xy)-r*r;
float u0=0, u1=1;
if (abs(a)<1e-7) {
    if (abs(b)<1e-8) {
        if (c>0) return float2(0,0);
    } else {
        float t = -0.5*c/b;
        if (b>0) u1=min(1.0,t); else u0=max(0.0,t);
    }
} else {
    float disc = b*b-a*c;
    if (disc<=0) {
        if (a>0) return float2(0,0);
    } else {
        float q = -b - (b>=0 ? sqrt(disc) : -sqrt(disc));
        float t0=q/a, t1=c/q;
        float x0=min(t0,t1), x1=max(t0,t1);
        if (a>0) { u0=max(0.0,x0); u1=min(1.0,x1); }
        // With nonnegative radius throughout this slab only one outer
        // interval can have positive length (convex truncated cone).
        else if (x0>0) u1=min(1.0,x0);
        else u0=max(0.0,x1);
    }
}
if (u1<=u0) return float2(0,0);
float entry = lerp(lo,hi,u0), d = (hi-lo)*(u1-u0);
float aq = s <= Levels.y ? d : 0.0;
if (abs(v)>1e-7) {
    float before = clamp((Levels.y-s)/v-entry,0.0,d);
    aq = v>0 ? before : d-before;
}
return float2(aq,d-aq);
