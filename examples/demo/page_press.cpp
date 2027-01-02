#include "press.h"

using namespace mira;

// the sheet on the press. what's typed becomes a sigil while it's typed, its thorns reach for the mouse, a click stamps a small
// one next to it, and what's pulled at smears

static constexpr int most_stamps = 24;

static struct {
	std::string typed, number, facts;
	uint32_t told = 0;
	t_vec2 mouse, pressed;
	bool moved = false;
} hand;
static const ui::t_kept kept(hand);

static void stamp(const t_vec2& at) { // at: from the middle of the sheet
	using namespace demo;
	if ((int)press.stamps.size() >= most_stamps)
		press.stamps.erase(press.stamps.begin());
	t_stamp& stamp = press.stamps.emplace_back();
	grow_sigil(stamp.sigil, mix(press.seed, (uint32_t)(roll() * 1e6f)));
	stamp.pos = at * (1.f / style::scale);
	stamp.size = roll(110.f, 230.f);
	stamp.born = press.time;
}

static void draw(const t_rect& sheet) {
	using namespace demo;
	const t_id id = core::id("##sheet");
	core::set_cursor(sheet.min);
	core::layout(sheet.size());
	const bool visible = core::add(sheet, id, core::item_no_focus);
	accessibility::item(accessibility::e_role::image, press.name.c_str(), { .help = "Click to stamp a small one, pull to smear the ink" });
	if (!visible)
		return;
	bool hovered = false, held = false;
	const bool clicked = core::button(sheet, id, &hovered, &held, core::item_no_focus);
	const float scale = style::scale, step = press.step;
	const t_vec2 mouse = input::mouse_pos();
	if (!core::trial) {
		press.smear.move(sheet, step);
		if (core::activated(id))
			hand.pressed = mouse, hand.moved = false;
		if (held) {
			hand.moved |= length_squared(mouse - hand.pressed) > 36.f * scale * scale;
			if (hand.moved && length_squared(mouse - hand.mouse) > 0.f)
				press.smear.push(hand.mouse, mouse, step);
		}
		if (clicked && !hand.moved)
			stamp(mouse - sheet.center());
		hand.mouse = mouse;
	}
	const float reach = animations::set(animations::key("reach"), hovered && !accessibility::less_motion ? press.reach * scale : 0.f, 3.f);

	const t_sigil& main = sigil();
	const float age = age_of(press.born), speed = sheet.height() / 0.9f;
	const bool rolling = press.rolled >= 0.0 && !accessibility::less_motion;
	const float bar = sheet.min.y + (rolling ? (float)(press.time - press.rolled) * speed : 0.f);

	const t_rect inked = plate(sheet);
	t_drawlist* const drawlist = core::drawlist();
	const auto lay = [&](t_print print) {
		print.mouse = mouse, print.reach = reach, print.smear = &press.smear;
		if (rolling)
			print.bar = bar, print.bar_speed = speed;
		return print;
	};
	bool dry = age > main.done + 3.5f;
	for (const t_stamp& each : press.stamps) {
		t_print print = lay({ .at = sheet.center() + each.pos * scale, .size = each.size * scale / 1000.f, .age = age_of(each.born) * 2.2f, .heavy = 1.6f });
		draw_sigil(drawlist, each.sigil, print);
		dry &= print.age > 7.f;
	}
	const float margin = 26.f * scale;
	t_print print = lay(fitted(main, t_rect(sheet.min + t_vec2(margin, margin), sheet.max - t_vec2(margin, margin * 3.4f))));
	print.age = age;
	draw_sigil(drawlist, main, print);

	const float fresh = expf(-1.3f * age), left = sheet.min.x + 26.f * scale; // its name is hot too, and set by hand
	const float size = clamp(sheet.width() * 0.62f / larger(1.f, (float)press.name.size()) / 0.6f, 24.f * scale, 58.f * scale);
	const bool named = !rolling || bar > sheet.max.y - size;
	if (named)
		words(t_vec2(left, sheet.max.y - 34.f * scale - size * 1.2f), press.name.c_str(), size, on_plate(1.f, rolling ? expf(-1.3f * (bar - sheet.max.y) / speed) : fresh));
	if (rolling) { // the roller, with ink that's still wet above it
		drawlist->fill_rect(t_vec2(sheet.min.x, bar - 90.f * scale), t_vec2(sheet.max.x, bar), rgba(0, 0, 0, 0), rgba(0, 0, 0, 0), rgba(90, 150, 0, 130), rgba(90, 150, 0, 130));
		drawlist->fill_rect(t_vec2(sheet.min.x, bar), t_vec2(sheet.max.x, bar + 5.f * scale), on_plate(1.f, 1.f));
		if (bar > sheet.max.y + speed * 4.f && !core::trial)
			press.rolled = -1.0, press.born = press.time - 1000.0; // all of it is dry
	}
	demo::print(inked, press.ink, true);
	if (!dry || rolling || press.smear.wet())
		moves();
}

