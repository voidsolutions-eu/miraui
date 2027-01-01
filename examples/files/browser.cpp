#include "browser.h"
#include <ui/ui.h>
#include <ui/system/folders.h>
#include <ui/system/paths.h>

#include <filesystem>
#include <utility>

// what's in a folder on the left, and the file that's picked there on the right: a page, a picture or code. a folder is only read
// once it's opened, so it doesn't matter how many are in it. the user can pull at the edge between the two

using namespace mira;

struct t_file {
	std::string name, path;
	bool folder = false, was_read = false;
	uint64_t size = 0;
	std::vector<t_file> files = {}; // that are in it
};
static t_file root;
static t_file* picked = nullptr;
static std::string contents;          // of that one
static const char* problem = nullptr; // why they aren't shown
static float side = 240.f;

static std::vector<t_file>& files_in(t_file& folder) {
	if (folder.folder && !std::exchange(folder.was_read, true))
		for (const t_file_entry& one : read_folder(folder.path).entries)
			if (!one.hidden)
				folder.files.push_back({ one.name, utf8_of(path_of(folder.path) / path_of(one.name)), one.folder, false, one.size });
	return folder.files;
}

static const char* read(const t_file& file) { // what's wrong with it
	if (file.size > 8 << 20)
		return "It's too large to be shown";
	if (!read_file(file.path, &contents))
		return "It can't be read";
	return contents.find('\0') != std::string::npos ? "It isn't text" : nullptr;
}

static void open(const std::string& folder) {
	root = { utf8_of(path_of(folder).filename()), folder, true };
	picked = nullptr;
}

static void all_files() {
	render::groupbox::begin((root.name.empty() ? "Files##all" : root.name + "##all").c_str());
	if (widgets::button("Open a folder...", { -FLT_MIN, 0.f }))
		dialog::open_folder("folder");
	const auto text_of = [](const t_file& file) { return widgets::t_table_text{ file.name, file.folder ? style::tones::accent : style::tones::text }; };
	const auto tree = widgets::tree("Files", files_in(root), files_in, text_of, { .picked = &picked, .opens = &t_file::folder });
	if (tree.changed && picked && !picked->folder)
		problem = read(*picked);
	render::groupbox::end();
}

static void one_file() {
	const bool none = !picked || picked->folder;
	render::groupbox::begin(none ? "Nothing picked##one" : (picked->name + "##one").c_str());
	if (none)
		widgets::text("Pick a file on the left");
	else if (has_ending(picked->name, resources::pictures::endings))
		widgets::picture(picked->path, { -FLT_MIN, -FLT_MIN }, { .how = widgets::picture_inside });
	else if (problem)
		widgets::text(problem);
	else if (has_ending(picked->name, "md"))
		widgets::markdown("##page", contents, { .pictures = resources::pictures::in(utf8_of(path_of(picked->path).parent_path())) });
	else
		widgets::code(picked->name.c_str(), contents, { .numbers = true });
	render::groupbox::end();
}

void browser() {
	variables::keep("side", &side); // it's as wide as the user left it the next time
	for (const std::string& path : platform::started_with())
		open(path);
	for (const std::string& path : dialog::picked("folder"))
		open(path);

	window::begin();
	layout::row({ layout::resizable(&side, 140.f), layout::grow(1.f, 200.f) }, all_files, one_file);
	window::end();
}
