# The window
It has no frame of the system's. The titlebar is CelosUI's own, and what's behind the window shows through it, blurred by Windows or KDE Plasma, or there's a [background](look.md#the-windows-background) of shaders where the system can't do that. The window, the fonts and all sizes are as large as the display needs them (`style::scale`).

Set what you want of these before `ui::run()` opens it:
```cpp
platform::resizable = true;                 // by its edges, and a double click on the titlebar maximizes it
style::titlebar::buttons = true;            // minimize, maximize and close
platform::min_size = { 600.f, 420.f };      // the user can't make it smaller
ui::size = { 900.f, 600.f };                // how large it is, on a screen without scaling
windows::keep_places();                     // or as large as the user left it, and there, see "Settings" in app.md
```
It stays above other windows, `platform::topmost = false` turns that off. What isn't said with `celosui_app()` can be set here too, `platform::app_name` (the window's title without it), `app_id` and the icon. That one shows in the taskbar and when switching between windows, in notifications and next to the clock. `platform::set_icon({ logo_png, sizeof(logo_png) })` makes it another one at any time, a PNG that's [compiled in](pictures.md#images-in-the-executable).

## Its size and place
`ui::size` is the window's size, use it to lay out the window and it follows when the user resizes it. Setting it resizes the window. `platform::maximize()`, `fullscreen()`, `minimize()` and `restore()` do what they say, `window_state()` tells which it is, and `close()` ends the loop. Pulling a maximized window down brings its own size back under the mouse. Dropped at the edge of the screen a resizable window fills that half, in a corner a quarter and at the top all of it. A preview shows where before it's let go, `snap` in the theme is how that looks. `platform::snapping = false` turns both off. On Linux most desktops move the window themselves once the user pulls it, GNOME, KDE and Xfce for example, so it snaps there like every other window. Win+arrow works on Windows too, and on Windows 11 the maximize button has the system's layouts (for a button of your own, say where it is in `platform::maximize_button` every frame). Moved to a monitor with another DPI, the window and everything in it is scaled for that one (on Linux X11 has one scale for all of them).

## Closing and hiding it
An app that would lose something says so in every frame. Its window stays open then, and it hears that the user wants to close it:
```cpp
if (platform::stay_open(note.changed()))
    dialog::open("Close without saving?");
if (dialog::confirm("Close without saving?", "What you wrote is lost then.", "Close"))
    platform::close();
```
However they do that: with the titlebar's button, in the taskbar, with alt+F4 or by shutting down Windows. Each window of an app has its own answer.

`platform::hide()` takes the window off the screen and out of the taskbar, `show()` brings it back in front of the others, where it was. The app goes on meanwhile. Its UI is still built ten times a second, for whatever it does and for its icon next to the clock, but nothing is drawn. `platform::attention()` has its button in the taskbar stand out until the user looks at it, for something less than a notification.

## More windows
Another one is a call, `platform::poll()` shows it from then on. What draws it is a function like the one `ui::run()` gets:
```cpp
static void settings() {
    widgets::toggle("Sound", &sound);
    if (widgets::button("Done")) platform::close(); // this window
}

if (widgets::button("Settings")) windows::open("Settings", { 480.f, 360.f }, window::page<settings>);
```
In there everything about a window is about this one: `ui::size`, the mouse and the keyboard, popups, `platform::maximize()`, and `platform::close()` closes it. The theme, the sizes in `style` and `variables::config` are the app's, for all of its windows, and each has the scale of the monitor it's on. With `{ .own_look = true }` a window has its own theme and sizes, for a preview of another theme for example. It stays above the first window and is minimized along with it, with `{ .apart = true }` it has its own place in the taskbar instead, and `{ .resizable = true }` lets the user pull its edges. Opening one that's there brings it to the front, one that was closed comes back where it was. All of them close with the first one.

Windows go by their title. What follows a `##` in it isn't shown, so a function can draw any number of them:
```cpp
windows::open("Note##" + std::to_string(note->number), { 420.f, 340.f }, [note] {
    variables::title.name = note->title; // another title later on, in the taskbar too
    draw(*note);
});
```
A click or key in one of them shows in all, and a window is only drawn when it looks different than before. One that moves takes nothing from the others: next to five windows at rest it draws as many frames as alone. `examples/windows/` (`build/celos_windows`) has notes that open in a window each, an icon next to the clock and keys for a new one from anywhere.

## Windows' own messages
On Windows `platform::on_message` gets every message of the app's windows before CelosUI does, for whatever isn't here, and `platform::native_window()` is the `HWND` of the one it's for:
```cpp
platform::on_message = [](unsigned int message, uintptr_t w_param, intptr_t l_param, intptr_t& result) {
    return message == WM_DISPLAYCHANGE && look_again(); // true when it's handled
};
```
