#ifndef MIRAUI_EFFECT
#define MIRAUI_EFFECT

// shared by the effect pixel shaders. each one is compiled twice from the same source:
// by fxc for d3d11, and by glslangValidator for vulkan, which defines VULKAN. for a browser it's that as well, with WEB

#ifdef VULKAN
#define vk_location(n) [[vk::location(n)]]
#ifdef WEB // webgl has no sets
#define effect_texture(name, slot, set) [[vk::binding(slot, 0)]] Texture2D name
#else
#define effect_texture(name, slot, set) [[vk::binding(0, set)]] Texture2D name
#endif
#else
#define vk_location(n)
#define effect_texture(name, slot, set) Texture2D name : register(t##slot)
#endif

struct ps_input { // what place.hlsl hands over
    float4 pos : SV_POSITION; // pixel center in framebuffer pixels
    vk_location(0) float4 col : COLOR0; // white, every effect multiplies its alpha by col.a so a draw list's vertices can fade it
    vk_location(1) float2 uv : TEXCOORD0;
};

#ifdef VULKAN
#define effect_buffer [[vk::binding(0, 1)]] cbuffer effect_block
#else
#define effect_buffer cbuffer effect_block : register(b0)
#endif

#ifdef EFFECT_MAIN // a shader made of an effect_main(), its generated file defines what it has. see miraui_add_shader()
effect_buffer { // matches mira::effects::t_inputs, the parameters come after it
    float4 effect_rect; // min x, min y, max x, max y in framebuffer pixels
    float2 size;        // of the shape in pixels
    float2 mouse;       // like uv: 0 to 1 across the shape, further away outside of it. (-10, -10) while it isn't over the window
    float time;         // in seconds, stands still while the window isn't focused
    float rounding;     // of the corners in pixels, they're cut off already
    float hovered;      // 0 to 1, eased, when the shader fills a widget
    float held;         // the same while it's pressed
    float scale;        // of the ui on this display, a line two pixels wide at scale 1 is 2 * scale
    float effect_own_shape; // what's drawn has a shape of its own, see effects::begin()
    float effect_alpha;
    float right_to_left; // 1 in a ui that's laid out from the right. the shader isn't mirrored, lerp(uv.x, 1.0 - uv.x, right_to_left) is for one that begins at a side
    EFFECT_PARAMETERS
#ifdef EFFECT_MEMORY // matches mira::effects::t_step_inputs, the generated file fills up to where a float4 begins
    float2 mouse_was;       // where it was a step ago, like mouse
    float2 texel;           // from one pixel of the memory to the next: memory(uv + float2(texel.x, 0.0)) is the one to the right
    float2 effect_fit;      // from uv to where that is in the memory, it can be from when the shape had another size
    float2 effect_shift;
    float2 effect_first;    // the uv the memory begins at, below 0 with a parameter(pixels, outside, 12.0)
    float effect_remembers; // 0 when it's drawn into the window, 1 in a step, 2 when it's only asked what one would change
    float effect_unused;
#endif
};

static float from_edge; // how far the pixel is from the edge of the shape in pixels, negative inside of it

// declares a parameter, miraui_add_shader() reads these and makes the c++ side from them: parameter(type, name, default)
#define parameter(type, name, value)

#elif !defined(EFFECT_NONE) // a shader with its own main(), like the ones in this folder. EFFECT_NONE is for one that's no effect
struct effect_constants { // matches mira::effects::t_constants
    float4 rect;     // min x, min y, max x, max y in framebuffer pixels
    float4 color_a;
    float4 color_b;
    float4 color_c;
    float4 params;   // x is always the corner rounding in pixels, the rest depends on the effect
};
effect_buffer { effect_constants effect; };
#define effect_rect effect.rect
#endif

// whatever the draw has: the font atlas for most effects, the backdrop copy for blur
effect_texture(source_texture, 0, 0);
SamplerState source_sampler : register(s0);

float rounded_rect_distance(float2 p, float4 rect, float rounding) { // signed distance to the edge, negative inside
    float2 half_size = (rect.zw - rect.xy) * 0.5;
    float2 center = rect.xy + half_size;
    rounding = min(rounding, min(half_size.x, half_size.y));
    float2 q = abs(p - center) - half_size + rounding;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - rounding;
}

float coverage(float distance) { // antialiased edge, one pixel wide
    return saturate(0.5 - distance);
}

