#include "browser.h"
#include <ui/testing/testing.h>
#include <ui/system/paths.h>

#include <filesystem>
#include <fstream>

using namespace mira;
using accessibility::e_role;
using testing::check;

int main() {
	if (!testing::start())
		return 1;
	const std::filesystem::path folder = std::filesystem::temp_directory_path() / "miraui_some_files";
	std::filesystem::create_directories(folder / "src" / "deep");
	std::ofstream(folder / "readme.md") << "# A heading\nand some text";
	std::ofstream(folder / "src" / "main.cpp") << "int main() { return 0; }";
	std::ofstream(folder / "src" / "deep" / "notes.txt") << "down here";
	std::ofstream(folder / "zeros") << std::string(100, '\0');
	resources::images::save(utf8_of(folder / "picture.png"), std::vector<unsigned char>(40 * 30 * 4, 200), 40, 30);

	testing::t_app app(browser);
	app.click("Open a folder...");
	app.pick("folder", { utf8_of(folder) });
	app.settle();
	check(app.has({ "src", e_role::tree_row }) && app.has({ "readme.md", e_role::tree_row }) && !app.has("main.cpp"), "what's in the folder shows");
	app.click("readme.md");
	check(app.has({ "A heading", e_role::heading }), "a page is shown like one");
	app.click({ "src", e_role::tree_row });
	app.press(keys::right);
	app.click({ "main.cpp", e_role::tree_row });
	check(app.has("int main() { return 0; }"), "and a file in a folder as code");
	app.click({ "picture.png", e_role::tree_row });
	app.settle();
	check(app.has({ "picture.png", e_role::image }), "or as a picture");
	app.click("zeros");
	check(app.has("It isn't text"), "what can't be shown says why");
	std::filesystem::remove_all(folder);
	return testing::finish();
}
