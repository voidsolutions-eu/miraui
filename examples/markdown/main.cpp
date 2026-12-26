#include <ui/ui.h>
#include <ui/system/paths.h>

#include <filesystem>
// shows a markdown file, and what's new in it each time it's saved:
//
//   celos_markdown README.md
//
// a link to another one shows that, alt+left goes back. without a file it's an answer that comes in bit by bit, like one over the network

using namespace celosia;

static const std::string answer = R"(# How to show an answer

One call shows all of it, and it can be **called with more** in every frame. Only what's *new* is read, so it costs the same however long the answer gets.

```cpp
widgets::markdown("Answer", answer, { .growing = !done });
```

1. What isn't finished yet looks as if it was: a word is bold from its first letter on.
2. Everything can be selected and copied:
   - with the mouse, or `Ctrl+A` for all of it
   - with its bullets and numbers
3. Links open in the browser, like [the rules it goes by](https://spec.commonmark.org).

> Tables, tasks and ~~crossed out~~ words work the way they do on GitHub.

| What | How often | How long |
|:-----|:---------:|---------:|
| Reading what's new | when it's there | 2 µs |
| Drawing a page | every frame | 13 µs |

- [x] Show an answer
- [ ] Wait for the next one
)";

static std::string file, text, heading;
static std::vector<std::string> back; // the files before this one
static std::filesystem::file_time_type saved;

static void show(const std::string& path, std::string_view at = {}) {
	std::error_code missing;
	file = path, heading = at;
	saved = std::filesystem::last_write_time(path_of(file), missing);
	if (!read_file(file, &text))
		text = "This can't be read.";
}

static void read_again() { // looks twice a second if it was saved
	static double looked = -1.0;
	ui::animate_in(0.5f);
	if (ui::time - looked < 0.4)
		return;
	looked = ui::time;
	std::error_code missing; // an editor may be replacing it right now
	if (const auto now = std::filesystem::last_write_time(path_of(file), missing); !missing && now != saved)
		show(file);
}

static void follow(std::string_view link) { // "look.md#themes-in-files", or a folder with a README.md in it
	if (link.empty() || link[0] == '#' || link.find("://") != link.npos) // the web and headings open by themselves
		return;
	const size_t hash = link.find('#');
	std::filesystem::path to = path_of(file).parent_path() / path_of(decoded(link.substr(0, hash)));
	if (std::error_code none; std::filesystem::is_directory(to, none))
		to /= "README.md";
	if (to.extension() != ".md")
		return;
	back.push_back(file);
	show(tidy(to), hash == link.npos ? "" : link.substr(hash + 1));
}

static void draw_window() {
	static double started = ui::time;
	for (const std::string& path : platform::started_with())
		show(path);
	if (!back.empty() && input::shortcut("Alt+Left")) {
		show(back.back());
		back.pop_back();
	}
	bool growing = false;
	if (!file.empty())
		read_again();
	else { // 300 letters a second
		text = answer.substr(0, (size_t)((ui::time - started) * 300.0));
		if (growing = text.size() < answer.size(); growing)
			ui::animate();
	}

	window::begin();
	render::groupbox::begin(("Markdown##" + file).c_str(), file.empty() ? "Right-click for more" : "", render::groupbox::fullscreen); // each file is scrolled by itself
	const auto pictures = resources::pictures::in(utf8_of(path_of(file).parent_path())); // they're next to it
	const std::string_view link = widgets::markdown("##text", text, { .growing = growing, .pictures = pictures, .heading = std::exchange(heading, {}) });
	if (menu::context("text")) {
		const std::string selected = widgets::selected_text();
		if (menu::item("Copy", "Ctrl+C", false, !selected.empty()))
			platform::set_clipboard(selected);
		if (file.empty() && menu::item("Write it again"))
			started = ui::time;
		menu::end();
	}
	if (!file.empty())
		follow(link);
	render::groupbox::end();
	window::end();
}

int main() {
	variables::title = { "celos", "Markdown" };
	platform::resizable = true;
	platform::topmost = false;
	style::titlebar::buttons = true;
	return ui::run("CelosUI Markdown", draw_window);
}
