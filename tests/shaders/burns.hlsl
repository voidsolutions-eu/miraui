// leads from one look of the window to the next, and remembers how far it is
parameter(float, progress, 0.0)

float4 effect_memory(float2 uv, float2 pixel)
{
    return memory(uv).x + 1.0 / 40.0;
}

float4 effect_main(float2 uv, float2 pixel)
{
    return float4(before(uv).rgb, uv.x < memory(uv).x ? 0.0 : 1.0);
}
