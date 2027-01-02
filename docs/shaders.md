# Shaders
A button, a text, a picture, the window: whatever MiraUI draws can be drawn by a shader. Each is one file, written once in HLSL and compiled for Direct3D 11 and Vulkan while the app is built.

## A shader of your own
It says what color a pixel is:
```hlsl
// shaders/plasma.hlsl
#include "effect.hlsli"

parameter(color, color_a, accent)     // type, name, default
parameter(color, color_b, background)
parameter(float, speed, 0.5)

float4 effect_main(float2 uv, float2 pixel) // uv is 0 to 1 across the shape, pixel counts from its top left corner
{
    float wave = sin(uv.x * 6.0 + time * speed) * sin(uv.y * 4.0 - time * speed);
    return lerp(color_a, color_b, wave * 0.5 + 0.5);
}
```
one line of CMake, which takes several files too, or in Visual Studio the file added to the project:
```cmake
miraui_add_shader(app shaders/plasma.hlsl)
```
and it can be drawn, or fill the widgets:
```cpp
#include <shaders/plasma.h> // made from the file while building, a struct with its parameters

effects::draw(core::drawlist(), min, max, shaders::plasma{ .speed = 2.f }, { .rounding = 8.f });

style::fills::button = shaders::plasma{};                          // every button
{
    style::scoped look(style::fills::button, shaders::plasma{ .color_a = t_color(255, 96, 96) });
    widgets::button("Delete");                                     // only the ones in this scope
}
```
Rounded corners, smooth edges, clipping, banding and fading along with a tab are taken care of. `style::fills` has `window`, `panel`, `popup`, `title`, `button`, `tab`, `frame`, `plot` (what's under its line) and `accent` (what's filled in the accent: a toggle that's on, a slider up to its knob, the picked segment). `render::background()` draws `window`. `style::scoped` works with any other value in `style` too. A theme can bring its own, `my_theme.fills.button = shaders::plasma{}` or a line [in its file](look.md#themes-in-files).

**Parameters** are `float`, `float2`, `float4`, `int`, `bool`, `color`, `image` and `pixels`, a size at scale 1 that arrives as big as the display needs it. A color's default is `float4(red, green, blue, alpha)` or one of the theme's: `accent`, `accent_end`, `background`, `panel` or `text`. Those follow the theme when it changes, in C++ they're `effects::theme::accent` and so on. `own` is what a widget has without the shader, eased when the mouse is on it. With a `parameter(color, surface, own)` to start from, a button that's red in one place stays red under a shader for all buttons. An app says which one it is for what it draws itself, `{ .rounding = 8.f, .color = t_color(200, 60, 45) }`. Files it includes are found by themselves, from the folder the shader is in, and can have parameters too. A mistake in one stops the build and says the line it's on.

For settings and files they have names, and values that are text:
```cpp
effects::t_fill fill = shaders::plasma{};
effects::set_value(fill, "speed", "2"); // false when there's no such parameter or it can't be that
effects::value(fill, "color_a");        // "accent", one of its own is "#3CAAAA"
effects::as_code(fill);                 // "shaders::plasma{ .speed = 2.f }"
```

**What every shader has:**
| | |
|---|---|
| `time` | seconds, stands still while the window isn't focused. `.fps` is how often a second it goes on, 0 is in every frame. What moves slowly looks the same with 30, and the window rests in between |
| `mouse` | where the mouse is, like `uv`. `(-10, -10)` while it isn't over the window |
| `hovered`, `held` | 0 to 1 and eased, when it fills a widget |
| `size`, `rounding`, `scale` | of the shape in pixels, of its corners, of the UI on this display |
| `from_edge` | how many pixels it's from the shape's edge, negative inside of it |
| `right_to_left` | 1 in a UI that goes from right to left. The shader isn't mirrored then, `lerp(uv.x, 1.0 - uv.x, right_to_left)` is for one that begins at a side |
| `image(uv)` | the picture it's given: `shaders::ripple{ .image = resources::images::get("test").texture }` |
| `behind(uv)` | what's drawn under it. `.reach` is how far past its edges it looks, less is cheaper |
| `before(uv)` | what the window looked like before, for [`ui::transition()`](#from-one-look-to-the-next) |
| `memory(uv)` | what the shader itself returned there a moment ago, see [below](#a-shader-with-a-memory) |
| `rounded_rect_distance()`, `coverage()`, `dither()` | see `ui/shaders/effect.hlsli` |

Pictures can have names: `parameter(image, photo, none)` is `.photo` in C++ and read with `photo(uv)`. A shader has up to two, `behind()`, `before()` and `memory()` count as one each. What it returns is blended by its alpha, except with `behind()`, where it takes the place of what's there. One that uses `time` keeps the window drawing while it shows, the others don't, and a line like `parameter(float, fps, 30)` says how often.

**Around its shape:** with a parameter called `outside` a shader draws that far past its shape too, for a glow, a shadow or a ring. A widget filled with one leaves out its own border and glow. It may leave the panel it's in, but not where the panel cuts off the shape itself, like one that's scrolled halfway out.
```hlsl
parameter(color, light, accent)
parameter(pixels, outside, 12)

float4 effect_main(float2 uv, float2 pixel)
{
    return float4(light.rgb, exp(-4.0 * abs(from_edge) / outside)); // brightest right at the edge
}
```

**On text and everything else:** text takes a shader where it takes a color. What's drawn between `effects::begin()` and `effects::end()` does too, icons, circles or lines, and keeps its own shape:
```cpp
render::text::draw(core::drawlist(), pos, shaders::plasma{}, "Welcome");

effects::begin(core::drawlist(), center - half, center + half, shaders::plasma{}); // it spreads over the rect
core::drawlist()->circle(center, radius, t_color(255, 255, 255), 6.f);
effects::end(core::drawlist());
```

## A shader with a memory
`memory(uv)` is what the shader itself returned there a moment ago. That's enough for whatever leaves a trail, spreads, flows or fades away:
```hlsl
parameter(color, tint, accent)
parameter(pixels, width, 7)

float4 effect_main(float2 uv, float2 pixel)
{
    float now = saturate(1.0 - from_mouse(pixel) / width); // the mouse just went by here
    float was = memory(uv).a * 0.96 - 0.002;               // or it did a while ago
    return float4(tint.rgb, max(now, was));
}
```
![smoke that swirls behind the widgets, water over them, a comet's tail and the game of life](../assets/preview_memory.webp)

Nothing else is different. It's drawn, fills widgets, is a window's background or leads from one look to the next like any other, and can be changed while the app runs.

What it has to remember isn't always a color. With a function called `effect_memory()` that's four numbers for every pixel, which mean what the shader wants them to, and `effect_main()` only says what they look like. These are waves:
```hlsl
parameter(pixels, grid, 2.0)

float4 effect_memory(float2 uv, float2 pixel) // how high the water is, and how high it was before
{
    float2 x = float2(texel.x, 0.0), y = float2(0.0, texel.y);
    float around = memory(uv - x).x + memory(uv + x).x + memory(uv - y).x + memory(uv + y).x;
    return float4((around * 0.5 - memory(uv).y) * 0.98 - mouse_brush(pixel, 8.0 * scale), memory(uv).x, 0.0, 0.0);
}

float4 effect_main(float2 uv, float2 pixel) // whatever is drawn under it shows through
{
    return behind(uv + (memory(uv + texel).x - memory(uv - texel).x) * 0.02);
}
```
| | |
|---|---|
| `memory(uv)` | past the shape's edges it's what's at the edge, and 0 where there wasn't anything yet |
| `texel` | how far it is to the next pixel of it, `memory(uv + float2(texel.x, 0.0))` is the one to the right |
| `mouse_was` | where the mouse was then |
| `from_mouse(pixel)` | how many pixels it is from there to the way the mouse has gone since. It leaves no gaps, however fast that was |
| `mouse_brush(pixel, width)` | how much of a soft brush went over there that the mouse pulls along. All of a stroke adds up to 1, and it's 0 while the mouse rests |

* It goes on 60 times a second whatever the display does, so it looks the same everywhere. A `parameter(float, fps, 12)` is for another speed, with 0 it's once in every frame.
* `parameter(pixels, grid, 2.0)` makes the memory's pixels that large. What's soft looks the same with it and costs a quarter.
* Each widget and each place it's drawn in has a memory of its own, for as long as it shows and 10 seconds after that. In a loop `core::push_id()` tells them apart, like widgets, and one that wasn't there before starts from nothing. When the shape gets another size, what's in it stays where it is.
* Once nothing in it changes anymore the window rests. That comes sooner when a little is taken away each time, like the 0.002 above.
* Only an app that has such a shader has any of this in it. The graphics card keeps two pictures for each, with 16 bits for a number.

## From one look to the next
`ui::transition()` keeps a picture of the window as it is, and a shader leads from there to what the window shows from now on. That can be anything, another theme, tab or page:
```cpp
if (widgets::button("Night")) {
    const t_vec2 from = core::in_window(core::last.rect).center() / ui::size; // the button, 0 to 1 across the window
    ui::transition(shaders::burn{ .from = from }, 0.8f);
    style::themes::set(style::themes::dark);
}
```
```hlsl
parameter(float, progress, 0.0) // goes from 0 to 1 in those 0.8 seconds

float4 effect_main(float2 uv, float2 pixel)
{
    return uv.x < progress ? behind(uv) : before(uv); // the new picture comes in from the left
}
```
![fire leads from the dark theme to the light one](../assets/preview_transition.jpg)

* It's drawn over everything, popups too, and everything can be used meanwhile. What eases by itself, like a theme's colors, is there at once under it.
* Another one that begins before the first is done starts with what the window shows by then.
* A third argument is the part of the window it's for, a card that turns or a page next to a list. It's all of it without one.
* With less motion, or when the window hasn't shown anything yet, there's just the new look.

The one in the picture is `burn.hlsl` in `examples/shaders/shaders/`, `wave.hlsl` and `crumble.hlsl` are next to it. One with a [memory](#a-shader-with-a-memory) begins with an empty one each time.

## Changing a shader while the app runs
Debug builds reload a shader. Save its file, or one it includes, while the app runs and the window shows the change. That goes for its parameters too, a new one or another default doesn't need a build, F12 has them all [to try out](tools.md#tools). Only the struct in C++ gets them with the next one. A mistake shows in the window with the line it's in, and the last version that worked stays. Release builds have nothing of this in them, and `-DMIRAUI_SHADER_RELOAD=OFF` turns it off for debug builds.

`examples/shaders/` (`build/mira_shaders`) is a gallery to start from: light curtains as the background, buttons lit up by the mouse, one with a light running around it, stripes, a grid of dots, a light that slides over text, a picture under water, a glass lens, a picture pressed into glass, and fire, a wave and falling grains that lead from one theme to the other. The ones with a memory are on a page of their own: smoke that's a real fluid, water over widgets, a comet's tail and the game of life. `miraui_benchmark --shaders` lists what each shader costs the GPU.

## Written in the app
A shader gets other code from the app itself, too. That's for people who write one for their window, or for a place to try some:
```cmake
miraui_add_shader(app mine.hlsl)
miraui_add_shader_compiler(app)
```
```cpp
static std::string code = "..."; // the same as in mine.hlsl
static effects::t_mistake mistake;

if (widgets::code_area("##mine.hlsl", &code, 20, { .numbers = true, .marked = mistake.line })) // 20 lines
    effects::rewrite(shaders::mine::shader, code, &mistake); // false when there's a mistake in it, then nothing changes
```
Everything that's drawn with `shaders::mine` shows it from the next frame on. It's written like one in a file, and compiling one takes one to three milliseconds.

![code on the left, widgets and a text in the silk it makes on the right, and a slider for each of its parameters](../assets/preview_playground.png)

That's `examples/playground/` (`build/mira_playground`), which draws widgets with what's written in it. Fourteen of them are there to begin with.
* It may have other parameters than the struct in C++. `shaders::mine::shader.parameters` are those it has, with their names, types and comments, and `effects::set_value(fill, "speed", "2")` is for any of them. A fill keeps what it was given when the code changes.
* One that never ends stops the graphics card, until the system takes it away from the app. The code from before comes back then, and `effects::mistakes` says why. Not every browser gives the card back before the page is loaded again. An app that keeps the code for the next time should see to it that it isn't drawn again right away, the playground does.
* On Windows the compiler is Direct3D's own. On Linux it's 4 MB in the app, and in a browser two files next to it, 0.7 MB to load. Without `miraui_add_shader_compiler()` there's nothing of this in an app.

## The ones that are there
What MiraUI draws its own look with, in `mira::effects` (`ui/effects/effects.h`), for any draw list:
* `gradient`: two color gradient with exact rounded corners, optionally sliding back and forth (groupbox titles)
* `glow`: soft glow around an item (the active tab, hovered buttons)
* `blur`: frosted glass, blurs what was drawn before it and tints it (the combo and color picker popups, and the panels with the shader background). `style::window::glass_blur` is its radius there
* `background`: blobs of color drifting over a base color, the window background when `style::window::background` is `shader`
* `noise`: film grain that lightens and darkens pixels at random, static or changing 24 times a second. `style::window::noise` sets how strong it is over the window background, the panels and the combo popup (0 turns it off)

A theme can turn each of them down or off, see [Your own look](look.md). They're in `ui/shaders/`, bring their own `main()` and share one set of constants (`effects::t_constants`). `miraui_add_shader(app file.hlsl OWN_MAIN)` takes such a file, in `miraUI.vcxproj` it says what it uses, `<Uses>0</Uses>` or `<Uses>uses_backdrop</Uses>`.
