// adds up how much of the mouse's brush went over each place
parameter(pixels, width, 12.0)
parameter(pixels, grid, 1.0)

float4 effect_memory(float2 uv, float2 pixel)
{
    return float4(memory(uv).x + mouse_brush(pixel, width), 0.0, 0.0, 1.0);
}

float4 effect_main(float2 uv, float2 pixel)
{
    return float4(memory(uv).x * 0.5, 0.0, 0.0, 1.0); // 1 is half of what a screen can show
}
