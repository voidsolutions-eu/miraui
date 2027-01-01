# In a browser
The same app is also a web page. What's in `main.cpp` stays as it is, [emscripten](https://emscripten.org) builds it for WebAssembly and WebGL 2, and `miraui_app()` makes the page around it. People try it by opening a link, on a phone too. It was tried in Chromium, Firefox and WebKit, which is Safari's engine.

## Building it
Next to emscripten it needs two programs for the shaders, on Debian/Ubuntu they're in `glslang-tools` and `spirv-cross`:
```
git clone https://github.com/emscripten-core/emsdk
emsdk/emsdk install latest && emsdk/emsdk activate latest
source emsdk/emsdk_env.sh

emcmake cmake -S . -B build/web -DCMAKE_BUILD_TYPE=Release
cmake --build build/web
```
A browser only loads it from a server, `python3 -m http.server -d build/web` is one. The demo is at http://localhost:8000/mira_ui.html then.

To put an app online, CMake makes the folder that goes there, with an `index.html`:
```
cmake --install build/web --component hello --prefix site
```
That's about 1.5 MB to load, once the server has compressed it, and half of it are the fonts. With `target_link_options(hello PRIVATE -sSINGLE_FILE)` all of it is in the page's script. It's larger, but opens from a folder on the computer or out of a mail as well. `--component examples` is a folder with the demo, all of the [examples](../examples/README.md) and a page to pick one from. [A workflow](../.github/workflows/examples.yml) puts that one on GitHub Pages, and can do the same for an app of yours.

`miraui_app()`'s `NAME` and `ABOUT` are the title of the page and what search engines show of it, and `LANGUAGE de` says that the app isn't in English. With an `ICON` browsers offer to install it, in a window and with an icon of its own.

## In a page of your own
`miraui_app(hello main.cpp PAGE page.html)` takes your page in place of the one it makes. When that has a canvas for the app, the app fills it and is as large as the page says:
```html
<canvas id="app" style="width: 640px; height: 420px"></canvas>
<script>var Module = { canvas: document.getElementById('app') };</script>
<script async src="hello.js"></script>
```
Without the first two lines the app's window is in front of the page, like one on a screen: it can be moved, pulled at its edges, snapped and maximized, and when the page has a background picture that's blurred behind it. Everything else in the page can still be used.

`Module.arguments` is what `main()` gets, and `platform::started_with()`. `Module.postRun` is called with the first frame, `Module.onAbort` when something went wrong.

## What a page can't do
Nearly everything is there: more windows, text in any language with input methods, the clipboard, shaders, files. Some of it is different:
* **`ui::run()` doesn't return**, the browser calls for each frame. An app with a [loop of its own](app.md#a-loop-of-its-own) has to use it here, what's after it isn't done
* **Files** of the user's only come from `dialog::open_file()`, by dropping or by pasting them, and are copies in the page's memory. `dialog::save_file()` gives a path like everywhere, and what the app writes there goes to the user: into the file they picked in Chrome and Edge, as a download elsewhere
* **Files of the app's own** are in `emcc`'s `--embed-file` or `--preload-file`, `target_link_options(hello PRIVATE --preload-file=${CMAKE_CURRENT_SOURCE_DIR}/levels@levels)`. What it writes is gone with the page, but [settings](app.md#settings) and where the windows were are kept by the browser
* **No threads and no exceptions**, `std::thread` and `throw` end the app. Pictures are read between two frames instead
* **Nothing around the window**: a notification is a toast in the app, `platform::tray()` and keys from anywhere say that they don't work, and there's nowhere to minimize to. `platform::stay_open()` has the browser ask before the page is closed
* **Keys of the browser**, like ctrl+T, F5 and F12, are still its own. The [tools](tools.md) are open after `tools::open()`
* **Debug builds** don't reload shaders there, and the tools can't say where in the code a widget is made
* **Fonts** of the computer can't be read. For more than what's compiled in there are `MIRAUI_SCRIPTS`, `MIRAUI_CJK` and `MIRAUI_COLOR_EMOJI`, see [Text](text.md)
* **Screen readers** read and use the app [like everywhere](accessibility.md). A page can't find out whether there's one, so the browser always has an element that nobody sees for each widget. Keeping them right takes half a millisecond for 1000 widgets, a few times a second

`platform::window_state()` is `window_in_page` while it's a part of a page. The titlebar has no buttons then, because the browser's window has them, and `platform::fullscreen()` still makes it as large as the screen.

## On a phone
A finger presses, scrolls, and drags what it rested on. Resting without moving is the right button, two zoom in, and the phone's keyboard comes up for text boxes. Where the page is smaller than `platform::min_size` everything is drawn smaller, so that all of the app is there. One that's made for phones has a `min_size` they fit, and looks at `ui::size` in its layout.

## Testing it
`ctest --test-dir build/web` runs the same tests as everywhere, in a browser that nobody sees. It needs Chrome, Chromium or Edge, and `MIRAUI_BROWSER` is the path of one that isn't found. The test that an app gets from `miraui_app()` runs there too.

The code for it is in `ui/web/`: `page.js` is what's done in the page, and everything else is C++ like for the other systems.