float dither(float2 p) { // +-half a step of 8 bit color, breaks up banding in smooth gradients
    return (frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
}

#ifndef EFFECT_NONE
float2 local_position(float2 p) { // 0 to 1 across the effect's rect
    return (p - effect_rect.xy) / max(effect_rect.zw - effect_rect.xy, 1.0);
}
#endif

// a picture given to the shader: image(uv), or a parameter(image, photo, none) that's read with photo(uv). uv is 0 to 1 across it
#define effect_picture(name, slot, set) \
    effect_texture(name##_texture, slot, set); \
    float4 name(float2 uv) { return name##_texture.Sample(source_sampler, uv); }

#ifdef EFFECT_BEHIND
effect_texture(behind_texture, 1, 2);
float4 behind(float2 uv) { // what's drawn under the shape, uv 0 to 1 across the shape. it can look past the shape's edges too
    float2 frame;
    behind_texture.GetDimensions(frame.x, frame.y);
    float4 color = behind_texture.SampleLevel(source_sampler, (effect_rect.xy + uv * size) / frame, 0);
    return float4(color.rgb / max(color.a, 0.001), color.a); // the frame holds colors multiplied by their alpha
}
#endif

// what the window looked like before a ui::transition(), at the same place. nothing is drawn with it at any other time
#define effect_before(slot, set) \
    effect_texture(before_texture, slot, set); \
    float4 before(float2 uv) { \
        float2 frame; \
        before_texture.GetDimensions(frame.x, frame.y); \
        float4 color = before_texture.SampleLevel(source_sampler, (effect_rect.xy + uv * size) / frame, 0); \
        return float4(color.rgb / max(color.a, 0.001), color.a); \
    }

// a shader that reads memory(uv) has one, see effects::t_memory: a picture of its own that it's drawn into a number of times a second,
// its fps says how many. each time is a step. the window shows that picture, or what effect_main() makes of it when there's an
// effect_memory() as well, which is the one the steps are done with then. the generated file defines EFFECT_MEMORY
#ifdef EFFECT_MEMORY
#ifdef EFFECT_OWN_MEMORY // four numbers that can mean anything
float4 effect_packed(float4 given) { return given; }
float4 effect_unpacked(float4 kept) { return kept; }
#else // a color, it's kept multiplied by its alpha to look right between two pixels
float4 effect_packed(float4 given) { return float4(given.rgb * given.a, given.a); }
float4 effect_unpacked(float4 kept) { return float4(kept.rgb / max(kept.a, 0.00001), kept.a); }
#endif

// what the shader returned there a step ago, uv 0 to 1 across the shape. past the edges it's what's at the edge, and all 0 where there
// wasn't anything yet. right on a pixel it's that one exactly: a sampler is a tiny bit off, which would blur what stays there for long
#define effect_remembered(slot, set) \
    effect_texture(memory_texture, slot, set); \
    float4 memory(float2 uv) { \
        float2 pixels; \
        memory_texture.GetDimensions(pixels.x, pixels.y); \
        float2 at = clamp(uv, effect_first, 1.0 - effect_first) * effect_fit + effect_shift, off = abs(at - 0.5); \
        float2 pixel = at * pixels - 0.5, whole = round(pixel); \
        float4 kept = 0.0; \
        [branch] \
        if (max(off.x, off.y) < 0.50005) { \
            [branch] \
            if (all(abs(pixel - whole) < 0.004)) \
                kept = memory_texture.Load(int3(clamp(whole, 0.0, pixels - 1.0), 0)); \
            else \
                kept = memory_texture.SampleLevel(source_sampler, at, 0); \
        } \
        return effect_unpacked(kept); \
    }

float from_mouse(float2 pixel) { // how far that is from the way the mouse went since the last step, in pixels. very far while it isn't over the window
    float2 from = mouse_was * size, way = mouse * size - from;
    float along = saturate(dot(pixel - from, way) / max(dot(way, way), 0.0001));
    return mouse.x > -9.5 ? length(pixel - from - way * along) : 100000.0;
}

// a soft brush as wide as that, in pixels, and the mouse pulls it along: how much of it went over there since the last step. all of a
// stroke adds up to 1 in its middle, however fast it was, and while the mouse rests it's 0
float mouse_brush(float2 pixel, float width) {
    float2 from = mouse_was * size, way = mouse * size - from;
    float far = length(way);
    way /= max(far, 0.0001);
    float2 to = (pixel - from) / max(width, 0.0001);
    float along = dot(to, way), aside = dot(to, float2(-way.y, way.x));
    return mouse.x > -9.5 ? exp(-aside * aside) * (tanh(along * 1.2) - tanh((along - far / max(width, 0.0001)) * 1.2)) * 0.5 : 0.0;
}
#endif

#endif
