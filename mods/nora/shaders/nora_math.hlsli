// What her spirits' shaders share: all maths, no pictures, so they are sharp at any size. A card's roll against the camera
// tells its shader one number, 0 to 1 (10 to 170 degrees; src/wisps.h, FacePose), and the picture is turned back by as much.
#include "hellforge_shader_refract.hlsli"

float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
float Luma(float3 c) { return dot(c, float3(0.21, 0.72, 0.07)); }
float2 Turn(float2 p, float a) { float s, c; sincos(a, s, c); return float2(p.x * c - p.y * s, p.x * s + p.y * c); }
float Noise(float2 p)
{
    float2 i = floor(p), f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), f.x), f.y);
}
// p: the card's own place, upright, -1 to 1; k: the number told
void Card(In i, out float2 p, out float k)
{
    float2 uv = hf_uv(i), ux = ddx(uv), uy = ddy(uv);
    float3 along = (ddx(i.world) * uy.y - ddy(i.world) * ux.y) * (ux.x * uy.y - ux.y * uy.x < 0.0 ? -1.0 : 1.0);
    float roll = atan2(dot(along, hf_camera_up()), dot(along, hf_camera_right()));
    k = saturate((roll - 0.1745329) / 2.7925268);
    p = Turn((uv - 0.5) * 2.0, roll);
}
// The card shows the scene as it was before haze, smoke and flashes were drawn. So a pixel the effect hardly touches is left
// out (or the card's outline would show against them), and the sky, glaring under a storm's haze, is held down in the rest
// (or white holes would show in her violet).
Out Show(In i, float3 scene, float3 c)
{
    float3 by = abs(c - scene);
    float light = Luma(scene), held = min(light, 2.0);
    clip(max(by.r, max(by.g, by.b)) - 0.04 - 0.10 * held);
    return hf_refract(i, c - scene * (1.0 - held / max(light, 0.001)));
}
static const float3 VIOLET = float3(0.52, 0.20, 1.0);
static const float3 PALE = float3(0.86, 0.72, 1.0);
static const float3 ROSE = float3(1.0, 0.25, 0.62);
