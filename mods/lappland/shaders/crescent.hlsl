// Lappland's slash: a black crescent with a white glow, painted by maths on a square card (no pictures). The "refract"
// host reads the finished scene, so black can be painted over it. The crescent is what lies inside one circle and
// outside a second, larger one set a little off: off along the card's width too, so one horn (the lower one as the
// mod turns the card) runs longer than the other.
//
// The mod sets only the card's pose and scale. Its height over its width, read back from the UV's derivatives, says
// how far the slash has flown: square until it starts to fade, down to 0.6 at its end. The crescent keeps its shape
// meanwhile: it is drawn in the card's width as the unit both ways.
#include "hellforge_shader_refract.hlsli"

#define RIM 10.0          // the white edge's brightness, in the scene's linear scale
#define HALO 1.6          // the soft light around it

float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }

float Noise(float2 p)
{
    float2 i = floor(p), f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), f.x), f.y);
}

// the card's height over its width in the world: 1 as built, less when the mod thins it
float Shape(float2 uv, float3 world)
{
    float2 ux = ddx(uv), uy = ddy(uv);
    float3 wx = ddx(world), wy = ddy(world);
    float det = ux.x * uy.y - ux.y * uy.x;
    if (abs(det) < 1e-12) return 1.0;
    float su = length((wx * uy.y - wy * ux.y) / det);
    return su > 1e-6 ? length((wy * ux.x - wx * uy.x) / det) / su : 1.0;
}

Out main(In i)
{
    float2 uv = hf_uv(i);
    float r = clamp(Shape(uv, i.world), 0.3, 1.0);
    float2 p = float2(uv.x - 0.5, (uv.y - 0.5) * r);   // in card widths: x along the horns, y the way it bulges
    float k = saturate((1.0 - r) / 0.4);
    float fade = 1.0 - smoothstep(0.35, 1.0, k);
    // a shimmer on its edge, changing 20 times a second
    float seed = (float)((uint)floor(hf_time() * 20.0) % 4u) * 19.0;
    float wobble = 0.010 * (Noise(p * 38.0 + seed) - 0.5);
    float outer = length(p - float2(0.06, -0.22)) - 0.42;
    float inner = length(p - float2(0.15, -0.44)) - 0.56;
    float sd = max(outer, -inner) + wobble;             // under 0 inside the crescent
    float black = smoothstep(0.004, -0.004, sd);
    float rim = smoothstep(0.014, 0.0, sd) * (1.0 - black);
    float halo = exp(-max(sd, 0.0) * 28.0);
    // nothing reaches the card's own edge
    float edge = smoothstep(0.0, 0.07, min(0.5 - abs(p.x), 0.5 * r - abs(p.y)));
    halo *= edge; rim *= edge;
    float3 scene = hf_scene(hf_screen(i));
    float cover = black * fade;
    float3 colour = scene * (1.0 - cover) + float3(1.0, 1.0, 1.0) * (RIM * rim + HALO * halo) * fade * (1.0 - black);
    return hf_refract(i, colour);
}
