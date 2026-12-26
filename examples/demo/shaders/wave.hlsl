// a ring that runs through the window, bends whatever is under it and leaves it printed for as long as it's there

#include "effect.hlsli"
#include "paper.hlsli"

parameter(float2, from, float2(0.5, 0.5))
parameter(float, age, 0.0)      // 0 to 1, how far it got
parameter(float, strength, 1.0)
parameter(color, hot, accent)

float4 effect_main(float2 uv, float2 pixel)
{
    float2 away = (uv - from) * size;
    float far_off = length(away);
    float ring = age * length(size) * 1.05, wide = (60.0 + 120.0 * age) * scale;
    float across = (far_off - ring) / wide;
    float bump = exp(-across * across * 3.0) * (1.0 - age) * strength;
    float2 moved = away / max(far_off, 1.0) * bump * across * 60.0 * scale / size;

    float4 color = behind(uv - moved);
    float order = bayer(int2(pixel / max(1.0, floor(scale + 0.3))));
    if (exp(-across * across * 26.0) * (1.0 - age) * strength * 0.75 > order)
        color.rgb = hot.rgb;
    return color;
}
