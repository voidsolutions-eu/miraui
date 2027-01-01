# An app
CMake builds MiraUI as a library. With its folder in your project a whole app is a `CMakeLists.txt`
```cmake
cmake_minimum_required(VERSION 3.21)
project(notes VERSION 1.0.0)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>") # the .exe needs nothing else on the computers it runs on

add_subdirectory(miraUI)
miraui_app(notes main.cpp NAME "My notes")
miraui_add_shader(notes shaders/aurora.hlsl) # when it has a shader of its own, see shaders.md
```
and a `main.cpp`:
```cpp
#include <ui/ui.h>
using namespace mira;

static std::string name;

static void draw() { // what's in the window, in every frame
    widgets::text_box("Your name", &name);
    if (widgets::button("Say hello"))
        widgets::toast(("Hello " + name).c_str());
}

int main() {
    return ui::run("My notes", window::page<draw>);
}
```
`ui::run()` opens the window in the middle of the screen and shows it until it's closed. When it can't be opened, because there's no driver for the graphics card for example, a message says so.

`cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` and then `cmake --build build --config Release` build it. Without the `Release` nothing is optimized. `Debug` is for working on it: that one says when two widgets share an id, and draws with a shader as soon as it's saved.

CMake can also download MiraUI, in place of `add_subdirectory()`:
```cmake
include(FetchContent)
FetchContent_Declare(miraui GIT_REPOSITORY https://github.com/voidsolutions-eu/miraui GIT_TAG master GIT_SHALLOW ON)
FetchContent_MakeAvailable(miraui)
```
Its examples are left out in both cases, `-DMIRAUI_BUILD_EXAMPLES=ON` has them built too.

## What's in the window
`window::page<draw>` puts what `draw()` adds on one panel that fills the window, and scrolls when there's more than fits. For more than one panel a function draws the whole window: `window::begin()` has its background and its titlebar, [rows and columns](widgets.md#rows-columns-and-grids) say where the panels go, and a groupbox fills its cell.
```cpp
static float side = 220.f;

static void files() {
    render::groupbox::begin("Files", "Everything in the folder");
    for (const std::string& file : folder)
        widgets::text(file.c_str());
    render::groupbox::end();
}

static void draw() {
    window::begin();
    layout::row({ layout::resizable(&side), layout::grow() }, files, [] { // the user can pull at the edge between the two
        layout::column({ layout::grow(), layout::fixed(140.f) }, editor, output); // two more like files()
    });
    window::end();
}

int main() {
    return ui::run("Notes", draw);
}
```
Without a layout around them groupboxes share the window, two under each other, or four with `render::groupbox::four` as the third argument.

What's on a page of its own goes behind a tab, `widgets::underline_tabs()` is a row of them and `render::tabs()` has them one under the other for a sidebar. The parts of a window are functions too (`ui/render/render.h`), for one that's put together in another way. All of the small [examples](../examples/) start with one of these two.

## Its icon, name and version
`miraui_app()` is an `add_executable()` that also knows what the system shows of an app. All of it can be left out:
```cmake
miraui_app(notes main.cpp notes.cpp
    NAME "My notes"
    ID com.example.notes              # what tells it from other apps, it stays the same in all versions
    ICON icon.png                     # 512 x 512, the smaller sizes are made out of it
    ABOUT "Notes that are there at once"
    PUBLISHER "Ada"
    OPENS text/plain text/markdown    # on linux it's offered for these files, see "One at a time" for how it gets them
    SCHEMES notes                     # and for addresses, notes://all
    CATEGORIES Office                 # where it is in the menus there
    TEST test.cpp)                    # notes_test, the same app with this in place of main.cpp. for ctest, after enable_testing()
```
On Windows the icon, the name and the version are in the `.exe`. Only debug builds open a console, text is UTF-8 also in `main()`'s arguments and for Windows' own functions, and Windows leaves the scaling to MiraUI. On Linux `cmake --install build` puts the app and its icons in place and into the menus, for everyone in `/usr/local`, or with `--prefix ~/.local` for one user. A package made with CPack has the same in it. `platform::app_name`, `app_id` and `app_version` are what's written here.

## Settings
A line for each, and it's there again the next time the app starts:
```cpp
static float volume = 0.5f; // until the user sets it
static std::vector<std::string> recent;

// in main(), before ui::run()
variables::keep("volume", &volume);
variables::keep("recent files", &recent);
variables::keep("accent", &style::general::main_color);
windows::keep_places(); // where the windows are
```
There's nothing to do when one of them changes. They're compared after every frame, 300 in about a microsecond, and about a second after the last change another thread writes the file, all of it or nothing. What's like it was at first isn't in there, so the next version of the app can start with something else. `variables::reset("volume")` makes it that again, or all of them without a name.

