# HLSL for effect sprites.
# S: r density, g light, b detail. U1: x heat, y gain. U2: x erosion, y softness. U3: x depth fade distance, y fire gain.
SOFT = r'''
float d = S.r;
float a = saturate((d - U2.x) / max(U2.y, 0.02)) * Al;
a *= saturate((SD - PD) / max(U3.x, 1.0));
float3 lit = C * U1.y * lerp(float3(0.28, 0.34, 0.45), float3(1.15, 1.05, 0.95), S.g);
float t = saturate(U1.x * (0.45 + d * 0.9) * (S.b * 1.5 - 0.1));
float3 fire = float3(saturate(t * 2.2), saturate(t * 1.3 - 0.3) * 0.62, saturate(t * 2.2 - 1.6) * 0.45);
fire = fire * fire * (0.3 + t * 1.4) * U3.y;
float3 col = lit * (1 - saturate(t * 1.8)) + fire;
'''
GLOW = r'''
float k = S.r * Al;
float fade = saturate((SD - PD) / max(U3.x, 1.0));
return (C * k + S.g * k * k * U1.x) * U1.y * fade;
'''
