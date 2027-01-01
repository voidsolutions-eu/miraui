#include "night.h"
#include <ui/testing/testing.h>

using namespace mira;
using testing::check;

int main() {
	if (!testing::start({ 900.f, 620.f }))
		return 1;
	testing::t_app app(window::page<night>);
	check(app.value("Pulse").find("bpm, from ") != std::string::npos && app.value("Heart").find(" mV, from ") != std::string::npos, "the plots say how far the values go");
	app.click("A few beats");
	app.hover("Heart");
	check(app.value("Heart").starts_with("00:00:0") && app.value("Pulse").starts_with("00:00:0"), ("what's under the mouse is the same in all of them: " + app.value("Pulse")).c_str());
	app.wheel("Heart", -40.f);
	check(!app.value("Heart").starts_with("00:00:0"), "the wheel goes away from it");
	return testing::finish();
}
