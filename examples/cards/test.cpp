#include "cards.h"
#include <ui/testing/testing.h>

using namespace celosia;
using testing::check;

int main() {
	if (!testing::start({ 760.f, 500.f }))
		return 1;
	testing::t_app app(cards_page);
	const auto at = [&](const char* card) { return app.has(card) ? app.find(card)->rect.min : t_vec2(); };
	const auto before = [&](const char* first, const char* second) { return at(first).y < at(second).y || (at(first).y == at(second).y && at(first).x < at(second).x); };
	app.click("By name");
	check(before("Coral", "Denim") && before("Denim", "Teal"), "the cards are sorted by name");
	app.click("By color");
	check(before("Coral", "Ember") && before("Ember", "Rose"), "and by color");
	app.drag("Rose", "Ember", { 0.1f, 0.5f });
	check(before("Coral", "Rose") && before("Rose", "Ember"), "one is dragged in front of another");
	app.fill("Search", "ro");
	check(app.has("Rose") && app.has("Frost") && !app.has("Ember") && before("Rose", "Frost"), "those with \"ro\" are found, in the order they were");
	app.fill("Search", "");
	app.click("Tags");
	check(before("Coral", "Rose") && at("Coral").y == at("Rose").y, "they stay in it as tags");
	return testing::finish();
}
