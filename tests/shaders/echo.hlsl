// what's behind it, a while later
float4 effect_main(float2 uv, float2 pixel)
{
    return lerp(memory(uv), behind(uv), 0.2);
}
