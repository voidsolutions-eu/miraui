#include "cards.h"
#include <ui/ui.h>

int main() {
	mira::ui::size = mira::t_vec2(760.f, 500.f);
	return mira::ui::run("MiraUI cards", cards_page);
}
