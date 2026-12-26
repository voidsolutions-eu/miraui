// what the mouse went over stays for a while, around the shape too
parameter(pixels, outside, 20.0)

float4 effect_main(float2 uv, float2 pixel)
{
    return float4(1.0, 0.0, 0.0, max(memory(uv).a * 0.9, from_mouse(pixel) < 6.0 * scale ? 1.0 : 0.0));
}
