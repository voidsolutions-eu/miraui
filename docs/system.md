# What else the system has
Files, notifications, an icon next to the clock and keys from anywhere, the way every other program there has them.

## Picking files
A file to open or a place to save to is picked in the system's own window, the one that looks and works like in every other program there. The app goes on meanwhile, and what was picked is there once it was:
```cpp
if (widgets::button("Open..."))
    dialog::open_file("pictures", { .kinds = { { "Pictures", "png jpg jpeg" }, { "Everything", "" } }, .several = true });
for (const std::string& path : dialog::picked("pictures"))
    show(path);

if (widgets::button("Save as..."))
    dialog::save_file("drawing", { .kinds = { { "Drawings", "draw" } }, .name = "flower" });
for (const std::string& path : dialog::picked("drawing"))
    write(path); // flower.draw, the ending is added when the user left it out
```
It goes by a name of yours, so it can be opened from anywhere, also from inside a menu, and each name starts in the folder where it was the last time. `dialog::open_folder()` picks a folder. Paths are UTF-8 like all text, on Windows too: `path_of(path)` in `ui/system/paths.h` is what C++ opens, `utf8_of()` goes the other way, and `read_file(path, &text)` reads all of one. `platform::show_in_folder(path)` shows one in the file manager, for what was just saved, and `platform::open_path(path)` opens it with the program the user has for it. On Linux it's the desktop's portal that shows the window, over D-Bus. That's the one that's there for sandboxed programs as well, and GTK or Qt aren't needed for it.

Where there's no portal, as with many small window managers, or when it doesn't answer, CelosUI's own window comes up in place of it, and the app doesn't notice the difference:

![celosui's own window to pick files in](../assets/preview_files.png)

It has the look of the app (`files` in the theme), the folders and drives that the desktop knows, and it reads folders in the background. Typing finds something in the folder or goes to a path, the arrows and enter pick and open, backspace goes up and Ctrl+H shows hidden files. `dialog::own_file_window = true` always takes it, on Windows too, and `dialog::words` has its words for another language. In a test there's no window, `app.pick("pictures", { path })` is the user.

## Files from other programs
A line after any widget, and it takes files: those that are dropped on it, and those that are pasted while the keyboard is on it.
```cpp
widgets::text_area("##message", &message);
for (const widgets::t_file& file : widgets::takes_files())
    attach(file);

if (widgets::button("Choose a picture..."))
    dialog::open_file("picture");
widgets::takes_files({ .endings = resources::pictures::endings, .text = "Only pictures" });
```
While something is dragged over the window, whatever would take it has an outline, and what's under the mouse says so (`drop` in the theme). Everything else tells the other program no. `.anywhere = true` is for the whole window, smaller places in it still go first, and `.folders = true` takes those as well.

A file has a `path`, or its `contents` when it isn't on the computer yet. That's a picture dragged off a website, which arrives as the file it is there with its own name, one that was copied or a screenshot, which are PNGs, and what came with a mail. They're read in the background and come when they're there, so the window doesn't wait for the other program, and one that hangs can't take the app with it. Text goes into the text box like before.

What came can show where it goes along, in a message or a mail:
```cpp
widgets::attachments("Files", &files);        // each has a button that takes it away
widgets::attachments("Files", message.files); // or not, and the index of the one that was clicked comes back
```
![a message with pictures, and the next one with a picture and two files](../assets/preview_attachments.png)

Pictures are small ones, others have their name and kind, and they go into as many lines as it takes. Delete takes the one away that the keyboard is on. A list that knows more puts each `widgets::attachment()` into a `layout::flow()` itself: with `.sent = 0.4f` there's a line that says how much of it was sent, `.failed` makes it red, and `.about` is what's under its name. The look is `attachment` in the theme.

A test is the other program: `app.drop("Message", { { path } })`, `app.paste({ .contents = png })`. An app that doesn't use any of it doesn't have it in its executable.

## Notifications
For what the user should know while they look at something else. The system shows them, its way and only when the user wants that:
```cpp
platform::notify("build", { .title = "The build failed", .text = "3 tests are red", .buttons = { "Show them", "Try again" } });

switch (platform::answered("build")) { // in every frame, it says so once
    case 0: show_tests(); break;
    case 1: build(); break;
}
```
It goes by a name of yours. Another one by that name takes its place, and `platform::take_back("build")` takes it away when it isn't true anymore. A click on the rest of it is `platform::the_notice` and brings the app's window to the front. One on a button leaves the window where it is, `platform::focus()` is for those that need it. `.picture` is a file to show next to the text, one that's `.urgent` stays until the user did something about it, and a `.silent` one makes no sound. They can be sent from any thread, also right before the app ends.

On Linux it goes over D-Bus to whatever shows them on that desktop. Where there's nothing, as with some small window managers, a toast in the window says it instead, without the buttons. On Windows it goes to the notification center. That knows apps by their `app_id`, so its name and icon are written down under `HKEY_CURRENT_USER\Software\Classes\AppUserModelId` and in `%LOCALAPPDATA%\<app_id>\icon.png`, for an uninstaller to take away.

In a test, `app.notice("build")` is what was sent, and `app.click_notice("build", 1)` is the user.

## An icon next to the clock
It's there for as long as it's asked for in every frame, and its menu is written like any other:
```cpp
const bool clicked = platform::tray({ .tip = "42 messages", .keeps_running = true }, [&] {
    if (menu::item("Show")) platform::show();
    if (menu::item("Pause", nullptr, paused)) paused = !paused;
    menu::separator();
    if (menu::item("Quit")) platform::close();
});
if (clicked) platform::show();
```
The system draws the menu, so it looks like those of the other icons there, and gets to know only what changed. The bars of small Linux window managers, i3's, polybar or tint2, only have a place for the icon. There the menu and the tip are drawn by CelosUI, in the look of the app. It's the app's icon, or one of your own with `.icon`: a `platform::t_icon` that stays where it is, another one shows as soon as it's given. `.keeps_running` makes the user closing the window only hide it. The app then ends with `platform::close()` in the menu, or when Windows shuts down.

Some desktops open the menu with the left mouse button too, so what a click does should be in it. And some have no place for icons, GNOME without an extension for example: `platform::has_tray()` says whether it shows, and closing the window closes it as usual there. In a test, `app.tray()` has the icon and what's in the menu, and `app.click_tray()`, `app.pick_in_tray("Quit")` and `app.close()` are the user.

## Keys that work anywhere
Also while another program is in front, or the window is hidden:
```cpp
if (platform::hotkey("Ctrl+Alt+N", "New note")) new_note();
```
They're the app's for as long as they're asked for in every frame, and no other program hears of them. What a window does about them may bring it to the front, with `platform::show()` or by opening another one. `platform::hotkey(keys).works` is false when another program has them already, so let the user pick others:
```cpp
if (widgets::shortcut("New note, from anywhere", &keys)) save_settings(); // a std::string, "Ctrl+Alt+N"
```
A click there, and the next keys that are pressed are the ones. Backspace is for none, escape leaves them as they were. With `{ .plain = true }` it also takes a letter on its own, for the app's own `input::shortcut(keys)`.

In a Wayland session the desktop gives such keys away: KDE Plasma 6, GNOME since version 48 and Hyprland do, and may ask the user first. An app is known there by its `app_id`, which is what its `.desktop` file is called. Elsewhere they only work while a window that uses X11 is in front, like the app's own, and `.works` is false. In a test, `app.hotkey("Ctrl+Alt+N")` is the user.

`inputsystem::key::held(keys::shift)` only says whether a key is down right now, also while the window isn't focused.
