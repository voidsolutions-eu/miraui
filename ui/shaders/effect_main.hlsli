// the entry point of a shader made of an effect_main(): cuts off the corners, smooths the edges, evens out banding and
// fades it with what it's drawn on. its generated file includes effect.hlsli, the shader and then this, see celosui_add_shader()

float4 effect_shown(ps_input input) // in the window
{
    from_edge = rounded_rect_distance(input.pos.xy, effect_rect, rounding);
#if defined(EFFECT_MEMORY) && !defined(EFFECT_OWN_MEMORY)
    float4 color = memory(local_position(input.pos.xy)); // its last step
#else
    float4 color = effect_main(local_position(input.pos.xy), input.pos.xy - effect_rect.xy);
#endif
    color.rgb += dither(input.pos.xy);
#ifdef EFFECT_OUTSIDE // it goes on past the edge, for as many pixels as its parameter says
    float shape = coverage(from_edge - outside);
#else
    float shape = coverage(from_edge);
#endif
    [branch]
    if (effect_own_shape > 0.0)
        shape = source_texture.SampleLevel(source_sampler, input.uv, 0).a; // of the glyph. what isn't text has all of it
    shape *= input.col.a * effect_alpha;
#ifdef EFFECT_BEHIND // drawn without blending, what it returns takes the place of what's there. see blur.hlsl
    color = float4(saturate(color.rgb) * color.a, color.a);
    return lerp(behind_texture.Load(int3(input.pos.xy, 0)), color, shape);
#else
    return float4(color.rgb, color.a * shape);
#endif
}

#ifdef EFFECT_MEMORY
float4 effect_step(float2 at) // into the memory, at is the pixel in there
{
    float2 uv = at * texel + effect_first;
    from_edge = rounded_rect_distance(effect_rect.xy + uv * size, effect_rect, rounding);
#ifdef EFFECT_OWN_MEMORY
    float4 now = effect_memory(uv, uv * size);
#else
    float4 now = effect_packed(effect_main(uv, uv * size));
#endif
    now = (asuint(now) & 0x7f800000u) == 0x7f800000u ? (float4)0.0 : clamp(now, -60000.0, 60000.0); // one that isn't a number would spread, and larger ones don't fit
    [branch]
    if (effect_remembers > 1.5) { // the pixels that are drawn are counted, to find out if any still changes. what's kept has 11 bits, less than that is no difference
        float4 was = memory_texture.Load(int3(at, 0));
        if (all(abs(now - was) <= max(abs(was) / 1024.0, 0.0000075)))
            discard;
    }
    return now;
}

float4 main(ps_input input) : SV_Target
{
    float4 color;
    [branch]
    if (effect_remembers > 0.5)
        color = effect_step(input.pos.xy);
    else
        color = effect_shown(input);
    return color;
}
#else
float4 main(ps_input input) : SV_Target
{
    return effect_shown(input);
}
#endif
