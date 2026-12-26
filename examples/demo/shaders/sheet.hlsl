// the paper everything lies on

#include "effect.hlsli"
#include "paper.hlsli"

parameter(color, paper, background)
parameter(color, ink, text)
parameter(float, clouds, 1.0)   // 0 to 4
parameter(float, glow, 0.0)     // 0 to 1, a tube instead of paper

float4 effect_main(float2 uv, float2 pixel)
{
    float2 sheet = pixel / scale;
    float cell = max(1.0, floor(scale + 0.3));
    float order = bayer(int2(pixel / cell));
    float3 color = lerp(paper.rgb, ink.rgb, paper_ink(sheet, cloud(sheet + 300.0), order, speck(pixel + 77.0)) * clouds);
    color *= 1.0 - 0.25 * glow * (0.5 + 0.5 * cos(pixel.y * 3.14159 / max(scale, 1.0) * 0.667));
    return float4(color, 1.0);
}