Bools, numbers, enums, texts, `t_vec2`, colors and lists of them are written as they are. Something of your own needs a `==` and two functions:
```cpp
variables::keep("curve", &curve, write_curve, read_curve); // std::string (const t_curve&), bool (std::string_view, t_curve*)
```
`variables::keep_config()` keeps everything in `variables::config`. The file is text, a line like `volume = 0.3` for each, in `~/.config/<app_id>/settings.txt` on Linux and `%APPDATA%\<app_id>\settings.txt` on Windows. What's written there by hand stays, and so does what only another version of the app knows. Anyone who sees the file can read it, so nothing secret belongs in there.

With `windows::keep_places()` [the windows](window.md) are where they were and as large, maximized if they were, the ones of `windows::open()` too. One that was on a screen that's gone opens on another one.

`platform::own_folder(platform::for_files)` is where an app's own files go on each system, and there's one for what it can make again, `platform::for_cache`. `platform::portable_folder = "data"` has all of it next to the program, for an app that's carried around. In a test nothing is written: `app.settings()` is what would be in the file, and `app.settings("volume = 0.3")` what's in it when the app starts.

## One at a time
When the user starts the app while it runs already, or opens a file with it, the window that's there comes to the front and gets the file:
```cpp
if (platform::runs_already()) // first of all in main(), once it's clear which app it is: miraui_app() knows, or platform::app_id = "com.example.mira"
    return 0;
```
```cpp
for (const std::string& path : platform::started_with()) open(path); // in every frame
```
`started_with()` has what the first one was started with too, so this is the only place for it. Files come by their whole path, whatever folder it was started in, and everything else the way it was given, UTF-8 on Windows too. That's also how a link gets to an app: when `mira://invite/42` is the app's, a click on it in a browser or a mail starts the app with it. The installer tells the system so: on Linux `SCHEMES mira` in `miraui_app()` does it, on Windows it's under `HKEY_CURRENT_USER\Software\Classes\mira`.

A window that's hidden is shown, and one that's minimized comes back. `platform::started_again()` is for an app that wants to open another window then. Each user has their own, and one that hangs doesn't keep them from starting another. In a test, `app.start_again({ path })` is the user.

## Frames
An app builds its whole UI for every frame, and MiraUI finds out what's different from the last one: only those parts of the window are drawn, and nothing at all when it's the same. There's nothing to tell it. Only what an app draws with a callback of its own in the draw list can be anywhere, so a frame with one is drawn as a whole.

Once nothing moves, `platform::poll()` waits for an event before the next one, at most `ui::idle_interval` seconds (0.1), after which the UI is built once to see if the app has something new to show. `ui::wake()` ends the wait right away, from any thread. The animated background and the sliding titles move 15 times a second, and pause while the window isn't focused.

The window opens with its first frame in it. What it shows is ready by then: shaders and images are made on other threads while the app starts, and a frame only waits for the ones it shows. So however many an app has, it doesn't start later.

Input is read right after the last frame showed, so a click or key is on screen with the next one. `platform::low_latency = false` before `ui::run()` lets up to three frames wait in line instead, for a graphics card that can't keep up with the display.

## Other threads
What another thread has for the UI goes there with `ui::call()`. The function runs between two frames, so nothing needs a lock:
```cpp
std::thread([] {
    const std::string answer = ask_server();            // takes a while
    ui::call([answer] { messages.push_back(answer); }); // the window shows it right away
}).detach();
```

## A loop of its own
An app can also do by itself what `ui::run()` does:
```cpp
if (!platform::create("My notes", platform::in_the_middle, ui::size))
    return 1;
initialize::fonts(); // the default ones, or add your own, see text.md
while (platform::poll())
    ui::render(draw);
platform::destroy();
initialize::destroy();
```
In a project that has its executable already, `target_link_libraries(app PRIVATE miraui::miraui)` is all it takes.

## More than one UI
The globals belong to one UI. For another that shares nothing with it but the window, fonts, images and shaders, a test that shouldn't affect the next one for example, keep a `ui::t_state`:
```cpp
ui::t_state other;
{
    ui::within in(other); // scale, theme, input, variables::config, open popups and what's typed are this one's now
    ui::begin();
    ...
    ui::end();
} // and the first one's again
```
Do it between frames. A new one starts with the dark theme, at the scale of the one before. All of them draw into the same window.

Something your own widgets remember in a `static` can go along, for each UI and each of an app's windows: `static const ui::t_kept kept(first, second);` after them, or `kept(ui::of_app, first, second)` for what the app's windows share (`of_look` for what belongs to the theme).
