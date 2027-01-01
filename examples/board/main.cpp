#include "board.h"
#include <ui/ui.h>

int main() {
	mira::ui::size = mira::t_vec2(900.f, 600.f);
	return mira::ui::run("MiraUI board", board);
}
