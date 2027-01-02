// for ui::transition(): a roller goes down the sheet and prints the next page over the last one, its ink is still hot behind it

#include "effect.hlsli"
#include "paper.hlsli"

parameter(float, progress, 0.0)
parameter(color, paper, background)
parameter(color, ink, text)
parameter(color, hot, accent)
parameter(pixels, wet, 190)    // how long the ink behind it takes to dry
parameter(pixels, clean, 90)   // and how far before it the last page is wiped off

float4 effect_main(float2 uv, float2 pixel)
{
    float eased = progress * progress * (3.0 - 2.0 * progress);
    float roller = lerp(-clean, size.y + wet, eased), behind_it = roller - pixel.y; // pixels since it was here
    float order = bayer(int2(pixel / max(1.0, floor(scale + 0.3))));
    float thick = 6.0 * scale;
    if (behind_it < 0.0) { // not yet: the last page loses its dots
        float4 last = before(uv);
        last.rgb = lerp(last.rgb, paper.rgb, saturate(1.0 + behind_it / clean) > order ? 1.0 : 0.0);
        return last;
    }
    if (behind_it < thick)
        return float4(ink.rgb, 1.0);
    float4 color = behind(uv);
    float heat = saturate(1.0 - (behind_it - thick) / wet);
    float inked = saturate(distance(color.rgb, paper.rgb) * 1.6); // what's printed is hot, and some of it is on the paper too
    if (heat * heat * (0.12 + 0.88 * inked) > order)
        color.rgb = hot.rgb;
    return color;
}
