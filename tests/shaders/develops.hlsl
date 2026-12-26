// a picture that comes out slowly
parameter(image, photo, none)

float4 effect_main(float2 uv, float2 pixel)
{
    return lerp(memory(uv), photo(uv), 0.2);
}
