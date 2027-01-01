#include "own.h"
#include <ui/ui.h>

int main() {
	mira::ui::size = mira::t_vec2(420.f, 360.f);
	return mira::ui::run("Own widgets", own_widgets);
}
