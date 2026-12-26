// prints what's drawn under it the way a press does: ink in dots that get denser, a second plate for what's hot, and paper with
// clouds, fibres and dust in it. what's under it is no picture yet: red is how much ink there is, green how fresh it is, and blue
// how far into a stroke

#include "effect.hlsli"
#include "paper.hlsli"

parameter(color, paper, background)
parameter(color, ink, text)
parameter(color, hot, accent)
parameter(float, dots, 1.0)        // 1 to 6
parameter(float, misprint, 1.4)    // 0 to 12, how far the second plate is off
parameter(float, clouds, 1.0)      // 0 to 3, in the paper
parameter(float, engraved, 1.0)    // 0 to 2, how wide the line in thick strokes is
parameter(float, chrome, 0.0)      // 0 to 1, light on them from the side
parameter(float, glow, 0.0)        // 0 to 1, ink that's light on a tube
parameter(float, fallen, 0.0)      // how often what's shown was made twice as large, the paper comes along

float4 plate_at(float2 uv) { return behind(clamp(uv, 0.5 / size, 1.0 - 0.5 / size)); } // past its edges is something else

float4 effect_main(float2 uv, float2 pixel)
{
    float cell = max(1.0, floor(dots * scale + 0.3));
    int2 dot_at = int2(floor(pixel / cell));
    float2 at = cell > 1.0 ? (dot_at + 0.5) * cell / size : uv, one = scale / size;
    float4 plate = plate_at(at), second = plate_at(at + float2(misprint, -misprint * 0.66) * one);
    float order = bayer(dot_at), other_order = bayer(int2(dot_at.y + 5, dot_at.x + 2)), dust = speck(pixel + 77.0);

    float2 sheet = (uv - 0.5) * size / scale;
    float nearer = frac(fallen), wash = cloud(sheet / exp2(nearer) + 900.0);
    if (fallen != 0.0)
        wash = lerp(wash, cloud(sheet / exp2(nearer - 1.0) + 900.0), nearer);
    float light = paper_ink(sheet, wash, order, dust) * clouds;
    bool inked = plate.r > order, flat_ink = plate.b < 0.05 && plate.r > 0.5; // between strokes, where the ink is the ground
    float amount = inked ? 0.97 - (flat_ink ? light * 0.6 : 0.0) : light;

    float deep = plate.b;
    if (deep > 0.02 && inked == (plate.r > 0.5)) { // what's cut into a stroke is the other one: paper in ink, or ink in paper
        float other = inked ? 0.0 : 0.97;
        if (deep > 0.5 && deep < 0.5 + 0.14 * engraved)
            amount = other;
        float2 slope = float2(plate_at(at + float2(1.5, 0) * one).b - plate_at(at - float2(1.5, 0) * one).b, plate_at(at + float2(0, 1.5) * one).b - plate_at(at - float2(0, 1.5) * one).b);
        float lit = dot(slope, float2(-0.707, -0.707)) / max(length(slope), 0.001);
        float face = smoothstep(0.1, 0.3, deep) * (1.0 - smoothstep(0.6, 0.85, deep));
        if (face * smoothstep(0.35, 0.95, lit) * chrome * 0.75 > other_order)
            amount = other;
    }
    float3 color = lerp(paper.rgb, ink.rgb, amount);
    if (second.g > other_order * 0.92)
        color = lerp(color, hot.rgb, 0.92);

    if (glow > 0.0) { // light that spills over, and the lines of the tube
        float4 around = 0.0;
        [unroll]
        for (int i = 0; i < 14; i++) {
            float angle = i * 2.39996, out_there = 2.6 * sqrt(i + 0.6);
            around += plate_at(at + float2(cos(angle), sin(angle)) * out_there * one * 1.6) / 14.0;
        }
        color *= 1.0 - 0.32 * glow * (0.5 + 0.5 * cos(pixel.y * 3.14159 / max(scale, 1.0) * 0.667));
        color += (ink.rgb * abs(around.r) * 0.38 + hot.rgb * around.g * 0.5) * glow;
        float2 off = uv - 0.5;
        color *= 1.0 - 0.7 * glow * dot(off, off);
    }
    return float4(color, 1.0);
}
