#include "press.h"
#include "glow.h"

#include <shaders/blot.h>
#include <shaders/dusk.h>
#include <shaders/roll.h>
#include <shaders/sheet.h>
#include <shaders/wave.h>

using namespace mira;

// the window: the themes, the paper behind everything, the page that's open, and what the pages are made with

static void printed(style::themes::t_theme& theme, const char* name, t_color paper, t_color ink, t_color hot) { // square corners, thin lines, one font and nothing that glows
	using style::t_tone;
	namespace tones = style::tones;
	const t_tone text = tones::text, accent = tones::accent, none = text.alpha(0.f);
	const auto towards = [&](float amount) { return t_color(lerp(paper.value, ink.value, amount)); };
	theme = style::themes::graphite;
	theme.name = name;
	theme.background = theme.background_darker = theme.frame_fill = paper;
	theme.idle = towards(0.04f), theme.hovered = towards(0.14f), theme.held = towards(0.24f), theme.active = towards(0.1f);
	theme.text = ink;
	theme.accent = hot;
	theme.effects = { 0.f, 0.f, 0.f, 0.f, 0.f };
	theme.sizes = { .rounding = 0.f, .spacing_y = 8.f, .inner_spacing_x = 8.f, .border = 1.f, .titlebar = 42.f, .sidebar = 196.f };
	theme.fonts.text = { "mono", 14.f };
	theme.fonts.small_text = { "mono", 12.f };
	theme.fonts.title = { "mono", 17.f };
	const style::t_states line = { text, accent, accent }, over = { none, text.alpha(0.12f), text.alpha(0.22f) };
	theme.button.fill = over;
	theme.button.border = theme.checkbox.border = theme.combo.border = theme.text_box.border = line;
	theme.segmented.fill = theme.combo.fill = theme.text_box.fill = none;
	theme.segmented.border = theme.popup.border = theme.groupbox.border = text;
	theme.segmented.pill = text, theme.segmented.text_on = tones::background, theme.segmented.pill_gap = 0.f;
	theme.toggle.track = { text.alpha(0.25f), text.alpha(0.4f), text.alpha(0.4f) };
	theme.toggle.knob = tones::background, theme.toggle.knob_on = tones::background;
	theme.slider.track = { text.alpha(0.3f), text.alpha(0.45f), text.alpha(0.45f) };
	theme.slider.fill = theme.slider.knob = text, theme.slider.knob_border = text;
	theme.slider.track_height = 2.f;
	theme.groupbox.fill = theme.groupbox.title_minimal = theme.titlebar.fill = tones::background;
	theme.groupbox.title_start = theme.groupbox.title_end = text;
	theme.popup.tint = tones::background;
	theme.table.row_picked = accent.alpha(0.9f);
	theme.table.line = theme.menu.separator = text;
	theme.table.name = text, theme.table.faint = text.alpha(0.65f);
	theme.scrollbar.grab = { text.alpha(0.5f), accent, accent };
	theme.markdown.block_fill = none, theme.markdown.block_border = text;
	theme.code.keyword = accent, theme.code.type = theme.code.function = text, theme.code.text = theme.code.value = accent.mix(text, 0.35f), theme.code.special = accent;
}