void demo::proof(const t_rect& room) {
	const float scale = style::scale, wide = 236.f * scale;
	const t_rect sheet(room.min, t_vec2(room.max.x, room.max.y));
	if (hand.told != press.seed || hand.facts.empty()) {
		hand.told = press.seed;
		const t_sigil& of = sigil();
		char text[128];
		snprintf(text, sizeof(text), "%zu strokes, %zu points. It asks for %s.", of.strokes.size(), of.points.size(), traits(press.seed).price);
		hand.facts = text;
		if (press.seed <= (uint32_t)sigil_count)
			snprintf(text, sizeof(text), "No. %u", press.seed);
		else
			snprintf(text, sizeof(text), "No. %08X", press.seed);
		hand.number = text;
	}
	draw(t_rect(sheet.min, t_vec2(sheet.max.x - wide, sheet.max.y)));

	begin_panel("The press", t_rect(sheet.max.x - wide, sheet.min.y, sheet.max.x, sheet.max.y));
	widgets::text(hand.number.c_str());
	faint(hand.facts.c_str());
	core::layout(t_vec2(0.f, 4.f * scale));
	if (widgets::text_box("##word", &hand.typed, { .hint = "Type your name", .max_length = 40, .width = core::room().x }).changed && !hand.typed.empty()) {
		const uint32_t seed = seed_of(hand.typed);
		cut(seed, seed <= (uint32_t)sigil_count ? std::string_view() : hand.typed);
		press.born -= 0.8; // the pen is well on its way, there's another letter in a moment
	}
	accessibility::name("A word or a number");
	if (main_button("Another") || input::shortcut("R"))
		cut_any(), hand.typed.clear();
	widgets::tooltip("One of a million. R does it too");
	const float half = (core::room().x - 8.f * scale) * 0.5f;
	{
		const widgets::disabled off(accessibility::less_motion);
		if (widgets::button("Print", t_vec2(half, 0.f)) || input::shortcut("P"))
			press.rolled = press.time;
		widgets::tooltip("The roller goes over it once more. P does it too");
	}
	core::same_line(8.f * scale);
	{
		const widgets::disabled off(press.stamps.empty());
		if (widgets::button("Clean", t_vec2(half, 0.f)))
			press.stamps.clear();
		widgets::tooltip("Takes the stamps off the sheet");
	}
	core::layout(t_vec2(0.f, 2.f * scale));
	const auto slider = [&](const char* label, float* value, float from, float to) {
		core::push_id(label);
		layout::row({ layout::fixed(76.f), layout::grow() },
			[&] { widgets::text(label); },
			[&] {
				const style::scoped no_value(style::general::inner_spacing, t_vec2(0.f, 0.f));
				widgets::slider_float("##value", value, from, to, "");
				accessibility::name(label);
			});
		core::pop_id();
	};
	slider("Dots", &press.ink.dots, 1.f, 6.f);
	slider("Misprint", &press.ink.misprint, 0.f, 12.f);
	slider("Engraved", &press.ink.engraved, 0.f, 2.f);
	slider("Chrome", &press.ink.chrome, 0.f, 1.f);
	slider("Paper", &press.ink.clouds, 0.f, 3.f);
	slider("Tube", &press.ink.glow, 0.f, 1.f);
	slider("Reach", &press.reach, -60.f, 90.f);
	slider("Pen", &press.pace, 0.2f, 3.f);
	core::layout(t_vec2(0.f, 2.f * scale));
	faint("Click the sheet to stamp it, pull at the ink to smear it.");
	end_panel();
}
