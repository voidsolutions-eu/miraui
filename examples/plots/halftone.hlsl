// under a line: dots in its color, smaller and smaller the further down

#include "effect.hlsli"

parameter(color, ink, own)
parameter(pixels, spacing, 5) // from one dot to the next

float4 effect_main(float2 uv, float2 pixel)
{
    float row = floor(pixel.y / spacing);
    float aside = frac(row * 0.5); // every other row is between the dots of the one over it
    float2 cell = float2(floor(pixel.x / spacing + aside) - aside + 0.5, row + 0.5) * spacing;
    float radius = spacing * 0.55 * (1.0 - saturate(cell.y / size.y));
    return float4(ink.rgb, ink.a * coverage(length(pixel - cell) - radius));
}