void demo::looks() {
	ui::size = t_vec2(1240.f, 780.f);
	style::titlebar::buttons = true;
	style::window::background = style::window::shader; // paper instead of the desktop
	style::window::noise = 0.f;
	style::groupbox::title_style = style::groupbox::minimal;
	printed(sheets[0].theme, "paper", t_color(232, 227, 215), t_color(14, 13, 12), t_color(198, 40, 26));
	printed(sheets[1].theme, "ink", t_color(12, 11, 10), t_color(232, 225, 210), t_color(220, 58, 38));
	printed(sheets[2].theme, "phosphor", t_color(4, 13, 8), t_color(128, 255, 156), t_color(255, 186, 74));
	printed(sheets[3].theme, "oxide", t_color(214, 60, 38), t_color(16, 10, 9), t_color(252, 243, 226));
	sheets[1].shown = 7, sheets[2].shown = 42, sheets[2].glow = 0.8f, sheets[3].shown = 1312, sheets[4].shown = 99, sheets[4].chrome = 1.f;

	using style::t_tone;
	namespace tones = style::tones;
	style::themes::t_theme& glass = sheets[4].theme; // everything the others leave out
	glass = style::themes::dark;
	glass.name = "glass";
	glass.background = t_color(13, 8, 18, 255);
	glass.background_darker = t_color(17, 10, 24, 190);
	glass.accent = t_color(190, 120, 255);
	glass.sizes = { .rounding = 9.f, .rounding_popup = 12.f, .spacing_y = 8.f, .inner_spacing_x = 8.f, .border = 1.f, .titlebar = 42.f, .sidebar = 196.f };
	glass.popup.border = glass.groupbox.border = t_tone(tones::text).alpha(0.1f);
	glass.titlebar.fill = glass.groupbox.title_minimal = t_tone(tones::panel).alpha(0.f);
	glass.button.fill = { t_tone(tones::text).alpha(0.07f), t_tone(tones::text).alpha(0.13f), t_tone(tones::text).alpha(0.05f) };
	glass.button.border = { t_tone(tones::text).alpha(0.1f), t_tone(tones::accent).alpha(0.6f), t_tone(tones::accent).alpha(0.8f) };
	glass.segmented.fill = glass.combo.fill = glass.text_box.fill = t_tone(tones::text).alpha(0.06f);
	glass.segmented.border = t_tone(tones::text).alpha(0.1f);
	glass.markdown.block_fill = t_tone(tones::text).alpha(0.05f);
	choose(0, true);
}

void demo::choose(int sheet, bool instant) {
	style::themes::set(sheets[sheet].theme, instant);
	press.ink.chrome = sheets[sheet].chrome;
	press.ink.glow = sheets[sheet].glow;
}

void demo::spill(int sheet, t_vec2 from) {
	if (sheet == chosen_sheet())
		return;
	if (ui::right_to_left) // shaders aren't mirrored
		from.x = ui::size.x - from.x;
	ui::transition(shaders::blot{ .from = from / ui::size, .hot = sheets[sheet].theme.accent }, 0.9f);
	choose(sheet, true);
}

int demo::chosen_sheet() {
	for (int i = 0; i < count(sheets); i++)
		if (style::themes::chosen().name == sheets[i].theme.name)
			return i;
	return 0;
}

void demo::images() { glow_images(); }

float demo::step() { return press.step; }
double demo::now() { return press.time; }

void demo::moves() {
	if (press.step > 0.f || (input::focused() && !accessibility::less_motion)) {
		const style::scoped who(core::costs::because, "the press");
		ui::animate();
	}
}

void demo::go_to(const char* page) { ui::tab_active = page; }

// panels

void demo::begin_panel(const char* name, const t_rect& rect) {
	t_drawlist* const drawlist = core::drawlist();
	const float line = larger(1.f, rounded(style::scale)), padding = rounded(16.f * style::scale);
	if (style::themes::active.effects.glass > 0.f)
		render::panel(drawlist, rect.min, rect.max, style::themes::active.groupbox.fill, 0.f);
	else
		drawlist->fill_rect(rect.min, rect.max, style::tones::background);
	drawlist->rect(rect.min - t_vec2(line, line), rect.max, style::themes::active.groupbox.border, 0.f, line); // next to each other they have one line between them
	core::push_id(ui::tab_current.c_str());
	const t_id id = core::id(name);
	core::pop_id();
	accessibility::begin(hash("##panel", id), accessibility::e_role::group, name);
	accessibility::extent(rect);
	core::set_cursor(rect.min + t_vec2(padding, padding));
	scroll_area::begin(id, t_vec2(rect.width() - padding * 1.4f, rect.height() - padding * 1.4f)); // the scrollbar is in the margin
	core::surface()->margin = padding * 0.6f;
	render::tab_content.children.push_back(core::drawlist());
}

void demo::end_panel() {
	scroll_area::end();
	accessibility::end();
}

