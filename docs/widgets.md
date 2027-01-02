# Widgets
A widget is a call that draws it and says what happened to it. The first text is what's written on it, and what it goes by:
```cpp
if (widgets::button("Save")) save();
widgets::toggle("Sound", &sound);                  // a bool. true when the user changed it, like all of these
widgets::slider_float("Volume", &volume, 0.f, 1.f);
widgets::checkbox_map("Shuffle");                  // keeps the value by itself, in variables::config::bools["Shuffle"]
widgets::combo("Quality", &quality, qualities, 3); // an int, the one that's picked of three names
widgets::color_edit("Color", color);               // float[4]
widgets::image("cover", { 0, 0 }, 8.f);            // 0, 0 is the picture's own size, 8 how round its corners are
widgets::text("Ready");
```
Two with the same text need something to tell them apart: what's after a `##` isn't shown, `"Delete##2"`, and `core::push_id(i)` up to `core::pop_id()` is for all of them in a loop. What a widget remembers goes by that name, where it's scrolled to for example, and is still there when it comes back. Of thousands that don't only the last ones are remembered, so a name can be anything. There's also `progress()`, `spinner()`, `segmented()`, `underline_tabs()`, `icon_button()`, `swatches()`, `paragraph()` and more in `ui/widgets/widgets.h`. `examples/widgets/` (`build/mira_widgets`) shows most of them.

A groupbox has some of them on a panel with a title, see [An app](app.md):
```cpp
render::groupbox::begin("Sound", "What there is to hear");
// ...
render::groupbox::end();
```

## Text boxes
Text is typed into a `std::string` of the app's, which it can change at any time:
```cpp
if (widgets::text_box("Search", &query, { .hint = "Name or tag" }).submitted) search(query); // enter was pressed, the result itself is true when the text changed
widgets::text_box("Password", &password, { .password = true });
widgets::text_area("Notes", &notes, 6);          // 6 lines, it wraps and scrolls. 0 is as many as there's room for
widgets::number("Port", &port, 1, 65535);        // int or float, typed or stepped with the up and down arrows
```
The cursor stays where it was in the text when the app changes it, and goes behind what's put in right there, so it can put the spaces into a card number while that's typed in. A megabyte in a `text_area()` costs a frame about as much as a short text, only the lines around what changed are worked out again.
`widgets::t_text_options` has the rest: a limit, which characters are allowed, read only. `core::edit(core::id("Search"))` puts the keyboard in one, and `core::typing()` is true while it's in any. What an input method puts together (Chinese, Japanese, Korean) shows where it's typed, with its list next to it. On Linux that goes for IBus and Fcitx.

A right click on a text box, or the menu key, opens a menu with undo, cut, copy, paste, delete and select all. A menu of your own takes its place, and can have the same in it:
```cpp
if (menu::context()) {        // after the text box
    widgets::text_items();    // in any other menu it's about the text box that was typed into last
    menu::separator();
    if (menu::item("Insert the date")) widgets::type(core::id("Notes"), today());
    menu::end();
}
```
`widgets::text_words` has its words for another language. On Linux the middle button types what's selected, in this app or any other, unless the desktop has that turned off.

What's selected can be dragged to somewhere else in the text or into another box, with ctrl it's copied. It's a `std::string` then, so `widgets::takes<std::string>()` after any other widget gets it as well, and a text box takes what `widgets::drags()` has of that type.

