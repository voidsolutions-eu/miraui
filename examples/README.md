# Examples
Small apps to start from, they're built along with MiraUI: `build/mira_table` is the table and so on. Those with a test have it next to them, `ctest` runs all of these.

| | | what it's made of |
|---|---|---|
| [testing](testing/) | `mira_signup` | a form, and [its test](../docs/tools.md#testing-your-app). The smallest one |
| [widgets](widgets/) | `mira_widgets` | menus, dialogs, tooltips, toasts, tabs, progress bars, and widgets in rows |
| [own_widgets](own_widgets/) | `mira_own` | a lamp, a knob, stars and a line of values: [widgets made by the app](../docs/widgets.md#a-widget-of-your-own) |
| [custom](custom/) | `mira_custom` | [a look of its own](../docs/look.md): a theme in a file, a toggle the app draws, a red button |
| [shaders](shaders/) | `mira_shaders` | a gallery of [shaders](../docs/shaders.md), on widgets, text, pictures and from one theme to the next, and the ones with a memory |
| [playground](playground/) | `mira_playground` | a place to write shaders: the code, and next to it widgets that are [drawn with it](../docs/shaders.md#written-in-the-app) a moment later |
| [windows](windows/) | `mira_windows` | notes in a [window](../docs/window.md#more-windows) each, an icon next to the clock, and a key for a new one from anywhere |
| [table](table/) | `mira_table` | [a million files](../docs/widgets.md#tables) to sort, search and pick from |
| [files](files/) | `mira_files ~/project` | what's in a folder as a [tree](../docs/widgets.md#trees), and the picked file next to it: a page, a picture or code |
| [plots](plots/) | `mira_plots` | a night of someone's heart in ten million values: [plots](../docs/widgets.md#plots) that show the same part of it, and a shader under one of the lines |
| [board](board/) | `mira_board` | cards that are [dragged](../docs/widgets.md#dragging) from one column to another |
| [cards](cards/) | `mira_cards` | cards that are searched and sorted, and [go to their new place](../docs/widgets.md#things-that-change-places) |
| [pictures](pictures/) | `mira_pictures ~/Pictures` | a folder full of [photos](../docs/pictures.md), and one of them large |
| [markdown](markdown/) | `mira_markdown README.md` | a [Markdown](../docs/chat.md#markdown) file, followed while it's edited, and the ones it links to: all of these pages |
| [chat](chat/) | `mira_chat` | a whole [chat](../docs/chat.md#a-chat), whose other side is made up |
| [demo](demo/) | `mira_ui` | everything at once, see below |

## The demo
It's a press for sigils. Every number from 1 to 1,000,000 is another one, and so is every word: a pen draws it in ink that's hot at first, and the whole window is the sheet it's printed on.
* **Press**: the sigil grows while its name is typed. Its thorns reach for the mouse, a click stamps a small one next to it, pulling smears the ink, and the sliders are the press: how large the dots are, how far the second plate is off, how the thick strokes are engraved
* **Abyss**: sigils have rings, and in every ring is another sigil with rings. It falls through them without an end, each one turns paper into ink. The wheel falls faster or rises, a click picks the next ring
* **Dust**: up to 100,000 specks of ink form whatever is typed, or the sigil. The mouse scares them, holding it down pulls them in, a double click blows them apart
* **Index**: a table with all of the million sigils, to search, sort and print
* **Shaders**: eight of them next to all of their code, printed in dots by another shader that reads what they drew. The sliders come from the shaders themselves, and the buttons, the titles or the window can wear each one
* **Look**: five themes that share nothing but the widgets: Paper, Ink, Phosphor, Oxide and Glass. Then the accent, the corners and the ink, all only as far as `style::limits` lets them (see [What a user can pick](../docs/look.md#what-a-user-can-pick))

Ctrl+K has everything it can do in one list. At the bottom left is what the last frames took to build. When nothing moves there are none: once the ink is dry the window rests. Look has a switch for less motion, it follows the system's setting as well.

Each page is a file of its own (`page_press.cpp` and so on), and `demo::window()` in `main_window.cpp` puts them together. `sigil.h` grows the sigils and draws them as plain triangles, where red is how much ink there is, green how fresh it is and blue how far into a stroke. `shaders/press.hlsl` reads that with `behind()` and makes a print of it. `printed()` in `main_window.cpp` is what a theme takes to look like this. The three that move between two pictures are short ones to begin with: `roll.hlsl` prints the next page over the last one and `blot.hlsl` soaks another theme through the sheet, both with [`ui::transition()`](../docs/shaders.md#from-one-look-to-the-next), and `afterglow.hlsl` lets ink on a dark tube fade slowly where it was, with a [memory](../docs/shaders.md#a-shader-with-a-memory).
