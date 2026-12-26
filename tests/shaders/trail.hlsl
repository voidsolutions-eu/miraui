// what the mouse went over stays for a while
parameter(color, tint, float4(1.0, 0.0, 0.0, 1.0))
parameter(pixels, width, 10.0)
parameter(float, stays, 0.9)

float4 effect_main(float2 uv, float2 pixel)
{
    float on = from_mouse(pixel) < width ? 1.0 : 0.0;
    return float4(tint.rgb, max(memory(uv).a * stays, on));
}
