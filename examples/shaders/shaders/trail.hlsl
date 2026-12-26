// a comet's tail behind the mouse. memory(uv) is what this shader returned there a step ago

#include "effect.hlsli"

parameter(color, head, accent_end)
parameter(color, tail, accent)
parameter(pixels, width, 7)
parameter(float, stays, 0.965) // so much of it is left after a step, there are 60 a second

float4 effect_main(float2 uv, float2 pixel)
{
    float now = exp(-pow(from_mouse(pixel) / width, 2.0)); // the mouse went by here in this step
    float was = memory(uv).a * stays - 0.002;              // and that's what's left of the ones before
    float glow = max(now, was);
    return float4(lerp(tail.rgb, head.rgb, glow * glow) + pow(glow, 6.0) * 0.5, glow);
}
