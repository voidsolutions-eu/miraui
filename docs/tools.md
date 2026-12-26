# Tools and tests

## Tools
F12 in a debug build opens a window that looks into the app's while it runs, `tools::open()` does it in any build:
* **Widgets**: what each thing in the window is. "Point at it", or shift + F12 in the app, and a click there picks one without using it, and so does the list of everything in the window. It says what it's called, what it's in, how large it is and which state it's in, the line of your code that makes it, and every value of the theme it's drawn with right now, to change right there. That works for what an app draws itself, too. It also says when a screen reader couldn't tell what something is, and when two things share a label. A click on the line of code copies it, or opens it when `CELOSUI_EDITOR` is set, to `code -g {file}:{line}` for example.
* **Look**: every color, size, font and speed there is, found by its name and changed while the app runs. Colors are picked, the theme's own among them, or typed like in a file: `accent alpha 0.3`. Holding a name down makes what uses it blink in the app. What's changed can be put back value by value, it's still there after the app went to another theme and back, and "Save" makes a [theme file](look.md#themes-in-files) of it, or saves right into the one the app watches.
* **Shaders**: the ones in the window with their parameters, and the line of code that gives them those. Other values can be tried out until the app is closed, "Copy as code" is what to write when they're right. Any shader of the app can be put on all buttons, tabs or panels to see how it looks there. That's in the theme then, and in its file once it's saved on the Look page. Holding "Where it is" down shows where it is, and the time can go slower or stand still. What the compiler finds wrong in one that was just saved is on top, with the lines around it. A comment behind a parameter explains it here too, and says how far its slider goes when it has `0 to 2` or `up to 8` in it.
* **Costs**: what the last frames took on the processor and on the graphics card, and which part of the window was drawn again. When an app doesn't rest it says why, by name: "Working, a progress bar", a shader that moves, something the app draws itself. Pointing at a frame in the graph shows what that one took, a click keeps it there. "Copy as text" is for comparing before and after, or for asking somebody.

![the tools with a toggle of the demo picked, and the outline around it in the demo](../assets/preview_tools.png)

An app that doesn't call `tools::open()` doesn't have any of it in its release build. While they're closed nothing is counted.

To find out which values something is drawn with, the tools call the function that draws the window some more times, about a hundred, with other values of the theme in each. Nobody sees these frames, they get no input and nothing of them stays. What shouldn't happen in them, like an app that counts its own frames, can be left out while `core::trial` is true.

## Testing your app
The helpers in `ui/testing/testing.h` use your app's window the way a person would, without opening one. `celosui_app(app main.cpp window.cpp TEST test.cpp)` builds such a test along with the app. Things are found by what's written on them:
```cpp
#include <ui/testing/testing.h>

if (!testing::start())                // draws off-screen
    return 1;
testing::t_app app(window::page<draw>); // what you give ui::run()
app.fill("Name", "Ada");
app.click("Create account");          // broken when it isn't there, is disabled or something is over it
testing::check(app.has("Welcome, Ada"), "a filled in form makes an account");
app.same_as("tests/welcome.png");     // compares it with a picture from before, and saves a different one next to it
return testing::finish();
```
There's also `press("Ctrl+S")`, `type()`, `set()`, `hover()`, `drag()`, `wheel()`, `fingers()`, `value()`, `resize()`, `everything()` and more, and `app.window("Settings").click("Wifi")` does it in another window the app opened. Each `t_app` starts from nothing, `variables::config` included. Time goes on frame by frame and animations are off, so a test takes milliseconds and comes out the same every time. `examples/testing/` is a small app with its test. With a test framework of your own, `testing::on_broken` gets what went wrong instead of it being printed.

Underneath, `ui::fixed_step` makes every frame take the same time, `input::add_*()` feeds in input, `ui::build()` makes a frame without showing it and `platform::capture()` reads back the last one drawn.

## CelosUI's own tests and the benchmark
Both draw off-screen (`platform::create_offscreen()`), so they need a Vulkan or Direct3D 11 driver but no display. A software one will do, like Mesa's.
```
ctest --test-dir build -C Release
build/celosui_benchmark
```
`tests/checks.cpp` feeds input into the UI and checks what it does. `celosui_benchmark` measures frames of a window with most widgets in a few situations: the time for building the UI, handing it to the GPU and drawing it, the draw calls, how many pixels are drawn and copied for the glass, and the memory allocations. Most situations draw all of every frame, the ones that say "in parts" only what changed, like an app does. `ctest` fails when one of those counts goes over `benchmark/limits.txt`. `--start` measures how long an app takes from being started to its first frame, `--window` a real window, `--shaders` what each shader costs the GPU, `--capture dir` saves a picture of each scene to compare before and after a change, `--save benchmark/limits.txt` sets new limits.

`-DCELOSUI_COMPARE=ON` builds `celosui_compare`, which times how long the same windows take to build here and in Dear ImGui, in turns. It downloads Dear ImGui for that.

`-DCELOSUI_WINDOW_TESTS=ON` builds a test that opens a real window and takes the mouse for a few seconds. On Linux another one moves the fingers on a touchpad, of an X server that it starts for that (`xserver-xorg-core` and `xserver-xorg-video-dummy` on Debian/Ubuntu).

## What the graphics APIs say
Debug builds log items that share an id, which get in each other's way (`core::repeated_id()`). They also report graphics API misuse: on Windows the D3D11 debug layer's messages are printed to the console (needs the "Graphics Tools" optional Windows feature), and for Vulkan run with `VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation` (the `vulkan-validationlayers` package on Linux). With `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT` next to it that also finds what the GPU does in the wrong order. The tests fail when there's a message.
