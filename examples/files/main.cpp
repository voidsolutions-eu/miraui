#include "browser.h"
#include <ui/ui.h>

// mira_files ~/project

using namespace mira;

int main() {
	variables::title = { "mira", "Files" };
	platform::resizable = true;
	platform::topmost = false;
	style::titlebar::buttons = true;
	windows::keep_places(); // it's where it was the last time
	return ui::run("MiraUI files", browser);
}
