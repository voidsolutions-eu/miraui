// smoke that the mouse stirs. it's a real fluid: how much the air turns at a place goes along with the air,
// and the way of the air comes from everything that turns around it

#include "effect.hlsli"

parameter(color, tint, accent)
parameter(color, tint_end, accent_end)
parameter(pixels, grid, 2.0)   // how big its cells are, small ones are finer and slower
parameter(pixels, width, 11)   // of what the mouse leaves behind
parameter(float, stays, 0.992) // so much of it is left after a step, there are 60 a second
parameter(float, rises, 0.015)
parameter(float, push, 0.22)   // so much of the mouse's speed goes to the air

// what's kept for a cell: how much it turns there, the same over a few cells and over many, and how much smoke is in it
float4 effect_memory(float2 uv, float2 pixel)
{
    // rings of cells around it, each twice as far away as the one before
    float2 speed = 0.0; // in cells a step
    [unroll]
    for (int ring = 0; ring < 5; ring++)
        [unroll]
        for (int i = 0; i < 8; i++) {
            float angle = (i + ring * 0.5) * 0.7853982;
            float2 to = float2(cos(angle), sin(angle)) * exp2(ring);
            float4 there = memory(uv + to * texel);
            speed += float2(to.y, -to.x) * 0.0866 * (ring < 2 ? there.x : ring < 4 ? there.y : there.z);
        }
    float2 before = uv - speed * texel; // where the air was a step ago
    float4 from = memory(before);

    float2 x = float2(texel.x, 0.0), y = float2(0.0, texel.y), way = (mouse - mouse_was) / texel;
    float across = mouse_brush(pixel + x * size, width) - mouse_brush(pixel - x * size, width);
    float along = mouse_brush(pixel + y * size, width) - mouse_brush(pixel - y * size, width);
    float turns = from.x * 0.997 + (across * way.y - along * way.x) * 0.5 * push; // it turns at both sides of a push
    turns -= (memory(uv + x).w - memory(uv - x).w) * rises;                       // and of what rises
    turns -= clamp(turns, -0.0003, 0.0003);                                       // in the end it's still

    float smoke = from.w * stays - 0.0005;
    if (any(before != saturate(before)))
        smoke = 0.0; // none comes in from outside
    smoke += mouse_brush(pixel, width) * 0.6;

    float2 corner = texel * float2(1.0, -1.0);
    float few = memory(uv + texel).x + memory(uv - texel).x + memory(uv + corner).x + memory(uv - corner).x;
    float many = memory(uv + texel * 3.0).y + memory(uv - texel * 3.0).y + memory(uv + corner * 3.0).y + memory(uv - corner * 3.0).y;
    return float4(clamp(turns, -2.0, 2.0), few * 0.25, many * 0.25, clamp(smoke, 0.0, 2.0));
}

float4 effect_main(float2 uv, float2 pixel)
{
    float2 x = float2(texel.x, 0.0), y = float2(0.0, texel.y);
    float smoke = memory(uv).w;
    float light = dot(float2(memory(uv + x).w - memory(uv - x).w, memory(uv + y).w - memory(uv - y).w), float2(1.2, 1.6)); // from the top left
    float3 color = lerp(tint.rgb, tint_end.rgb, saturate(smoke * 1.2)) * (1.0 + clamp(light, -0.35, 0.8));
    return float4(saturate(color + pow(saturate(smoke * 0.7), 3.0) * 0.4), 1.0 - exp(-smoke * 2.5));
}
