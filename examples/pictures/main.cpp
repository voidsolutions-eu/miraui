#include "viewer.h"
#include <ui/ui.h>

// mira_pictures ~/Pictures

using namespace mira;

int main() {
	if (platform::runs_already()) // that one shows the picture
		return 0;
	variables::title = { "mira", "Pictures" };
	platform::resizable = true;
	platform::topmost = false;
	style::titlebar::buttons = true;
	windows::keep_places(); // it's where it was the last time
	return ui::run("MiraUI pictures", viewer);
}
