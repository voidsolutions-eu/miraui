#include "press.h"

using namespace celosia;

// the tabs, the sigil that's on the press, the way to everything else, and what the last frames took

static void draw_tab(const widgets::t_item& item) { // a line of an index, the one that's open is printed the other way round
	const float on = item.amount, line = larger(1.f, rounded(style::scale)), inset = 12.f * style::scale;
	t_drawlist* const drawlist = item.drawlist;
	const style::t_tone text = style::tones::text, paper = style::tones::background;
	const float rounding = (float)style::general::rounding, wide = item.rect.width();
	if (item.hovered > 0.01f)
		drawlist->fill_rect(item.rect.min, item.rect.max, text.alpha(0.1f * item.hovered), rounding);
	if (on > 0.01f)
		drawlist->fill_rect(item.rect.min, t_vec2(item.rect.min.x + wide * on, item.rect.max.y), text, rounding);
	else
		drawlist->fill_rect(t_vec2(item.rect.min.x, item.rect.max.y - line), item.rect.max, text.alpha(0.25f));
	int number = 0;
	for (int i = 0; i < count(demo::pages); i++)
		if (!strcmp(demo::pages[i], item.label))
			number = i + 1;
	const char digits[] = { (char)('0' + number), 0 };
	const style::t_tone color = text.mix(paper, on);
	render::text::draw_aligned(drawlist, item.rect.min + t_vec2(inset, 0.f), item.rect.max, t_vec2(0.f, 0.5f), color.alpha(0.6f), digits);
	render::text::draw_aligned(drawlist, item.rect.min + t_vec2(inset + (18.f + 5.f * item.hovered * (1.f - on)) * style::scale, 0.f), item.rect.max, t_vec2(0.f, 0.5f), color, item.label);
}

void demo::sleepless(const t_rect& rect) { // it only changes in frames that are drawn anyway, or it would be what keeps the window awake
	static struct { std::string text; double next = 0.0; float shown[48] = {}; } now;
	static const ui::t_kept kept(now);
	t_drawlist* const drawlist = core::drawlist();
	const auto& frames = core::costs::frames();
	const bool rests = press.step <= 0.f || frames.size() < 8;
	const style::t_tone text = style::tones::text;
	const float line = core::font_size();
	if (rests) {
		render::text::draw(drawlist, rect.min, text.alpha(0.8f), "Resting");
		render::text::draw(drawlist, rect.min + t_vec2(0.f, line), text.alpha(0.5f), "No frame without a reason", nullptr, style::themes::active.fonts.small_text.get());
		return;
	}
	constexpr int shown = count(now.shown);
	if (press.time >= now.next && !core::trial) {
		now.next = press.time + 0.25;
		const int many = smaller((int)frames.size(), 60);
		float took = 0.f;
		for (int i = 0; i < many; i++) {
			const auto& frame = frames[frames.size() - 1 - i];
			took += frame.build + frame.compare;
		}
		const double seconds = frames.back().at - frames[frames.size() - many].at;
		char line_of[64];
		snprintf(line_of, sizeof(line_of), "%.1f ms, %.0f a second", took / many, seconds > 0.0 ? (many - 1) / seconds : 0.0);
		now.text = line_of;
		for (int i = 0; i < shown; i++) {
			const int at = (int)frames.size() - shown + i;
			now.shown[i] = at >= 0 ? frames[at].build + frames[at].compare : 0.f;
		}
	}
	render::text::draw(drawlist, rect.min, text.alpha(0.8f), "A frame is built in", nullptr, style::themes::active.fonts.small_text.get());
	render::text::draw(drawlist, rect.min + t_vec2(0.f, line * 0.95f), text, now.text.c_str());
	const float top = rect.min.y + line * 2.3f, tall = rect.max.y - top, each = rect.width() / shown;
	for (int i = 0; i < shown; i++) {
		const float high = clamp(now.shown[i] / 8.f, 0.04f, 1.f) * tall; // all of it is half of what there's time for at 60 a second
		drawlist->fill_rect(t_vec2(rect.min.x + each * i, rect.max.y - high), t_vec2(rect.min.x + each * i + larger(1.f, each * 0.55f), rect.max.y), style::t_tone(style::tones::accent).alpha(0.35f + 0.65f * i / shown));
	}
}

static void mark(const t_rect& rect) { // the one that's on the press, as long as another page is open
	using namespace demo;
	const t_id id = core::id("##mark");
	if (!core::add(rect, id, core::item_no_focus))
		return;
	accessibility::item(accessibility::e_role::button, "The sigil on the press");
	bool hovered = false, held = false;
	if (core::button(rect, id, &hovered, &held, core::item_no_focus))
		go_to(pages[0]);
	if (hovered)
		ui::cursor = ui::cursor_hand;
	t_print print = fitted(sigil(), rect);
	print.age = age_of(press.born), print.heavy = 1.3f;
	const t_rect inked = plate(rect);
	draw_sigil(core::drawlist(), press.sigil, print);
	t_ink ink = press.ink;
	ink.dots = 1.f, ink.misprint = smaller(ink.misprint, 1.5f);
	demo::print(inked, ink);
	if (print.age < press.sigil.done + 3.5f)
		moves();
}

void demo::sidebar() {
	const float scale = style::scale, left = 14.f * scale, bottom = ui::size.y - 16.f * scale, wide = style::sidebar::width - left * 2.f;
	core::set_cursor(t_vec2(left, style::titlebar::height + 14.f * scale));
	scroll_area::begin("Sidebar", t_vec2(wide + style::general::padding.x, ui::size.y - style::titlebar::height - 176.f * scale));
	{
		const style::scoped own(style::drawing::tab, draw_tab);
		render::tabs({ pages[0], pages[1], pages[2], pages[3], pages[4], pages[5] });
	}
	const float used = core::cursor().y;
	scroll_area::end();

	const float top = bottom - 146.f * scale, room = top - used - 28.f * scale;
	if (ui::tab_current != pages[0] && room > 90.f * scale) {
		const float tall = smaller(room, wide * 1.35f);
		mark(t_rect(left, top - 14.f * scale - tall, left + wide, top - 14.f * scale));
	}
	core::set_cursor(t_vec2(left, top));
	if (widgets::button("Do anything", t_vec2(wide, 0.f)))
		open_actions();
	widgets::tooltip("Ctrl+K");
	sleepless(t_rect(t_vec2(left, bottom - 84.f * scale), t_vec2(left + wide, bottom)));
}
