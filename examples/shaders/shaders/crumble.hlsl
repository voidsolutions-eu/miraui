// for ui::transition(): the old picture falls apart into grains, from the top down

#include "effect.hlsli"

parameter(float, progress, 0.0)
parameter(pixels, grain, 3)
parameter(pixels, fall, 40)    // how far they get before they're gone
parameter(float, spread, 0.35) // how much of the picture falls apart at a time

float random(float2 p) { return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453); }

float4 effect_main(float2 uv, float2 pixel)
{
    float2 one = floor(pixel / grain);
    float left = lerp(uv.y, random(one), spread) - lerp(-0.12, 1.0, progress); // it's gone once that's below 0
    float loose = saturate(1.0 - left / 0.12);
    float2 way = float2(random(one.yx + 7.0) - 0.5, 1.0) * loose * loose * fall;
    return left > 0.0 ? before(uv - way / size) : behind(uv);
}
