# Fonts and text
Fonts are compiled into the executable, nothing is loaded from disk. `initialize::fonts()` adds the default ones:

| name | font | size |
|---|---|---|
| `default`, `default_smaller` | Poppins | 16, 14 |
| `title` | Poppins Bold | 24 |
| `bold`, `bold_italic` | Poppins Bold | 16 |
| `italic` | Poppins Italic | 16 |
| `mono` | JetBrains Mono | 14 |

`resources::fonts::get(name)` looks one up, `get(name, size)` has the same font in any other size. Sizes are the height of a line in pixels at 96 DPI and follow `style::scale`. A font of your own takes a line of CMake and one of C++:
```cmake
celosui_embed_font(app inter fonts/Inter-Regular.ttf)
```
```cpp
#include <celosui_fonts/inter.h>
using namespace celosia::resources;

fonts::add("heading", { font_data::inter, font_data::inter_size, 20.f });
fonts::add("default", { font_data::inter, font_data::inter_size, 16.f }); // everything in the ui is in Inter now
```
They can be added at any time. A character is drawn the first time it shows. The settings after the size are the hinting, `.bold`, `.italic` and `.pixelated`. An app that adds its own instead of calling `initialize::fonts()` only has those in its executable, the default ones take 1.8 MB.

`fonts::mask(text, font)` has a line of text as pixels, for something of your own that takes its shape. The demo's specks of ink form words with it.

## Other scripts
Characters a font doesn't have come from the fallbacks, `fonts::add_fallback()`, as big as the text around them. The default ones are parts of Noto Sans, Noto Sans Math, Noto Sans Symbols 2 and Noto Emoji (in the text's color). Chinese, Japanese and Korean need 4.5 to 8 MB each, so they're a setting: `-DCELOSUI_CJK="JP;KR"` downloads and compiles in Noto Sans for the ones it lists, `JP`, `KR`, `SC` and `TC` (simplified and traditional Chinese). The first one decides how a character more than one has is written. With Visual Studio, add a font with `fonts::add_fallback()` for them. On Windows, what none of these has comes from the system's own fonts, drawn by Windows (DirectWrite).

Text from right to left and scripts whose letters join or change with the ones around them (Arabic, Hebrew, Hindi, Thai) are a setting too: `-DCELOSUI_SCRIPTS="Arabic;Hebrew;Devanagari"` compiles in [HarfBuzz](https://harfbuzz.github.io) and [SheenBidi](https://github.com/Tehreer/SheenBidi), 700 KB together, and Noto Sans for the scripts it lists, 15 to 190 KB each. The others are Bengali, Gurmukhi, Gujarati, Tamil, Telugu, Kannada, Malayalam, Sinhala, Thai, Lao, Myanmar and Khmer. `System` is without a font, Windows draws those words with its own then. Nothing changes in the code: every text goes by its first letter, wrapped lines and text boxes start at the right when that's where the text does, and the cursor, the mouse and the selection follow it. The whole UI can go [from right to left](#from-right-to-left) too. What's shown is only shaped once, so it costs a frame no more than other text.

## Where lines break
They break where [Unicode](https://www.unicode.org/reports/tr14/) says: after spaces, hyphens and slashes and between Chinese and Japanese characters, but not before a full stop or a closing bracket, and `3.14`, `n/a` and `c++` stay whole. A zero width space (U+200B) in a text is another place for it, a word joiner (U+2060) keeps two characters together. Thai, Lao, Khmer and Burmese don't have spaces between their words, so `Thai`, `Lao`, `Khmer` and `Myanmar` in `CELOSUI_SCRIPTS` compile in a list of these too, 65 to 200 KB each. Next to texts whose words were marked by hand 86 of 100 breaks are right in Thai, 96 in Khmer and 87 in Burmese, with [ICU](https://icu.unicode.org)'s larger lists it's 83, 92 and 82. In a text box Ctrl and the arrow keys and a double click go by these words too.

## Emoji
They're in the text's color, or in their own, with families, flags and skin tones put together:
```cpp
resources::fonts::use_emoji(); // the ones Windows has
```
`-DCELOSUI_COLOR_EMOJI=ON` compiles in [Twemoji](https://github.com/mozilla/twemoji-colr) for every system, 1.4 MB. Its pictures are licensed under CC-BY 4.0, so an app with them has to credit it. `use_emoji(data, size)` takes a font of your own with color layers (COLR version 0). An emoji that's also a text character, like ❤, is in color with a variation selector after it (U+FE0F), which is what emoji keyboards type.

## Drawing text yourself
Text goes through `render::text` (`ui/render/text.cpp`): `size()` measures it with the width rounded up to whole pixels, `draw()` puts it in any draw list in any font, `draw_aligned()` places it in a box and cuts it off where it doesn't fit, and `label_end()` is where a label's shown part ends (what's after "##" only makes its id). `widgets::text()` is a line of text as an item.

## From right to left
For Arabic, Hebrew and other languages that are read from the right, one setting lays out the whole UI from there:
```cpp
ui::right_to_left = true; // at any time, from the next frame on
```
![a window in Hebrew and Arabic](../assets/preview_right_to_left.png)

Nothing else changes in the code. An app draws its UI as if it began at the left, with its positions and `same_line()` as before, and CelosUI mirrors the finished frame. So everything follows: rows and grids, scrollbars, menus, the titlebar and its buttons, the arrow keys, what screen readers are told, and widgets of an app's own. It costs a frame nothing that can be measured. The demo has a switch for it on its page Look. The letters for it come with `CELOSUI_SCRIPTS`, see [other scripts](#other-scripts).

What's read stays readable: texts, icons, pictures and check marks aren't mirrored. A text goes by its first letter, a number, a password or an empty text box begins at the right. A sentence that happens to begin with a name in Latin letters does too with `"\u200F"` in front of it, a character that isn't shown.

What should stay as it is, a chart or code for example, is drawn in a scope. Widgets in it begin at the left as well, with everything that opens from them:
```cpp
{
    const core::from_left chart; // the room from the cursor on, or from_left chart(min.x, max.x)
    draw_chart();
}
```
For everything beyond that `core::mirrored()` says whether what's being drawn will be:
* **Arrows:** an icon that points on or back is another character then, `core::mirrored() ? "←" : "→"`. `core::arrow(keys::left)` is the key that goes back, `core::focus_key()` knows by itself.
* **Shaders** aren't mirrored, they fill the mirrored shape. One that begins at a side has `right_to_left` for it, see [its values](shaders.md#a-shader-of-your-own).
* **The window:** `input::mouse_pos()` and all positions are the UI's, from the right. `core::in_window()` turns one into where that is in the window, for a call of the system's, `core::from_window()` turns it back.

## The files in assets/
They're in the repository as `ui/resources/font_data/` and `examples/shaders/image_data.cpp`, but for the fonts and word lists in `assets/scripts/`, which CMake compiles in with `CELOSUI_SCRIPTS`. After changing one, write those again with `cmake -P ui/resources/embed_resources.cmake`. It writes the code that the demo's page Shaders shows as well. The word lists are made out of ICU's by `assets/scripts/words.py`.
