#include "press.h"

using namespace celosia;

// a table with a million sigils. none of them is kept anywhere: a row is worked out from its number when it shows, and so is
// the print next to it

static struct {
	int picked = 0;
	std::string find, name, facts;
	int told = -1;
	demo::t_sigil sigil;
	double born = 0.0;
} drawer;
static const ui::t_kept kept(drawer);

void demo::catalog(const t_rect& room) {
	const float scale = style::scale, wide = smaller(360.f * scale, room.width() * 0.4f), split = room.max.x - wide;

	render::groupbox::area(t_rect(room.min, t_vec2(split, ui::size.y)));
	render::groupbox::begin("A million sigils", "A row is only worked out while it shows", render::groupbox::fullscreen);
	widgets::text_box("##find", &drawer.find, { .hint = "Find one: mortar the damp, 77777, tuesday", .width = core::room().x });
	accessibility::name("Find a sigil");
	const widgets::t_table_result table = widgets::table("Index", sigil_count, {
		{ "No.", [](const int& row) { return row + 1; }, { .width = layout::fixed(80.f), .faint = true, .key = true } },
		{ "Name", [](const int& row) { return name_of(row + 1); }, { .width = layout::grow(2.f, 150.f) } },
		{ "Claws", [](const int& row) { return traits(row + 1).claws; }, { .width = layout::fixed(66.f) } },
		{ "Eyes", [](const int& row) { return traits(row + 1).eyes; }, { .width = layout::fixed(58.f) } },
		{ "Asks for", [](const int& row) { return std::string_view(traits(row + 1).price); }, { .width = layout::grow(1.4f, 120.f), .faint = true } },
	}, { .picked = &drawer.picked, .find = drawer.find, .version = 1, .empty = "Nobody summoned that one yet" });
	render::groupbox::end();

	const auto take = [&] {
		if (drawer.picked >= 0)
			cut(drawer.picked + 1), go_to(pages[0]);
	};
	if (table.opened >= 0) {
		drawer.picked = table.opened;
		take();
	}

	const float below = 218.f * scale;
	const t_rect sheet(split, room.min.y, room.max.x, room.max.y - below);
	if (drawer.picked >= 0 && drawer.told != drawer.picked) {
		drawer.told = drawer.picked;
		drawer.name = name_of(drawer.picked + 1);
		grow_sigil(drawer.sigil, drawer.picked + 1);
		drawer.born = now();
		const t_traits of = traits(drawer.picked + 1);
		char text[160];
		snprintf(text, sizeof(text), "No. %d has %d claws and %s. It asks for %s.", drawer.picked + 1, of.claws, of.eyes == 0 ? "no eyes" : of.eyes == 1 ? "an eye" : "more eyes than it needs", of.price);
		drawer.facts = text;
	}
	if (drawer.picked >= 0 && core::add(sheet, 0)) {
		const float margin = 18.f * scale;
		const t_rect inked = plate(sheet);
		t_print print = fitted(drawer.sigil, t_rect(sheet.min + t_vec2(margin, margin), sheet.max - t_vec2(margin, margin)));
		print.age = age_of(drawer.born) * 1.6f;
		draw_sigil(core::drawlist(), drawer.sigil, print);
		demo::print(inked);
		if (print.age < drawer.sigil.done + 3.5f)
			moves();
	}
	accessibility::item(accessibility::e_role::image, drawer.name.c_str());
	begin_panel("The one that's picked", t_rect(split, sheet.max.y, room.max.x, room.max.y));
	if (drawer.picked >= 0) {
		heading(drawer.name.c_str(), 24.f);
		faint(drawer.facts.c_str());
		core::layout(t_vec2(0.f, 4.f * scale));
		if (main_button("Put it on the press"))
			take();
	}
	if (widgets::button("Close your eyes and pick", t_vec2(core::room().x, 0.f)))
		drawer.picked = (int)(roll() * (sigil_count - 1));
	end_panel();
}
