#include "cards.h"
#include <ui/ui.h>

int main() {
	celosia::ui::size = celosia::t_vec2(760.f, 500.f);
	return celosia::ui::run("CelosUI cards", cards_page);
}
