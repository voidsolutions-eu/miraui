# Building
**Windows (Visual Studio):** open `miraUI.sln` and build. This uses Win32 + DirectX 11. Shaders of your own also need "C++ CMake tools for Windows", which Visual Studio installs along with C++ unless it's unticked.

**CMake (Windows and Linux):**
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
CMake picks the backend with `MIRAUI_PLATFORM`:
* `win32`: Win32 + DirectX 11, the default on Windows. The OS blurs the desktop behind the window here and with `glfw` on KDE Plasma, everywhere else the shader background is used.
* `glfw`: GLFW + Vulkan, the default on Linux. It also builds on Windows, without what only `win32` has there: the system's file window and notifications, the icon next to the clock, screen readers and the keys for snapping. GLFW, the Vulkan headers and [volk](https://github.com/zeux/volk) are downloaded while configuring, so Vulkan only has to be installed as a driver.
* `web`: a page in a browser + WebGL 2, the default with emscripten's `emcmake`. See [In a browser](web.md).

On Linux you need a compiler, CMake, the X11 development packages and a Vulkan driver. On Debian/Ubuntu:
```
sudo apt install build-essential cmake libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev glslang-tools mesa-vulkan-drivers
```
The window runs through X11 (XWayland on Wayland desktops), because Wayland doesn't let windows move themselves or stay on top. `-DMIRAUI_WAYLAND=ON` additionally builds GLFW's native Wayland support, which also needs `libwayland-dev libxkbcommon-dev wayland-protocols`.

GLFW is patched after it's downloaded (`external/glfw_patch/patch.cmake`) so its Vulkan windows on X11 get a visual with an alpha channel, which lets a compositor show the desktop through the window. When KWin (KDE Plasma) can blur, it's asked to blur behind the window through its `_KDE_NET_WM_BLUR_BEHIND_REGION` hint, on Plasma's X11 session and through XWayland on its Wayland session. Other compositors have no way for a window to ask for it (picom and Hyprland blur translucent windows from their own config), so they get the shader background.

[FreeType](https://freetype.org) rasterizes the fonts. It's downloaded while building (CMake) or before the first build (Visual Studio, into `.deps/`), its hash is checked, and only the modules for TrueType and OpenType fonts are compiled.

Shaders (`ui/shaders/*.hlsl`) are compiled at build time and embedded as well. At runtime nothing is compiled, except in an app that wants to [do that](shaders.md#written-in-the-app). Visual Studio and the Windows CMake build use `fxc` from the Windows SDK, the Linux build uses `glslangValidator` from `glslang-tools` (the GLFW build on Windows takes it from the Vulkan SDK). glslang 16 is the last version that reads HLSL: on a system with a newer one, or with none, 16 is downloaded and built while configuring, once, which takes about a minute. `-DMIRAUI_GLSLANG=none` does so in any case, a path in place of `none` is the one to use.

## Where things are
* `ui/ui.h`: the public namespaces (`platform`, `effects`, `resources`, `animations`, `variables`, ...)
* `ui/types.h`: positions, colors, rectangles and ids (`t_vec2`, `t_color`, `t_rect`, `t_id`)
* `ui/basics.h`: the small functions for them (`lerp()`, `clamp()`, `rgba()`, `hash()`) and for characters
* `ui/sorting.h`: putting many texts or numbers in order the way people do, and finding some of them
* `ui/render/draw_list.h`: what everything is drawn into (`t_drawlist`): `fill_rect()`, `line()`, `circle()`, `text()`, `image()`, paths and triangles of your own
* `ui/resources/typeface.h`: a font at a size (`t_typeface`), and measuring and wrapping text with it
* `ui/old_names.h`: ImGui's names for all of these (`ImVec2`, `ImColor`, `ImLerp()`), for code that was written with them
* `ui/render/`: the window parts (titlebar, tabs, groupboxes, panels, text)
* `ui/core/`: what the widgets are built on (`core.h`): ids, the mouse over items, layout, and the window, scroll areas and popups. `changes.cpp` finds what's different from the last frame, `drawing.cpp` works out what the renderers draw and copy for it
* `ui/accessibility/`: what screen readers are told, reduced motion and high contrast
* `ui/layout/`: rows, columns, grids, measuring, and what glides to another place
* `ui/markdown/`: reading Markdown and where all of it goes, `ui/widgets/markdown.cpp` draws it
* `ui/code/`: what the words in code are, the languages, what changed between two texts and reading patches. `ui/widgets/diff.cpp` shows all of that
* `ui/widgets/`: our widgets (`mira::widgets`, `widgets.h`)
* `ui/style/`: style values, themes, accents and animations
* `ui/tools/`: the window `tools::open()` opens
* `ui/win32/`, `ui/glfw/` and `ui/web/`: the platform layers (window, device, textures, effects)
* `ui/shaders/`: the effect shaders
* `ui/resources/`: fonts compiled into the binary, drawing their characters, loading images and pictures
* `ui/system/`: picking files, those that are dropped and pasted, the app's name and icon, notifications and the icon next to the clock
* `cmake/`: `miraui_app()`, `miraui_add_shader()`, `miraui_add_shader_compiler()` and `miraui_embed_font()`
* `examples/`: [small apps](../examples/) to start from
* `tests/` and `benchmark/`
* `external/`: stb_image, the FreeType config, what's changed in GLFW

## What gets compiled in
Their licenses, for software that has MiraUI in it:
* FreeType: the FreeType License, which asks for a credit in the documentation of software that ships it, e.g. "Portions of this software are copyright (c) 2026 The FreeType Project (https://freetype.org). All rights reserved."
* HarfBuzz (MIT style) and SheenBidi (Apache 2.0), only with `MIRAUI_SCRIPTS`: their license texts have to be shipped with the software
* The lists of Thai, Lao, Khmer and Burmese words, only with these in `MIRAUI_SCRIPTS`: the Unicode License and two more like BSD's, `assets/scripts/words-license.txt` has to be shipped with the software
* Poppins, JetBrains Mono and Noto (the fonts in `assets/`, and what `MIRAUI_CJK` downloads): SIL Open Font License 1.1, its text (`assets/OFL.txt`) has to be shipped with the software
* Twemoji, only with `MIRAUI_COLOR_EMOJI`: CC-BY 4.0, software with it has to credit it
* stb_image: public domain or MIT
* glslang (3-clause BSD and others) and in a browser SPIRV-Cross (Apache 2.0), only on Linux and the web with `miraui_add_shader_compiler()`: their license texts have to be shipped with the software

## On other people's computers
On Windows, release builds don't load DLLs from next to the executable, so a DLL someone places there (e.g. in Downloads) can't run inside it. `ui::run()` and `miraui_app()` see to that, `OWN_DLLS` is for an app that comes with some. Software that uses neither should do the same:
* call `SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32)` first thing in `main`
* link the C runtime statically (`/MT`) and pass `/DEPENDENTLOADFLAG:0x800` to the linker, see `miraUI.vcxproj`

Release builds also turn on Control Flow Guard (`/guard:cf`) and CET shadow stack support (`/CETCOMPAT`). On Linux the CMake build asks for the usual hardening (stack protector, fortify, full RELRO, non-executable stack, PIE) instead of relying on the compiler defaults.

## What's left to do
To find todos in the code, search all files for "CTODO". This keeps them apart from the todos of the libraries it uses.