void demo::heading(const char* text, float size) {
	t_typeface* const font = resources::fonts::get(style::themes::active.fonts.text.name, size);
	const float room = core::room().x;
	const t_vec2 pos = core::cursor(), taken = font->measure(text, nullptr, 0.f, room);
	core::layout(taken);
	const bool visible = core::add(t_rect(pos, pos + taken), 0);
	accessibility::item(accessibility::e_role::heading, text);
	if (visible)
		core::drawlist()->text(pos, style::t_tone(style::tones::text), text, nullptr, { .font = font, .wrap_width = room });
}

void demo::faint(const char* text) {
	const style::scoped opacity(style::opacity, style::opacity * 0.66f);
	widgets::paragraph(text);
}

bool demo::main_button(const char* label, float width) {
	const style::t_tone ink = style::tones::text, hot = style::tones::accent;
	const style::scoped fill(style::themes::active.button.fill, style::t_states{ ink, hot, hot.mix(ink, 0.3f) });
	const style::scoped text(style::themes::active.button.text, style::t_tone(style::tones::background));
	return widgets::button(label, t_vec2(width > 0.f ? width : core::room().x, 0.f));
}

// the wave

void demo::shake(t_vec2 from, float strength) {
	if (accessibility::less_motion || core::trial)
		return;
	press.wave_from = from;
	press.wave_age = 0.f;
	press.wave_strength = strength;
}

void demo::draw_wave() {
	if (press.wave_age >= 1.f)
		return;
	if (!core::trial)
		press.wave_age += press.step * 0.85f;
	moves();
	const t_rect window = core::window_rect();
	core::t_surface* const surface = core::begin_surface(hash("##wave"), core::t_surface::popup, window.min, window.size(), t_vec2(0.f, 0.f));
	surface->shown = true;
	const float slower = 1.f - (1.f - press.wave_age) * (1.f - press.wave_age); // it's fast at first
	effects::draw(&surface->drawlist, window.min, window.max, shaders::wave{ .from = press.wave_from / window.size(), .age = saturate(slower), .strength = press.wave_strength });
	core::end_surface();
}

static void behind_everything() {
	using namespace demo;
	if (style::window::background == style::window::blur)
		style::fills::window = {};
	else if (chosen_sheet() == count(sheets) - 1)
		style::fills::window = shaders::dusk{ .strength = 0.8f, .fps = 20.f };
	else
		style::fills::window = shaders::sheet{ .clouds = press.ink.clouds, .glow = animations::set(animations::key("tube"), press.ink.glow, 6.f) };
}

static void page(const t_rect& room) {
	using namespace demo;
	const std::string& open = ui::tab_current;
	if (open == pages[0]) proof(room);
	else if (open == pages[1]) abyss(room);
	else if (open == pages[2]) dust(room);
	else if (open == pages[3]) catalog(room);
	else if (open == pages[4]) exhibits(room);
	else if (open == pages[5]) look(room);
}

void demo::window() {
	if (!core::trial) {
		press.step = press.last_time >= 0.0 && !accessibility::less_motion ? clamp((float)(effects::time - press.last_time), 0.f, 0.05f) : 0.f; // it doesn't jump when it was in the way
		press.last_time = effects::time;
		press.time += press.step;
	}
	core::costs::count(true); // for what's under the tabs
	const t_rect room(t_vec2(rounded(style::sidebar::width), rounded(style::titlebar::height)), ui::size);
	if (!core::trial && press.page != ui::tab_active) { // the next page is printed over the last one
		if (!press.page.empty())
			ui::transition(shaders::roll{}, 0.75f, room);
		press.page = ui::tab_current = ui::tab_active;
	}
	behind_everything();
	wear();

	variables::title = { "mira", "UI" };
	mira::window::begin(variables::title.name.c_str(), t_vec2(0.f, 0.f), ui::size);
	render::background();
	render::begin_tab_content();
	page(room);
	render::end_tab_content();
	render::titlebar();
	sidebar();
	const float line = larger(1.f, rounded(style::scale));
	const style::t_tone border = style::themes::active.groupbox.border;
	core::drawlist()->fill_rect(t_vec2(0.f, room.min.y - line), t_vec2(ui::size.x, room.min.y), border);
	core::drawlist()->fill_rect(t_vec2(room.min.x - line, room.min.y), t_vec2(room.min.x, ui::size.y), border);
	mira::window::end();

	actions();
	draw_wave();
}
