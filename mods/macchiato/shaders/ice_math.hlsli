// What her ice shaders share. Everything is drawn by maths, as Lappland's slash is, so it stays sharp at any size.
#include "hellforge_shader_refract.hlsli"

float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
float Hash3(float3 p) { return frac(sin(dot(p, float3(127.1, 311.7, 74.7))) * 43758.5453); }
float Luma(float3 c) { return dot(c, float3(0.21, 0.72, 0.07)); }
float2 Turn(float2 p, float a) { float s, c; sincos(a, s, c); return float2(p.x * c - p.y * s, p.x * s + p.y * c); }
