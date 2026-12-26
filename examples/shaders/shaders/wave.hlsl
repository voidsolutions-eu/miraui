// for ui::transition(): a wave runs out from a point, the new picture is what it leaves behind

#include "effect.hlsli"

parameter(float, progress, 0.0)
parameter(float2, from, float2(0.5, 0.5)) // where it starts, 0 to 1 across the shape
parameter(pixels, width, 110)
parameter(pixels, height, 26)             // how far it moves what's in it
parameter(float, light, 0.22)

float4 effect_main(float2 uv, float2 pixel)
{
    float2 away = pixel - from * size;
    float corner = length(max(from, 1.0 - from) * size); // the one that's furthest away
    float at = clamp((length(away) - lerp(-width, corner + width, progress)) / width, -1.0, 1.0); // 0 on top of the wave
    float slope = sin(at * 3.1415927);
    float2 bent = uv + normalize(away + 0.001) * slope * height / size;

    float4 color = lerp(behind(bent), before(bent), smoothstep(-0.12, 0.12, at));
    color.rgb += slope * light * dot(normalize(away + 0.001), float2(0.6, 0.8)); // the light comes from the top left
    return color;
}
