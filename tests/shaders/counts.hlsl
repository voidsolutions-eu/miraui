// red says how many steps there were, as long as it's less than a number of them
parameter(float, most, 200.0)
parameter(pixels, grid, 1.0)

float4 effect_memory(float2 uv, float2 pixel)
{
    return float4(min(memory(uv).x + 1.0, most), uv, 1.0);
}

float4 effect_main(float2 uv, float2 pixel)
{
    return float4(memory(uv).x / 255.0, memory(uv).yz, 1.0);
}
