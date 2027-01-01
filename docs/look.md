# Your own look
A theme is one struct: a palette, and what each widget makes of it (`style::t_look` in `ui/style/tokens.h` lists all of it). Copy one, change it and set it, everything eases over:
```cpp
style::themes::t_theme mine = style::themes::dark;
mine.background = t_color(24, 18, 12);
mine.button.fill.hovered = style::tones::accent;
mine.slider.track_height = 8.f; // sizes are in pixels at scale 1
style::themes::set(mine);
```
Colors are tones, made of the theme's own so they follow them: `t_tone(tones::text).alpha(0.25f)`, `t_tone(tones::idle).mix(tones::accent, 0.2f)`, `t_tone(tones::accent).brightness(0.5f)`, or any `t_color`. What reacts to the mouse has an `idle`, a `hovered` and a `held` one.

The sizes all widgets share, the fonts and the icons are part of it too:
```cpp
mine.accent = t_color(255, 176, 64);        // without one it's the color the user picked
mine.sizes.rounding = 8.f;
mine.sizes.gap = 12.f;                      // t_sizes in ui/style/style.h has all of them
mine.fonts.text = { "mono", 15.f };         // a name from resources::fonts, and a size if it isn't the font's own
mine.icons.check = "\u2713";                // a character in place of the shape, mine.fonts.icons is the font it's from
```
A size a theme leaves at its default isn't touched, so what an app sets in `style::general`, `style::frame` and the others itself stays.

How strong the effects are is up to the theme as well, on top of what each widget has:
```cpp
mine.effects.glow = 0.5f;                   // half as strong
mine.effects.glass = 0.f;                   // none: popups, panels and the window hide what's behind them
mine.popup.border = t_color(90, 90, 90);    // a line around the popups, groupboxes can have one too
```
There's `glow`, `glass`, `gradient`, `grain` and `background`, the one that moves. One at 0 isn't drawn at all. `themes::graphite` has none of them: a frame of it is 6 draws instead of 35 draws and shader switches, takes a quarter of the time with a software driver, and the window rests while nothing changes, also when it's in front.

## For one widget or a part of the window
`style::scoped` changes any value up to the end of the scope:
```cpp
{
    style::scoped red(style::themes::active.button.fill.idle, t_color(150, 40, 30));
    widgets::button("Delete");
}
widgets::disabled off(!connected); // and these can't be used, faded, up to the end of theirs
widgets::button("Send");
```

## Drawing a widget yourself
An app can draw a widget itself. The mouse, the keyboard, the value and the layout stay MiraUI's:
```cpp
style::drawing::toggle = [](const widgets::t_item& item) {
    // item.frame is where it goes, item.amount how far it's on, eased, item.hovered and item.held too
    item.drawlist->rect(item.frame.min, item.frame.max, style::t_tone(style::tones::accent).alpha(0.4f + 0.6f * item.amount));
};
```
That goes for buttons, tabs, checkboxes, toggles, sliders and combos, for all of them or in a scope. `examples/custom/` (`build/mira_custom`) does all of this. A widget can also have a [shader](shaders.md), and there can be [new ones](widgets.md#a-widget-of-your-own).

## Themes in files
The same as text, a value a line:
```
# everything that isn't here is the dark theme's. there's light and graphite too
base = dark
accent = #FFB040
text = #FFE8C8
button.fill = accent alpha 0.14
button.fill.hovered = accent alpha 0.3
button.text = accent mix text 0.4
slider.track_height = 8
size.rounding = 8
size.padding = 12 8
font.text = mono 15
icon.check = ✓
# one of the app's shaders behind everything
fill.window = plasma
fill.window.speed = 0.3
```
```cpp
style::themes::watch("amber.theme"); // sets it, and again each time the file is saved while the app runs
```
The names are the ones in C++, with `size.`, `font.` and `icon.` for the shared ones (`font.text`, `font.small`, `font.title`, `font.icons`, and `font.bold`, `font.italic`, `font.bold_italic` and `font.code` for Markdown). A color is `#RRGGBB`, `#RRGGBBAA` or, for the widgets, one of the theme's: `accent`, `accent_end`, `on_accent`, `text`, `idle`, `hovered`, `held`, `active`, `panel`, `frame`, `background` and `window`. They can be put together, `0.8 idle + 0.2 text`, and changed after that with `alpha`, `mix` and `brightness`. Without `.idle`, `.hovered` or `.held` a line sets all three.

**[Shaders](shaders.md)** go on what `style::fills` has: `fill.window`, `fill.panel`, `fill.popup`, `fill.title`, `fill.button`, `fill.tab`, `fill.frame`, `fill.plot` and `fill.accent`. The lines after one set its parameters, those that aren't there keep their defaults. Where a theme says nothing the app's own stay, and `none` takes them off. So with a few shaders in the app, a theme is a text file that can turn its window into something else, without a compiler.

`themes::load()` reads a file into a theme without setting it and `themes::save()` writes one, `read()` and `write()` do that with text. A mistake leaves the theme as it was and says which line it's on, `watch()` prints that. `examples/custom/amber.theme` is one to start from, and so is what the [tools](tools.md#tools) save.

An app that lets its user change more than the accent has `themes::values()`, the names of all of them, and `themes::value(theme, "button.fill")` and `themes::set_value(theme, "button.fill", "accent alpha 0.3")` for one.

## The window's background
`style::window::background` picks between the OS blurring the desktop behind the window (`blur`, Windows and KDE Plasma) and the shader background (`shader`, the default where the OS can't blur). The shader background also makes rounded window corners work (`style::general::rounding_window`). With KWin's blur the blurred area follows the rounding too. The blur effect only sees what the UI itself drew, not the desktop behind the window. How strongly the OS blurs is up to the OS, `style::window::glass_opacity` sets how much the window's background and panels cover it (1 is the theme's own alpha).

## What a user can pick
`style::limits` sets how far the values a user can change may go: how grey and how dark the main color, how little and how much glass blur, how little glass opacity and how much noise. Past those the window stops working: a black or grey accent hides the groupbox titles, checkmarks and logo, bare glass loses the text against a bright desktop (or a dark one with the light theme), and too little blur shows the text behind a popup through its own. `style::keep_in_limits()` (called by `style::apply()` every frame) brings the values back into them whatever set them, and keeps the main color opaque. `widgets::color_edit()` and `color_picker()` take a saturation and value minimum, their square then only spans the colors above them.

`style::presets` has the choices a user picks from first, all inside the limits: `accents` (`widgets::swatches()` shows them as a row of round swatches) and `glass` (blur and opacity together, `presets::set_glass()` sets one and `presets::glass_current()` says which one the window is on, -1 once the sliders moved it off them; the demo shows them with `widgets::segmented()`, a row of choices in one frame). `noise` is how strong the film grain is when it's on, the demo switches it with `widgets::toggle()`.
What the user picks is `style::general::main_color`, what's drawn is `style::general::accent`: the same color, mixed towards white or black where it would blend into the theme's background (`style::limits::accent_contrast_min`, worked out by `style::themes::readable()`), so a yellow turns olive on the light theme and a deep blue lighter on the dark one. The groupbox title text is dark or white, whichever stands out more from the title bar. With the OS blur a theme's `glass_floor` is the least of the desktop its glass covers (`style::window::glass_cover()` goes from it up to 1 as `glass_opacity` does), the light theme's keeps it light over a dark desktop.
