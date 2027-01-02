// ink on a tube stays lit for a while: what was there a moment ago fades into its color, and what's there now is over it

#include "effect.hlsli"

parameter(color, tint, text)   // what it turns to while it fades
parameter(float, stays, 0.94)  // 0 to 0.99, so much of the light is left after a step, there are 60 a second

float4 effect_main(float2 uv, float2 pixel)
{
    float3 was = memory(uv).rgb;
    float light = max(max(was.r, was.g), was.b);
    was = max(lerp(was, tint.rgb * light, 0.08) * stays - 0.002, 0.0);
    return float4(max(behind(uv).rgb, was), 1.0);
}
