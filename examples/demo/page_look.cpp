#include "press.h"

using namespace celosia;

// the look: what the window is printed with, and the colors, sizes and ink for going further, all of it only as far as
// style::limits lets it

static struct { demo::t_sigil sigils[count(demo::sheets)]; } wall;
static const ui::t_kept kept(wall);

static void card(int i, const t_rect& rect) { // a sigil in the colors of that theme
	using namespace demo;
	const t_sheet& sheet = sheets[i];
	const t_id id = core::id(sheet.name);
	const bool visible = core::add(rect, id), on = chosen_sheet() == i;
	accessibility::item(accessibility::e_role::button, sheet.name, { .help = sheet.about, .state = on ? accessibility::state_picked : 0u });
	if (!visible)
		return;
	bool hovered = false, held = false;
	if (core::button(rect, id, &hovered, &held)) {
		choose(i);
		shake(input::mouse_pos().x >= 0.f ? input::mouse_pos() : rect.center(), 0.8f);
	}
	const float over = animations::set(animations::key("over", id), hovered ? 1.f : 0.f, 7.f), picked = animations::set(animations::key("picked", id), on ? 1.f : 0.f, 12.f);
	const t_color paper = sheet.theme.background, ink = sheet.theme.text;
	t_sigil& shown = wall.sigils[i];
	if (shown.points.empty())
		grow_sigil(shown, sheet.shown);
	t_drawlist* const drawlist = core::drawlist();
	const t_rect inked = plate(rect);
	t_print print = fitted(shown, rect);
	print.size *= 1.25f + 0.12f * over;
	print.at = inked.center() - shown.box.center() * print.size;
	print.mouse = input::mouse_pos(), print.reach = 34.f * style::scale * over;
	draw_sigil(drawlist, shown, print);
	demo::print(inked, { .paper = paper, .ink = ink, .hot = sheet.theme.accent, .chrome = sheet.chrome, .glow = sheet.glow });
	const float line = core::font_size(), tall = line * 2.9f, thin = larger(1.f, rounded(style::scale)), inset = 12.f * style::scale;
	const t_color low = t_color(lerp(paper.value, ink.value, picked)), high = t_color(lerp(ink.value, paper.value, picked)); // its label, turned round when it's on
	drawlist->fill_rect(t_vec2(inked.min.x, inked.max.y - tall), inked.max, low);
	drawlist->fill_rect(t_vec2(inked.min.x, inked.max.y - tall - thin), t_vec2(inked.max.x, inked.max.y - tall), ink);
	drawlist->text(t_vec2(inked.min.x + inset, inked.max.y - tall + line * 0.35f), high, sheet.name);
	t_color faint = high;
	faint.value.w *= 0.7f;
	const t_rect inside(inked.min, inked.max - t_vec2(inset * 0.5f, 0.f));
	drawlist->text(t_vec2(inked.min.x + inset, inked.max.y - tall + line * 1.5f), faint, sheet.about, nullptr, { .font = style::themes::active.fonts.small_text.get(), .clip = &inside });
}

static void colors_box() {
	t_vec4& main = style::general::main_color.value;
	float color[4] = { main.x, main.y, main.z, main.w };
	bool picked = widgets::swatches("##accent", color, style::presets::accents, count(style::presets::accents));
	core::same_line(style::general::inner_spacing.x);
	picked |= widgets::color_edit("Accent", color, false, style::limits::saturation_min, style::limits::value_min);
	if (picked)
		main = t_vec4(color[0], color[1], color[2], color[3]);

	const char* const titles[] = { "Full", "Minimal" };
	int title = style::groupbox::title_style == style::groupbox::minimal ? 1 : 0;
	if (widgets::segmented("Titles", &title, titles, count(titles)))
		style::groupbox::title_style = title == 1 ? style::groupbox::minimal : style::groupbox::full;

	widgets::toggle("Keyboard navigation", &core::keyboard_nav); // tab, the arrows, enter, space and escape, see core.h
	widgets::toggle("From right to left", &ui::right_to_left);   // all of it, for arabic and hebrew
	bool still = accessibility::reduced_motion == accessibility::on || (accessibility::reduced_motion == accessibility::follow_system && accessibility::less_motion);
	if (widgets::toggle("Nothing moves by itself", &still))
		accessibility::reduced_motion = still ? accessibility::on : accessibility::off;
}

static void sizes_box() {
	if (platform::blur_supported()) { // otherwise there's only the sheet
		const char* const backgrounds[] = { "Desktop", "Sheet" };
		int background = style::window::background == style::window::shader ? 1 : 0;
		if (widgets::segmented("Behind it", &background, backgrounds, count(backgrounds))) {
			style::window::background = background == 1 ? style::window::shader : style::window::blur;
			platform::set_blur(style::window::background == style::window::blur);
		}
	}
	int& corners = style::general::rounding; // the theme's, until another one is picked
	float round = corners / style::scale;
	if (widgets::slider_float("Corners", &round, 0.f, 18.f, "%.0f px"))
		corners = (int)(round * style::scale + 0.5f);
	auto& effects = style::themes::active.effects;
	widgets::slider_float("Glow", &effects.glow, 0.f, 2.f, "%.1f");
	widgets::slider_float("Dots", &demo::press.ink.dots, 1.f, 6.f, "%.0f");
	widgets::slider_float("Chrome", &demo::press.ink.chrome, 0.f, 1.f, "%.1f");
	widgets::slider_float("Tube", &demo::press.ink.glow, 0.f, 1.f, "%.1f");
	core::layout(t_vec2(0.f, 6.f * style::scale));
	if (widgets::button("Shake it"))
		demo::shake(core::last.rect.center());
	core::same_line(8.f * style::scale);
	if (widgets::button("Look inside"))
		tools::open();
	widgets::tooltip("F12 in a debug build. Every value of the theme, to change while it runs");
}

void demo::look(const t_rect& room) {
	const float tall = rounded(clamp(room.height() * 0.58f, 190.f * style::scale, 520.f * style::scale)), thin = larger(1.f, rounded(style::scale));
	const float each = room.width() / count(sheets);
	for (int i = 0; i < count(sheets); i++) {
		const t_rect rect(room.min.x + each * i, room.min.y, room.min.x + each * (i + 1), room.min.y + tall);
		card(i, rect);
		core::drawlist()->fill_rect(t_vec2(rounded(rect.max.x) - thin, rect.min.y), t_vec2(rounded(rect.max.x), rect.max.y), style::tones::text);
	}
	const float below = room.min.y + tall, middle = rounded(lerp(room.min.x, room.max.x, 0.52f));
	begin_panel("Colors", t_rect(room.min.x, below, middle, room.max.y));
	colors_box();
	end_panel();
	begin_panel("Sizes", t_rect(middle, below, room.max.x, room.max.y));
	sizes_box();
	end_panel();
}
