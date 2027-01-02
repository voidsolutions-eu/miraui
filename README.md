# MiraUI
A C++20 UI framework for Windows (Win32 + DirectX 11), Linux (GLFW + Vulkan) and the browser (WebGL 2). An app is ten lines, a window full of widgets takes less than a tenth of a millisecond to build, and whatever is in it can be drawn by a shader of your own.

It's immediate mode: an app says in every frame what's in its window, and only what's different from the last one is drawn. It started on top of Dear ImGui and has replaced all of it, down to the draw lists, fonts and renderers.

![the demo: a sigil draws itself in hot ink, a word becomes another one, the fall through them, and the themes](assets/preview.webp)

| | |
|---|---|
| ![a sigil that's being drawn, the ink is still red where the pen was last](assets/preview.png) | ![the same in green and amber on a dark tube](assets/preview_phosphor.png) |
| A sigil, one of a million, drawn in ink that's hot at first | Phosphor, the same window on a tube from 1981 |
| ![rings in a sigil with other sigils in them](assets/preview_abyss.png) | ![themes to pick from, each printed in its own colors](assets/preview_look.png) |
| The abyss: sigils in sigils, without an end | Themes, colors, corners and ink, while it runs |
| ![fire made of dots of ink, next to its code](assets/preview_code.png) | ![30,000 specks of ink in the shape of a word](assets/preview_dust.png) |
| Shaders next to all of the code they take, printed by another one | 30,000 specks of ink, moved and drawn again in every frame |
| ![graphite theme, a table with a million rows](assets/preview_graphite.png) | ![shaders on widgets, text and pictures](assets/preview_shaders.png) |
| Graphite, a flat theme without effects, and a million rows | Shaders on widgets, text and pictures (`examples/shaders/`) |

That's the [demo](examples/README.md#the-demo), to see how far it goes. It begins with much less:

## A whole app
```cmake
cmake_minimum_required(VERSION 3.21)
project(hello)
add_subdirectory(miraUI) # its folder, or let FetchContent download it
miraui_app(hello main.cpp NAME "Hello")
```
```cpp
#include <ui/ui.h>
using namespace mira;

static std::string name;

static void draw() { // what's in the window, in every frame
    widgets::text_box("Your name", &name);
    if (widgets::button("Say hello"))
        widgets::toast(("Hello " + name).c_str());
}

int main() { return ui::run("Hello", window::page<draw>); }
```
| ![a window with a text box, a button and a toast](assets/preview_first.jpg) | ![the same window, waves of light behind frosted glass](assets/preview_first_shader.jpg) | ![the same window, light and orange with sharp corners and another font](assets/preview_first_theme.jpg) |
|---|---|---|
| That's all of it | One more line, and a [shader](#a-shader-of-your-own) | Or a [theme](#a-look-of-your-own), a few lines of text |

Nothing has to be set up, laid out or cleaned up, and the values are the app's own variables. [An app](docs/app.md) has what comes after that: more panels, its icon, settings and other threads.

## A shader of your own
A file with one function that says what color a pixel is, `plasma.hlsl`:
```hlsl
#include "effect.hlsli"

parameter(color, color_a, accent) // follows the theme, and can be another one wherever it's used
parameter(color, color_b, background)

float4 effect_main(float2 uv, float2 pixel) // uv goes from 0 to 1 across what it fills
{
    float wave = sin(uv.x * 7.0 + time + 2.0 * sin(uv.y * 4.0 - time * 0.6));
    return lerp(color_b, color_a, 0.5 + 0.5 * wave);
}
```
`miraui_add_shader(hello plasma.hlsl)` in CMake makes a struct of it, and that goes wherever there's something to fill:
```cpp
#include <shaders/plasma.h>

style::fills::window = shaders::plasma{};                                      // behind everything, before ui::run() for example
style::fills::button = shaders::plasma{ .color_a = t_color(255, 96, 96) };     // every button, or only some in a scope
render::text::draw(core::drawlist(), core::cursor(), shaders::plasma{}, "Hi"); // or a text
```
Save the file while a debug build runs, and its window shows the change. A shader also knows the mouse, bends what's [under it](docs/shaders.md#a-shader-of-your-own), [remembers](docs/shaders.md#a-shader-with-a-memory) what it drew a moment ago for trails, water and smoke, and leads [from one look to the next](docs/shaders.md#from-one-look-to-the-next).

[The playground](examples/playground/) is a place to try that: the code on one side, widgets on the other, and a moment after a key they're drawn with what it says.

## A look of your own
Every color, size, font, icon and speed has a name, in C++ and in a text file:
```
base = light
accent = #E4572E
font.text = mono 15
size.rounding = 0
button.fill = accent
button.text = #FFFFFF
```
```cpp
style::themes::watch("mine.theme"); // and again each time it's saved
```
F12 in a debug build finds them all in the running app: click something, change what it's drawn with, save the theme. [Your own look](docs/look.md) also has how to change one widget, and how to draw it yourself.

## How fast it is
What the processor does for a frame, on one core at 2.1 GHz:

| | |
|---|---|
| A window with most of the widgets | 0.06 ms |
| A million rows in a table, while they're scrolled | 0.13 ms |
| Ten thousand messages with Markdown, code and changes in a file of 1,000 lines | 0.16 ms |
| A megabyte of text, while it's typed in | 0.13 ms |
| Finding out what's different from the last frame, so only that is drawn | 0.002 to 0.06 ms |
| A window in which nothing changes | it isn't drawn at all, and waits |

No frame allocates memory. `miraui_benchmark` measures all of this and more, and the tests fail when a change draws, copies or allocates more than before.

Without drawing them in between, a frame of sixty widgets is built in 0.014 ms, and the same ones take 0.017 ms in Dear ImGui 1.92.9b. [`miraui_compare`](docs/tools.md#mirauis-own-tests-and-the-benchmark) times both in turns.

## What there is
* **[Widgets](docs/widgets.md)**: buttons, sliders, text boxes, menus, dialogs, lists, [tables](docs/widgets.md#tables) that are sorted, searched and arranged by the user, [trees](docs/widgets.md#trees), [plots](docs/widgets.md#plots) of ten million values, [dragging](docs/widgets.md#dragging) with a line of code at either end, cards that [go to their new place](docs/widgets.md#things-that-change-places) like on a spring, and [your own](docs/widgets.md#a-widget-of-your-own)
* **[Panels](docs/app.md#whats-in-the-window)** in rows, columns and grids, and the user can pull at the edge between two of them
* **[The window](docs/window.md)**: no frame of the system's, but resized, snapped and maximized like any other, see-through with the desktop blurred behind it on Windows and KDE Plasma, and as many of them as an app wants
* **[In a browser](docs/web.md)**: the same app as a web page, on a phone too
* **[What else the system has](docs/system.md)**: its window to pick files, dropping and pasting them, notifications, an icon next to the clock, keys that work while another program is in front
* **[Settings](docs/app.md#settings)** in one line each, and an app that's [started again](docs/app.md#one-at-a-time) brings its window to the front
* **[Text](docs/text.md)**: accents, Greek, Cyrillic, symbols and emoji, and with a build setting Chinese, Japanese, Korean, Arabic, Hebrew, Hindi and more. The whole UI goes [from right to left](docs/text.md#from-right-to-left) with one line
* **[Pictures](docs/pictures.md)**: read in the background and only as large as they show, a folder full of photos too
* **[Markdown, code and a chat](docs/chat.md)**: also while a text is still being written, 69 languages, what changed between two files, and a message box with commands
* **[Accessibility](docs/accessibility.md)**: everything can be used with the keyboard alone, screen readers read and use it on Windows, on Linux and in a browser, and it follows the system's reduced motion and high contrast
* **[Tools and tests](docs/tools.md)**: what a frame costs and what keeps the window awake, and tests that use an app like a person would, in milliseconds
* **[Examples](examples/)**: sixteen small apps to start from

## Building
**Windows:** open `miraUI.sln` in Visual Studio and build, or use CMake.

**Linux:** a compiler, CMake, the X11 development packages and a Vulkan driver, on Debian/Ubuntu
```
sudo apt install build-essential cmake libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev glslang-tools mesa-vulkan-drivers
```
**CMake:**
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Then `build/mira_ui` is the demo. With emscripten the same makes [web pages](docs/web.md). [Building](docs/building.md) has the settings, where things are in the code, and what to know when an app goes to other people.

## Credits
This began as [mistline/celosUI](https://github.com/mistline/celosUI), made by mistline and Celos. It has changed a lot since and goes its own way now, but it started with their work.

## Known issues
* Rounding a window that uses the Windows blur gives weird looking edges, use the shader background for rounded windows (see [The window's background](docs/look.md#the-windows-background))
* On X11 without a compositor the window isn't see-through, the parts that should be (like rounded corners) are black
