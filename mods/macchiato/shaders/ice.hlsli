// What her two ice shaders share: a baked picture (tools/macchiato/ice_bake.py: SIZE x SIZE, 16 grays, 4 bits each) read
// smoothly, and what one of these units' turn says.
// Include the picture (ice_barrier.hlsli or ice_shatter.hlsli) before this.
#include "hellforge_shader_refract.hlsli"

float Texel(int2 p)
{
    p &= SIZE - 1;
    uint at = uint(p.y * SIZE + p.x);
    uint word = Ice[at >> 5][(at >> 3) & 3];
    return float((word >> ((at & 7) * 4)) & 15) / 15.0;
}
float Picture(float2 uv)
{
    float2 p = uv * SIZE - 0.5, f = frac(p);
    int2 i = int2(floor(p));
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(Texel(i), Texel(i + int2(1, 0)), f.x), lerp(Texel(i + int2(0, 1)), Texel(i + int2(1, 1)), f.x), f.y);
}
float Luma(float3 c) { return dot(c, float3(0.21, 0.72, 0.07)); }
