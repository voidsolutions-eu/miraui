#include "chat.h"
#include <ui/ui.h>

using namespace mira;

int main() {
	variables::title = { "mira", "Chat" };
	platform::resizable = true;
	platform::topmost = false;
	style::titlebar::buttons = true;
	return ui::run("MiraUI chat", chat);
}
