// The spirit's shot: a violet thread from it to what it hit. The strip only gets thinner (src/wisps.h), so this needs no number.
#include "nora_math.hlsli"

Out main(In i)
{
    // the card has eight sides: the line is its middle band, which runs its whole length
    float2 uv = float2((hf_uv(i).x - 0.5) / 0.9238 + 0.5, hf_uv(i).y);
    float across = saturate(abs(uv.y - 0.5) / 0.18);
    float core = 1.0 - smoothstep(0.05, 0.28, across), glow = (1.0 - across) * (1.0 - across);
    float ends = smoothstep(0.02, 0.08, uv.x) * (1.0 - smoothstep(0.90, 0.98, uv.x));
    float streak = 0.7 + 0.3 * sin(uv.x * 34.0 - hf_time() * 50.0);
    float3 scene = hf_scene(hf_screen(i));
    return Show(i, scene, scene + (PALE * 14.0 * core + VIOLET * 11.0 * glow * streak) * ends);
}
