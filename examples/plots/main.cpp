#include "night.h"
#include <ui/ui.h>

// mira_plots

using namespace mira;

int main() {
	variables::title = { "mira", "Plots" };
	ui::size = t_vec2(900.f, 620.f);
	platform::resizable = true;
	platform::topmost = false;
	style::titlebar::buttons = true;
	windows::keep_places(); // it's where it was the last time
	return ui::run("MiraUI plots", window::page<night>);
}
