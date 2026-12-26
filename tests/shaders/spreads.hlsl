// what's at the left goes on to the right, by a pixel of the memory in every step
parameter(color, tint, float4(0.0, 1.0, 0.0, 1.0))
parameter(pixels, grid, 2.0)

float4 effect_main(float2 uv, float2 pixel)
{
    return uv.x < texel.x ? tint : memory(uv - float2(texel.x, 0.0));
}
