// Alert's shot: a white line with a blue edge from her to what she answers. The strip only gets thinner (src/fx.h), so
// this needs no number: white along its middle, blue to its sides, a point at each end.
#include "hellforge_shader_refract.hlsli"

Out main(In i)
{
    // the card has eight sides: the line is its middle band, which runs its whole length
    float2 uv = float2((hf_uv(i).x - 0.5) / 0.9238 + 0.5, hf_uv(i).y);
    float across = saturate(abs(uv.y - 0.5) / 0.18);
    float core = 1.0 - smoothstep(0.05, 0.30, across), glow = (1.0 - across) * (1.0 - across);
    float ends = smoothstep(0.02, 0.08, uv.x) * (1.0 - smoothstep(0.88, 0.98, uv.x));
    float streak = 0.75 + 0.25 * sin(uv.x * 40.0 - hf_time() * 60.0);
    float3 scene = hf_scene(hf_screen(i));
    return hf_refract(i, scene + (float3(1.0, 1.0, 1.0) * 20.0 * core + float3(0.35, 0.70, 1.0) * 12.0 * glow * streak) * ends);
}
