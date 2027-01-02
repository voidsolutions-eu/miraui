// silk. change something in here and look at the widgets

#include "effect.hlsli"

parameter(color, first, accent)
parameter(color, second, accent_end)
parameter(float, folds, 1.6)  // 0.5 to 4
parameter(float, speed, 0.5)  // 0 to 3
parameter(float, shine, 0.2)  // 0 to 1
parameter(pixels, large, 60)  // 10 to 200

// uv is 0 to 1 across the shape, pixel counts from its corner
float4 effect_main(float2 uv, float2 pixel)
{
    float2 p = (pixel - size * 0.5) / large;
    float t = time * speed;
    for (int i = 1; i < 5; i++) { // folded again and again
        float2 by = float2(sin(p.y * i + t), cos(p.x * i - t * 0.7));
        p += by * folds / i * 0.5;
    }
    float height = 0.5 + 0.5 * sin(p.x + p.y);

    float3 color = lerp(second.rgb, first.rgb, height);
    color *= 0.35 + 0.65 * height;
    color += pow(height, 8.0) * shine;
    float away = length(pixel - mouse * size) / large;
    color += exp(-away) * 0.3; // a light where the mouse is
    return float4(color, 1.0);
}
