// Conway's game of life. the mouse brings cells to life

#include "effect.hlsli"

parameter(color, tint, accent)
parameter(color, tint_end, accent_end)
parameter(pixels, grid, 7)     // how big a cell is
parameter(float, fps, 12.0)    // generations a second
parameter(float, crowded, 0.3) // how much of the first one lives

float random(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }

// if a cell lives, how lately it did and that there was one before
float4 effect_memory(float2 uv, float2 pixel)
{
    float4 here = memory(uv);
    float around = -here.x;
    [unroll]
    for (int y = -1; y <= 1; y++)
        [unroll]
        for (int x = -1; x <= 1; x++)
            around += memory(uv + float2(x, y) * texel).x;
    float lives = around > 2.5 - here.x && around < 3.5 ? 1.0 : 0.0;
    if (here.w < 0.5)
        lives = random(uv) < crowded ? 1.0 : 0.0;
    if (from_mouse(pixel) < grid)
        lives = 1.0;
    return float4(lives, max(lives, here.y * 0.8), 0.0, 1.0);
}

float4 effect_main(float2 uv, float2 pixel)
{
    float2 cell = uv / texel, middle = floor(cell) + 0.5;
    float4 here = memory(middle * texel);
    float2 off = abs(cell - middle);
    float edge = saturate((0.42 - max(off.x, off.y)) * grid + 0.5);
    return float4(lerp(tint_end.rgb, tint.rgb, here.x), here.y * edge);
}
