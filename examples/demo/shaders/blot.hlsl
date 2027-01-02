// for ui::transition(): ink that's spilled somewhere and soaks through the sheet, in dots

#include "effect.hlsli"
#include "paper.hlsli"

parameter(float, progress, 0.0)
parameter(float2, from, float2(0.5, 0.5)) // 0 to 1 across the shape
parameter(color, hot, accent)
parameter(pixels, soft, 150)              // how wide its edge is
parameter(float, ragged, 0.22)            // 0 is a circle

float4 effect_main(float2 uv, float2 pixel)
{
    float corner = length(max(from, 1.0 - from) * size), rough = ragged * corner; // the one that's furthest away
    float eased = progress * (0.35 + 0.65 * progress);
    float front = lerp(-soft, corner + rough + soft, eased);
    float2 at = pixel / (90.0 * scale);
    float fibres = 0.6 * smooth_noise(at + 40.0) + 0.28 * smooth_noise(at * 2.9) + 0.12 * smooth_noise(at * 9.0); // the paper drinks faster along them
    float wet = front - length(pixel - from * size) - rough * fibres;                                          // pixels since it got here
    float cell = max(1.0, floor(scale + 0.3)) * 2.0;
    float order = bayer(int2(pixel / cell));
    float4 color = wet / soft > order ? behind(uv) : before(uv);
    float edge = exp(-pow((wet / soft - 0.45) * 2.3, 2.0));
    if (edge > order + 0.12)
        color.rgb = hot.rgb;
    return color;
}