Code has a text area of its own, with the colors and the options of [the code view](chat.md#code-and-what-changed):
```cpp
if (widgets::code_area("##rules.lua", &rules, 0, { .numbers = true, .marked = mistake.line })) mistake = check(rules); // the name says what it's written in
```
Tab and shift+tab move the lines that are selected, a new line begins under the one before it, or further in after a bracket, and a bracket that closes goes under the line with the one it closes. After escape tab goes on to the next widget, like everywhere else. A megabyte of it doesn't take longer than a page either.

The message box of a chat gets taller with its text, and commands or names can be picked while they're typed:
```cpp
const widgets::t_text_result typed = widgets::text_area("##message", &message, 1, { .hint = "Type / for commands", .enter_submits = true, .max_lines = 8 });
const std::vector<const char*> fitting = commands_like(typed.word);  // what's before the cursor up to a space, "/he" or "@an"
if (const int i = widgets::suggestions("Commands", fitting.data(), (int)fitting.size()); i >= 0) // a list under or over it. up and down go through it, enter picks
    widgets::complete(fitting[i]);                                   // in place of that word, ctrl+z takes it back
if (typed.submitted) send(message), message.clear();
```
`suggestions()` can say more about each of them, and `widgets::type()` puts in anything else where the cursor is, like an emoji. [A chat](chat.md#a-chat) has what's over it.

## Shortcuts
A shortcut is one line anywhere in the window's code:
```cpp
if (widgets::button("Save") || input::shortcut("Ctrl+S")) save();
if (input::shortcut("/")) core::edit(core::id("Search")); // the / isn't typed there
if (input::shortcut("Ctrl++", true)) zoom_in();           // again and again while it's held
```
It's heard when exactly these keys are pressed, on the key that has the letter or the sign in the user's layout, or on the number pad. While something is typed the text box keeps what it needs, letters and Ctrl+Z for example, and Ctrl+S or F5 still work. Enter, space and the arrows are for the item the keyboard is on, once the ring shows it, and nothing under a dialog or a menu hears of any. They're written like for people, `menu::item("Save", "Ctrl+S")` shows the same text next to an entry. `shortcuts::words` has what's on the keys in another language, `shortcuts::read()` and `written()` turn them into a `t_shortcut` and back.

Without a mouse everything can be used as well. Tab and shift+tab go through the items, the arrows to the nearest one that way, page up, page down, home and end scroll and take it along, enter and space press it, the menu key opens what a right click does and escape closes a popup. A ring in the accent slides to the item the keyboard is on, and what it moves to scrolls into view. A slider takes left and right, the color picker all four, shift is for bigger steps. `core::keyboard_nav` turns it off.

## Rows, columns and grids
Widgets go under each other, or in rows, columns and grids. A size is fixed, grows with the room there is or fits what's in the cell, and widgets are as wide as their cell:
```cpp
layout::row({ layout::fit(), layout::grow(), layout::fixed(90.f) },
    [&] { widgets::text("Name"); },
    [&] { widgets::text_box("##name", &name); },
    [&] { widgets::button("Save"); });
layout::grid(140.f, (int)files.size(), [&](int i) { widgets::button(files[i].c_str()); }); // as many columns as fit, at least 140 wide
layout::flow((int)tags.size(), [&](int i) { widgets::button(tags[i].c_str()); });           // one after the other, in as many lines as it takes
const t_vec2 size = layout::measure([&] { card(); }, 300.f);                                // how big it's going to be, without drawing it
```
`layout::grow(2.f, 100.f)` takes two shares and at least 100. `layout::column()` shares the height instead, for a header and a footer with the rest between them. Cells can have rows and columns in them again. `layout::glides()` is for what can [change places](#things-that-change-places).

A groupbox in a cell of a column, or of a row that's as tall as the window, fills the cell. On a page that scrolls it's as tall as what's in it, and those next to each other in a row or a grid are as tall as the tallest of them.

How wide or tall a cell is can be up to the user. They pull at the edge between it and the next one, or go there with tab and use the arrows:
```cpp
static float side = 220.f;
variables::keep("side", &side); // it's the same the next time the app runs, see app.md
layout::row({ layout::resizable(&side, 120.f), layout::grow(1.f, 300.f) }, files, editor); // files gets at least 120, and leaves editor 300
```
In a window that's too small for it the cell is narrower, and it has its width again once there's room.

## Menus, dialogs and toasts
What opens over the window goes with the widget before it, or by its name:
```cpp
if (widgets::button("File")) menu::open("file");
widgets::tooltip("Open and save");                // after the mouse was on the button for a moment
if (menu::begin("file")) {                        // menu::context() instead opens it with a right click on the widget before it, or the menu key
    if (menu::item("Save", "Ctrl+S")) save();
    if (menu::sub("Recent")) { recent_files(); menu::end(); }
    if (menu::item("Delete")) dialog::open("Delete the file?");
    menu::end();
}
if (dialog::confirm("Delete the file?", "There's no way back.", "Delete")) widgets::toast("It's gone"); // dialog::begin() for one with anything in it
```
`widgets::toast()` can be called from any thread (from another one it shows in the app's first window). One about the same thing as one that's there takes its place, `toast("Saving", widgets::toast_info, FLT_MAX, "file")` and then `toast("Saved", widgets::toast_success, 2.f, "file")`.

## Rows that open
For what isn't needed all the time. It only runs while it's open:
```cpp
widgets::fold("Advanced", [&] { widgets::slider_float("Softness", &softness, 0.f, 1.f); });
```

## Lists
`widgets::list()` is for many rows of anything. It only builds the ones that show, so 100,000 cost the same as 20:
```cpp
widgets::list("Messages", (int)messages.size(), [&](int i) {
    widgets::text(messages[i].author.c_str());
    widgets::text(messages[i].text.c_str());
}, { .follow = true }); // at the end it stays there when messages are added
```
It scrolls with the groupbox or `scroll_area` it's in. Rows can have different heights and change them. With `.min_width` there are several next to each other, as many as there's room for, like in a `layout::grid()`. The keyboard goes through all of them. A row out of view isn't built, so nothing an app has to do every frame belongs in one.

## Things that change places
A card, a tag or a preset that's somewhere else now goes there over a moment, when it has a name it's told apart by:
```cpp
layout::grid(220.f, (int)cards.size(), [&](int i) {
    layout::glides(cards[i].name.c_str(), [&] { draw(cards[i]); });
});
```
![cards that are sorted, dragged, searched and turned into tags](../assets/preview_glide.webp)

That's all of it. Sort `cards`, take one out or put one in, draw them in a `layout::flow()` or in fewer columns from now on: each goes from where it was to where it is, and a new one fades in.

* **It can be used on its way.** It takes the mouse where it's drawn, and a click also counts when it has gone on from under it before the button is up. What the widgets in it remember goes along: what was typed, what's open, where the keyboard is.
* **All the rest is there from the start,** the room it takes, how far the area around it scrolls and where the keyboard goes next.
* **When it gets another place before it's there** it turns round, at the speed it has.
* **Only another place counts.** Scrolling isn't one, and neither is being pushed along by something that opens above it or by a window that's resized.
* **Where:** in a `grid()`, a `flow()` or a `widgets::list()`, or one after the other. With `{ .anywhere = true }` it's told apart by its name alone, for one that goes from one list or area to another.
* **In lists** the rows the user drags or moves with a key do this by themselves, unless it's `.glides = false`. For rows that the app sorts or filters it goes around what's in one, `layout::glides(song.id, [&] { ... })`.

`glide.speed` in the theme is how fast that goes, at 0 or with less motion everything is there at once. `examples/cards/` (`build/mira_cards`) is what the picture shows, in 80 lines.

## Dragging
One line after a widget lets it be dragged, and one after another widget takes what's dropped on it:
```cpp
widgets::button(song.name.c_str());
widgets::drags(song.id); // what arrives there

widgets::button("Favorites");
if (const auto id = widgets::takes<t_song_id>())
    favorites.push_back(*id);
```
Anything can be what arrives. Its type says where it can go, so an album doesn't end up between the songs.

![a card on its way from one column to another, a line shows where it goes](../assets/preview_board.png)

* **Next to the mouse** is the widget itself, the way it looks right then and with its shaders, and it's faint at its place. A label can be there instead, `widgets::drags(song.id, "One song")`, or any widgets: `widgets::drags(picked, [] { widgets::text("3 songs"); })`.
* **Where it goes:** `widgets::takes_between` is over or under a widget, and `takes_beside` to the left or to the right of it. A line shows where, and `.after` of what arrives says which it was. `takes_inside` is anywhere in a `scroll_area`, a popup or the window. Of several places under the mouse it's the smallest. One with a text, `takes<t_song_id>(widgets::takes_inside, "Put it here")`, has an outline as soon as something for it is on its way.
* **On its way** an area scrolls while something is held at its edge, and escape or a right click ends it. `widgets::dragged<t_song_id>()` is what's on its way, `.copy` says that ctrl was held in the end. Sliders, texts, scrollbars and the like in a card that can be dragged keep the mouse for themselves.
* **Let go,** what [glides](#things-that-change-places) goes on from under the mouse to its new place, or back to where it came from.

A list that gets the rows themselves lets the user put them in another order:
```cpp
if (widgets::list("Songs", &songs, [](t_song& song) { widgets::text(song.name.c_str()); }))
    save(songs); // it's another one now
```
Alt and the arrows move the row the keyboard is in, and a screen reader hears where it went. What's open or typed into in a row goes along with it. With `.shares = true` rows go from one list to another as well, and the list takes what `widgets::drags()` has of that type. `examples/board/` (`build/mira_board`) has columns with cards, made of that.

Not everybody can drag something with a mouse, so what `takes()` does for a widget should be in a menu too.

In a test `app.drag("Song 1", "Favorites")` is the user, or `app.drag("Song 1", "Song 4", { 0.5f, 0.9f })` for its lower end. The look is `drop` in the theme. An app without any of it, and without a text box, doesn't have it in its executable.

## Tables
Rows of anything with a name on top of each column. A column is that name and what a row has there, a member of the app's own struct or a function:
```cpp
static widgets::t_picked_rows picked;
const widgets::t_table_result table = widgets::table("Files", files, {
    { "Name", &t_file::name },
    { "Size", [](const t_file& file) { return size_text(file.size); }, { .by = &t_file::size, .align = 1.f } }, // sorted by the number
    { "Star", [](t_file& file) { widgets::toggle("##star", &file.star); }, { .by = &t_file::star } },
}, { .picked = &picked, .find = search });
if (table.opened >= 0) // a double click, or enter
    open(files[table.opened]);
```
![a table of files that were found, the newest first, with some of them picked](../assets/preview_table.png)

* **What's in a column:** texts, numbers, a bool as a check mark, `widgets::t_table_text` for a text with a color or an icon of its own, or widgets, when the function returns nothing and adds them. Numbers go to the right by themselves. `.width` takes `layout::fixed()`, `grow()` or `fit()`.
* **Picking:** `.picked` is the address of an `int` for one row, or of a `widgets::t_picked_rows` for as many as the user likes: with ctrl, shift, ctrl+A or by going over them with the mouse held. The arrows, page up and down, home and end go through the rows, ctrl+C copies the picked ones the way spreadsheets take them, and a `menu::context()` after the table is about the row that was clicked.
* **Sorting:** a click on a column's name sorts by it, another one turns that around and a third puts the rows back the way the app has them. Those that are the same stay in the order of the time before. Texts go the way people sort them, "file 2" comes before "file 10" and É is next to E.
* **Finding:** `.find` leaves the rows that have all of its words in them, in any column. "muller" finds "Müller". While the user types it the arrows and enter go through what's found.
* **The columns are the user's:** wider at their edges, somewhere else when they're dragged by their name, and hidden with a right click. With `variables::keep("columns", &columns)` and `.columns = &columns` they're like that the next time, too.
* **Rows that change:** they can be others in every frame. With `{ .key = true }` at a column that's different in each row, a path or a number of its own, what's picked stays picked when the rows go somewhere else, what the user looks at stays where it is, and only the rows that come or change are sorted in. In a million of them that takes a frame 1 to 5 ms. A table looks for what changed by itself, with many thousands that can take a while. Another `.version` says so right away.
* **Many rows:** only the ones that show are asked for. While a million of them scroll by, a frame takes 0.1 ms to build, and they're sorted in 25 to 150 ms by another thread. An app with a database sorts by itself: `.order` says what the user wants, and `widgets::table("Files", count, ...)` only gives its functions the number of a row.

`examples/table/` (`build/mira_table`) has a million files to try all of this with.

## Trees
Folders in folders, or what's in a scene. After the rows come what's in one of them, a member of the app's own struct or a function that returns it, and what's written on it:
```cpp
struct t_file { std::string name; std::vector<t_file> files; };

static t_file* picked = nullptr;
const auto tree = widgets::tree("Files", files, &t_file::files, &t_file::name, { .picked = &picked });
if (tree.opened) // a double click, or enter
    open(*tree.opened);
```

![what's in a folder on the left, some of it open, and the picked file next to it](../assets/preview_tree.png)

* **What the rows are:** whatever is in a `std::vector`, a `std::span` or the like. Structs, pointers to them, or numbers that a function looks up.
* **What's in a row:** like in a column of a table it's a text, `widgets::t_table_text` for one with an icon or a color of its own, or widgets, when the function returns nothing and adds them.
* **Opening:** a click on the arrow, a double click, or enter. The right arrow key opens a row and goes into it, the left one goes back out and closes it. The tree remembers what's open, `.is_open = &t_file::open` makes that a `bool` of the app instead. Without `.picked` a click anywhere on a row opens it.
* **Picking:** `.picked` is the address of a pointer to a row. It always shows: when what it's in is closed, that's picked. A `menu::context()` after the tree is about the row that was clicked.
* **Folders that are read once they're opened:** `.opens` says whether there's something in a row, so nobody asks for it before.
* **Rows that change:** they can be others in every frame. What's open stays open, what's picked stays picked, wherever it is in memory now, and what the user looks at stays where it is. Rows are told apart by what's written on them, so those next to each other that are called the same need a `.key`, a path or a number of their own. Pointers and numbers are their own key.
* **Dragging:** `.after` is called after each row, for what goes with the widget before it: `widgets::drags(file.path)`, `widgets::takes<std::string>()` or a tooltip.
* **Many rows:** only what's in the open ones is asked for, and of that only the rows that show. A folder with a million files in it opens in 0.1 ms, and with a thousand folders of a thousand files open a frame takes 0.03 ms to build.

`examples/files/` (`build/mira_files ~/project`) shows what's in a folder, and the picked file next to it, in 84 lines.

## Plots
Values over time, or whatever else has one after another at the same distance. The app keeps them, a plot draws a line through as many as there are:
```cpp
static std::vector<float> load; // a new one every second

widgets::plot("Load", load, { .unit = " %" });
widgets::plot("Computer", { { "cpu", cpu }, { "memory", memory }, { "disk", disk } }, { .min = 0.f, .max = 100.f, .unit = " %", .newest = 60 });
```

![a pulse, breaths and a heart one under the other, all at the same second of a night](../assets/preview_plots.jpg)

* **What the values are:** any numbers in a `std::vector`, an array or a `std::span`, or a member of the app's own structs, `{ samples, &t_sample::load }`. They can be others in every frame, and more. One that's `NAN` leaves a gap in the line.
* **Where they are:** `.from` is the place of the first one and `.step` how far it is to the next, then that's written under the line. With `.time = true` they're seconds, and the time of the day when they count from 1970 like `time()`. `.place` and `.text` are functions that write a place and a value in another way.
* **Up and down** it goes as far as what shows, to an even number. `.min` and `.max` say something else.
* **Pointing at one** with the mouse says what all of the lines are at there. `plot()` returns which one it is, for a tooltip or another plot.
* **Going closer:** a plot that gets a `widgets::t_plot_view` of the app goes closer with the wheel, to where the mouse is. Dragging moves it along, a double click shows all of it again, and the arrows do the same. Plots that get the same view always show the same part, even when one has a value each second and the other one 250. The app can change it, too, and the plots glide there:
```cpp
static widgets::t_plot_view view;
widgets::plot("Pulse", pulse, { .from = began, .step = 1.0, .time = true, .view = &view });
widgets::plot("Heart", heart, { .from = began, .step = 0.004, .time = true, .view = &view });
if (widgets::button("The last hour"))
    view.from = now - 3600.0, view.to = now;
```
* **Many values:** a frame takes 0.03 ms to build with a thousand values and 0.05 ms with ten million. Where many of them are in one pixel it's filled as far as they go, and stronger where most of them are. None is left out: a single one that's higher than all others shows. New ones at the end are there at once, older ones that change among millions after a while. Another `.version` says so right away.
* **The look** is `plot` in the theme. What's under the line can be a shader, `style::fills::plot = shaders::halftone{}`, for all plots or in a scope. With a `parameter(color, ink, own)` it has the color of the line.

`examples/plots/` (`build/mira_plots`) has a night of someone's heart, ten million values, to go into until there's a single beat.

## A widget of your own
`widgets::custom()` does what all widgets have in common: its place and its label, the mouse, the keyboard with its ring, being disabled, and what screen readers and tests are told. What's left is drawing it:
```cpp
bool lamp(const char* label, bool* on) {
    widgets::t_custom w = widgets::custom(label, {
        .size = { 24.f, 24.f },                    // at scale 1, without the label
        .role = accessibility::e_role::toggle,
        .about = { .state = *on ? accessibility::state_on : 0u },
    });
    if (w.pressed)                                 // clicked, or enter or space
        *on = !*on;
    if (w.visible)
        w.drawlist->fill_circle(w.frame.center(), 10.f * style::scale, w.ease("light", *on ? style::tones::accent : style::tones::idle));
    return w.pressed;
}
```
It works in rows, lists, popups and disabled scopes like the built-in ones.

* **Where:** `w.frame` is the part to draw on, `w.rect` has the label too. A size of 0 is as wide as a combo and as tall as a button, one below 0 goes to that far from the end of the room there is.
* **Reacting:** `w.hovered` and `w.held` go from 0 to 1, eased. `w.ease("name", goal)` eases a number or a color of yours, nothing has to be kept for it. `w.mouse()` is where the mouse is on it. One that follows the mouse while it's held says so with `.flags = core::item_moves`, or a card it's in could be dragged along.
* **Colors:** tones follow the theme and fade when the widget is disabled, `style::tones::accent` or `style::t_tone(style::tones::accent).alpha(0.5f)`. A struct of tones and sizes gives it a look that `style::scoped` can change.
* **A value:** give `.about` what it goes from and to, then `w.slide(&value)` has the mouse, the keyboard and screen readers change it. `slide_up` is for an upright one and `slide_turn` for a knob.
* **Other keys:** `core::focus_key(w.id, keys::del)` is true when the keyboard is on it and one is pressed.
* **Only showing something:** `.shows_only = true`.
* **From right to left:** it's mirrored like the built-in ones. `core::from_left` keeps a part of it as it is, the arc of a knob for example, see [From right to left](text.md#from-right-to-left).
* **Shaders:** `effects::draw(w.drawlist, w.frame.min, w.frame.max, shaders::plasma{}, { .rounding = 8.f, .hovered = w.hovered })`.

Sizes you draw with are times `style::scale`. `examples/own_widgets/` (`build/mira_own`) has this lamp, a line of values, a rating with stars and a knob, with their test. What `custom()` is made of is in `core/core.h`, for widgets with more than one part like the color picker.

## Scrolling
The wheel scrolls what's under the mouse, and stays with it for as long as it turns, also when another area comes by there. Its steps are eased. On a touchpad everything goes along with the fingers instead, and on by itself when they're lifted while they move, on Windows and Linux. `style::general::scroll_multiplier` is how far a notch goes, `scroll_speed` how fast that is and `scroll_friction` how soon a push ends. For a widget of your own, `input::wheel()` has all of it in notches, small parts of one from a touchpad, and `input::wheel_is_exact()` says that it's meant to go there at once.

## Surfaces
Widgets go on surfaces (`ui/core/surfaces.cpp`): `window::begin()` is the window the UI fills, `scroll_area::begin()` a region in it that scrolls smoothly when its content doesn't fit, and `popup::begin()` a frosted popup under an anchor (above it when there's no room below), sized to what's in it. A click away from a popup or escape closes it. Items are clipped half a surface's padding in from its sides, the popup's frosted glass goes all the way to its edges. Underneath is `mira::core` (`ui/core/core.h`): `core::id()` hashes a label with the ids pushed in the surface, `core::label()` does that and measures what shows of it in one go, `core::layout()` takes an item's room at the cursor and moves it to the next line (`core::same_line()` keeps it on this one), `core::add()` says whether the item can be seen and `core::button()` whether it's hovered, held or was clicked. The layout follows the rules ImGui's did, so items are on the same pixels they were when ImGui laid them out.
