// for checks.cpp: the old picture goes where there's nothing in another one

parameter(image, mask, none)
parameter(float, progress, 0.0)

float4 effect_main(float2 uv, float2 pixel) {
    float4 color = before(uv);
    return float4(color.rgb, color.a * saturate(mask(uv).a + 1.0 - progress));
}
