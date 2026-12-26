// water over whatever is drawn there, the mouse makes waves in it

#include "effect.hlsli"

parameter(pixels, grid, 2.0)   // how big its cells are
parameter(pixels, wide, 9)     // of the hole that the mouse makes in it
parameter(float, deep, 0.3)
parameter(float, calms, 0.985) // so much is left of a wave after a step, there are 60 a second
parameter(pixels, bends, 22)   // how far what's under it seems to move
parameter(color, shine, float4(1.0, 1.0, 1.0, 1.0))

// how high the water is in a cell and how high it was a step ago
float4 effect_memory(float2 uv, float2 pixel)
{
    float2 x = float2(texel.x, 0.0), y = float2(0.0, texel.y), corner = float2(texel.x, -texel.y);
    float2 here = memory(uv).xy;
    float beside = memory(uv - x).x + memory(uv + x).x + memory(uv - y).x + memory(uv + y).x;
    float corners = memory(uv - texel).x + memory(uv + texel).x + memory(uv - corner).x + memory(uv + corner).x;
    float height = here.x + (here.x - here.y) * calms + 0.35 * (beside * 4.0 + corners - here.x * 20.0) / 6.0; // it goes to where the water is lower
    height = height * 0.998 - mouse_brush(pixel, wide) * deep;
    return float4(height - clamp(height, -0.0002, 0.0002), here.x, 0.0, 0.0); // in the end it's still
}

float4 effect_main(float2 uv, float2 pixel)
{
    float2 x = float2(texel.x, 0.0), y = float2(0.0, texel.y);
    float left = memory(uv - x).x, right = memory(uv + x).x, above = memory(uv - y).x, below = memory(uv + y).x;
    float2 slope = float2(right - left, below - above);
    float4 color = behind(uv + slope * bends / size);
    float light = dot(slope, float2(-0.6, -0.8)) + (memory(uv).x * 4.0 - left - right - above - below) * 0.8; // it comes from the top left, and a wave gathers it
    color.rgb = saturate(color.rgb * (1.0 + light) + shine.rgb * shine.a * (max(light, 0.0) * 0.35 + pow(saturate(light), 3.0)));
    return color;
}
