# Accessibility
## The keyboard
Everything can be used without a mouse. Tab and shift+tab go through the items, the arrows to the nearest one that way, page up, page down, home and end scroll and take it along, enter and space press it, the menu key opens what a right click does, and escape closes a popup. A ring in the accent slides to the item the keyboard is on, what it moves to scrolls into view, and a slider takes left and right, the color picker all four (shift for bigger steps). `core::keyboard_nav = false` turns it off.

## Screen readers
They can read the UI and use it: Narrator and NVDA on Windows (UI Automation), Orca on Linux (AT-SPI), and in a [browser](web.md) the ones that read its pages. The widgets describe themselves: what they are, their name, value and state. That only happens once something asks for it, in a browser always. A widget without a label of its own is named after the text before it, or like this:
```cpp
widgets::text_box("##query", &query);
accessibility::name("Search");
accessibility::announce("3 files found"); // read out loud, toasts are by themselves
```
What an app draws itself has to describe itself too, see `ui/accessibility/accessibility.h`. A long `widgets::list()` only has the rows that are built, and so does a `widgets::table()`, which says how many there are and where in it each cell is.

## Less motion, more contrast
`accessibility::reduced_motion` puts things where they go at once and stops what moves by itself. `accessibility::high_contrast` leaves only a few strong colors, nothing see-through and an outline around everything. Both follow what's set up in Windows, with its contrast theme's colors, in the Linux desktop (its settings portal) or in the browser, until the app sets them to `on` or `off`. Shaders and drawing of your own can ask `accessibility::less_motion` and `more_contrast`.
