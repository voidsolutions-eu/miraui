// prints whatever is drawn under it, also what another shader made: the darker it is there, the more ink. what's bright
// and has a strong color goes on the second plate

#include "effect.hlsli"
#include "paper.hlsli"

parameter(color, paper, background)
parameter(color, ink, text)
parameter(color, hot, accent)
parameter(float, dots, 2.0)       // 1 to 8
parameter(float, contrast, 1.3)   // 0.5 to 3
parameter(float, second, 0.7)     // 0 to 2, how much goes on the second plate

float4 effect_main(float2 uv, float2 pixel)
{
    float cell = max(1.0, floor(dots * scale + 0.3));
    int2 dot_at = int2(floor(pixel / cell));
    float2 at = (dot_at + 0.5) * cell / size;
    float3 seen = behind(at).rgb, shifted = behind(min(at + float2(1.4, 0.9) * scale / size, 1.0 - 0.5 / size)).rgb;
    float bright = saturate((dot(seen, float3(0.299, 0.587, 0.114)) - 0.5) * contrast + 0.5);
    float strong = max(shifted.r, max(shifted.g, shifted.b)) - min(shifted.r, min(shifted.g, shifted.b));

    bool dark_paper = dot(paper.rgb, 1.0) < dot(ink.rgb, 1.0); // light ink shows what's bright
    float amount = dark_paper ? bright : 1.0 - bright;
    float2 sheet = pixel / scale;
    float order = bayer(dot_at);
    float3 color = lerp(paper.rgb, ink.rgb, amount > order ? 0.96 : paper_ink(sheet, cloud(sheet), order, speck(pixel + 77.0)));
    if (strong * second * smoothstep(0.1, 0.6, dot(shifted, 0.34)) > bayer(int2(dot_at.y + 5, dot_at.x + 2)))
        color = lerp(color, hot.rgb, 0.92);
    return float4(color, 1.0);
}
