# Markdown, code and a chat

## Markdown
For messages, help texts and change logs. One call shows all of it, as wide as there's room and as tall as it gets:
```cpp
widgets::markdown("Answer", answer, { .growing = !done });
```
![an answer with a list, code, a table and tasks](../assets/preview_markdown.png)

It's read by the rules of [CommonMark](https://spec.commonmark.org), with GitHub's tables, tasks, crossed out text and links without brackets. HTML isn't made into anything, it shows the way it's written.

* **Growing:** the text can be another one in every frame. When there's more of it only that is read and laid out, so an answer of 150 KB that gets six letters longer with every frame takes 13 microseconds of it, like a short one. With `.growing` what isn't finished yet looks the way it's going to, `some **bo` is bold already and a link's address doesn't show, so nothing jumps once the rest is there.
* **Code** has its words in colors when it says what it's written in (```` ```cpp ````), see [Code and what changed](#code-and-what-changed).
* **Selecting:** with the mouse, words with a double click, paragraphs with a third one, and all of it with Ctrl+A. The copy has the bullets and numbers. It can be dragged into a text box too, a sentence of an answer into the next question. A right click opens a menu with that and the link's address, `menu::context()` after `markdown()` one of your own instead, which has `widgets::selected_text()` to go by. Code has a button that copies it.
* **Links** into the web and mail addresses open by themselves, `#from-right-to-left` scrolls to the heading. The one that was clicked is returned, for everything else a link can mean to an app: another text for example, `.heading` goes to a place in that one. `.opens_links = false` leaves all of them to the app. `platform::open_link()` opens one from somewhere else. It takes nothing but web and mail addresses, a text can come from anybody.
* **Pictures:** `![a chart](chart)` is what `resources::images::add("chart", ...)` has. With `.pictures = resources::pictures::in(folder)` the others are files in that folder. One that isn't there is a link with its description. Nothing is loaded from the web unless the app does it.
* **Its look** is in the theme, `mine.markdown` has the colors and sizes and `mine.fonts` a `bold`, an `italic`, a `bold_italic` and a `code`. An app with a font of its own replaces `"bold"`, `"italic"` and `"bold_italic"` along with `"default"`. If they aren't there, they're made out of the text's font.
* **Screen readers** are told what's a heading, a link, a task or a table.

It works in a `widgets::list()`, a thousand answers cost what the two that show do. `examples/markdown/` (`build/mira_markdown README.md`) shows a file, follows it while it's edited and goes to the ones it links to. `markdown::t_document` (`ui/markdown/markdown.h`) only reads a text, to show it in another way.

## Code and what changed
```cpp
widgets::code("main.cpp", text, { .numbers = true }); // the name of the file says what it's written in
widgets::diff("src/main.cpp", before, after);         // the lines that are gone and new, and the words in them that are others
widgets::patch("Changes", patch);                     // the same for what git diff prints, each file has a card
```
They can be selected and copied like Markdown, without the numbers and signs, and readers are told what was added and what was removed.

* **Languages:** 69 of them, found by their name (`.language = "python"`) or by what a file ends with. One that's missing takes a few lines with its keywords, `code::add()` in `ui/code/code.h`. It's not a compiler, it goes by words, quotes and comments. That's enough for the colors, and it reads about 200 MB in a second.
* **What didn't change** is folded away but for three lines around each change, a click shows it. `.around` says how many, -1 shows all of it.
* **Long ones** are cut after `.max_lines`, with a row under them that shows the rest.
* **A line with a mistake in it** stands out in red, `.marked` is its number.
* **While it's written:** with `.growing` what isn't in the second text yet doesn't count as gone.
* **Code that can be changed** is [a text area](widgets.md#text-boxes), `widgets::code_area()`, and looks the same.
* **Its look** is in the theme, `mine.code` has the colors of the words and `mine.diff` the ones of the lines.

It's all worked out once. Two files with 1,300 lines take 0.2 ms to compare, a frame with a diff of 1,000 lines 0.04 ms, and one with a patch of 144 files and 25,000 lines 0.25 ms. `code::read()`, `code::compare()` and `code::read_patch()` do it without showing it.

## A chat
What's written in one is a `widgets::markdown()`. This is for what's done in between, and for what has to be asked first:
```cpp
widgets::fold("Ran the tests", { .state = widgets::fold_done, .about = "ctest", .value = "12 s" }, [&] { widgets::code("##output", output); });

switch (widgets::ask("Change main.cpp?", { "Allow", "Always allow", "Deny" }, [&] { widgets::diff("main.cpp", before, after); })) {
    case 0: change(); break;
    case 1: change(), always = true; break;
    case 2: leave_it(); break; // -1 until there's an answer
}
```
![a question with what it would change, under the rows with what was done](../assets/preview_chat.png)

* **Rows that open** show how far it is: `fold_busy` has a spinner in front, `fold_done` a check mark and `fold_failed` a cross. `.icon` puts a character of your own there. What's in one that's opened scrolls into view, and `.is_open` lets the app open and close it.
* **Questions** can't be answered in their first half second (`mine.ask.wait`), so a click that was meant for something else doesn't allow anything. Screen readers say when one comes up.
* **Cards:** `widgets::card()` puts anything on one. In a `layout::fit()` it's as wide as what's in it, like the user's messages: `layout::row({ layout::grow(), layout::fit(0.f, 520.f) }, [] {}, [&] { widgets::card([&] { widgets::markdown("##text", text); }); });`
* **All of the messages** go in a `widgets::list()` with `.follow`, which stays at its end while there's more. Only the ones that show are built: a chat with 10,000 messages takes a frame 0.03 ms, as much as one with 4.
* **The box for the next one** is a `text_area()` that gets taller with its text, with a list of commands over it, see [Text boxes](widgets.md#text-boxes).
* **Files** that are dropped, pasted or picked go along with a message, see [Files from other programs](system.md#files-from-other-programs).

`examples/chat/` (`build/mira_chat`) is a whole one to start from. The other side of it is made up, so it needs no network: `conversation.cpp` says what comes back, and is what to replace. When an answer comes in on another thread, `ui::wake()` shows what's new of it.
