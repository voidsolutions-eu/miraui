#include "playground.h"
#include <ui/ui.h>

// mira_playground

using namespace mira;

int main() {
	variables::title = { "mira", "Playground" };
	ui::size = t_vec2(1080.f, 720.f);
	platform::resizable = true;
	platform::min_size = t_vec2(640.f, 420.f);
	platform::topmost = false;
	style::titlebar::buttons = true;
	windows::keep_places(); // it's where it was the last time
	return ui::run("MiraUI playground", playground);
}
