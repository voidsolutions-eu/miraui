// for ui::transition(): fire eats the old picture, from a point outwards

#include "effect.hlsli"

parameter(float, progress, 0.0)
parameter(float2, from, float2(0.5, 0.5))             // where it starts, 0 to 1 across the shape
parameter(color, ember, float4(1.0, 0.36, 0.06, 1.0))
parameter(color, flame, float4(1.0, 0.86, 0.5, 1.0))  // right at the edge
parameter(pixels, width, 14)                          // of the glowing edge
parameter(float, ragged, 0.3)                         // 0 burns in a circle

float random(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }

float cloud(float2 p) // between the random numbers of the four corners around it
{
    float2 corner = floor(p), at = p - corner;
    at = at * at * (3.0 - 2.0 * at);
    return lerp(lerp(random(corner), random(corner + float2(1.0, 0.0)), at.x),
        lerp(random(corner + float2(0.0, 1.0)), random(corner + float2(1.0, 1.0)), at.x), at.y);
}

float paper(float2 p) { return 0.55 * cloud(p) + 0.3 * cloud(p * 2.7) + 0.15 * cloud(p * 7.0); } // some of it burns later

float4 effect_main(float2 uv, float2 pixel)
{
    float corner = length(max(from, 1.0 - from) * size); // the one that's furthest away
    float rough = ragged * corner;
    float front = lerp(-4.0 * width, corner + rough + 6.0 * width, progress);
    float left = length(pixel - from * size) + rough * paper(pixel / (70.0 * scale)) - front; // pixels until it burns, negative once it did

    float4 before_it = before(uv);
    float heat = saturate(1.0 - left / (4.0 * width)); // it turns brown first
    before_it.rgb *= lerp(1.0, float3(0.3, 0.16, 0.08), heat * heat);
    float4 color = lerp(behind(uv), before_it, coverage(-left));

    float glow = left > 0.0 ? exp(-3.0 * left / width) : exp(left / width); // and the edge shines on what's there now
    glow *= saturate(4.0 - abs(left) / (1.5 * width)) * (0.75 + 0.5 * cloud(pixel / (5.0 * scale) - progress * 90.0)); // it flickers
    color.rgb = lerp(color.rgb, lerp(ember.rgb, flame.rgb, saturate(glow * glow * glow)), saturate(glow)) + ember.rgb * glow * 0.35;
    return float4(color.rgb, max(color.a, saturate(glow)));
}
