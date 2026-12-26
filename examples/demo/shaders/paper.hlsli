// what the shaders that print have in common: the order of the dots, and the paper

float bayer(int2 p) // 0 to 1 in an order that looks like none, 8 by 8
{
    int x = p.x & 7, y = p.y & 7, v = x ^ y;
    int m = ((v & 1) << 5) | ((y & 1) << 4) | ((v & 2) << 2) | ((y & 2) << 1) | ((v & 4) >> 1) | ((y & 4) >> 2);
    return (m + 0.5) / 64.0;
}
float speck(float2 p)
{
    uint2 q = uint2(int2(floor(p)) + 65536) * uint2(1597334673u, 3812015801u);
    uint n = (q.x ^ q.y) * 1597334673u;
    n ^= n >> 16; n *= 2246822519u; n ^= n >> 13;
    return n * (1.0 / 4294967295.0);
}
float smooth_noise(float2 p)
{
    float2 i = floor(p), f = frac(p), u = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(speck(i), speck(i + float2(1, 0)), u.x), lerp(speck(i + float2(0, 1)), speck(i + 1.0), u.x), u.y);
}
float cloud(float2 p)
{
    float2 q = p / 163.0;
    float a = q.x + 0.84 * smooth_noise(float2(q.y + 5.0, q.x * 1.3)), b = q.y + 0.66 * smooth_noise(float2(q.x + 6.0, q.y * 0.8));
    float thick = 0.42 * smooth_noise(float2(a, b)) + 0.32 * smooth_noise(float2(b * 2.3, a * 2.4)) + 0.17 * smooth_noise(float2(a * 5.8, b * 6.7)) + 0.09 * smooth_noise(q * 24.0);
    return saturate(0.042 + 1.58 * (thick - 0.47));
}
float paper_ink(float2 p, float wash, float order, float dust) // how much ink is in the paper itself, in dots
{
    wash *= wash * (0.64 + 0.84 * speck(p / 2.55 + 911.0)) * (0.34 + 0.65 * dust);
    return order < wash ? 0.18 : order < 0.19 * (0.37 + dust) ? 0.055 : 0.0;
}
