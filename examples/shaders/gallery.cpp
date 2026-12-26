#include "gallery.h"

#include <shaders/aurora.h>
#include <shaders/burn.h>
#include <shaders/crumble.h>
#include <shaders/dots.h>
#include <shaders/lens.h>
#include <shaders/life.h>
#include <shaders/neon.h>
#include <shaders/relief.h>
#include <shaders/ripple.h>
#include <shaders/shine.h>
#include <shaders/smoke.h>
#include <shaders/spotlight.h>
#include <shaders/stripes.h>
#include <shaders/trail.h>
#include <shaders/water.h>
#include <shaders/wave.h>

// what a shader can do in CelosUI: be the background of the window, fill the widgets and text, draw a picture, bend what's behind it,
// lead from one look of the window to another. the ones on the second page remember what they were a step ago.
// save one of the files in shaders/ while a debug build runs and the window shows the change

using namespace celosia;

static t_rect tile(float height) { // room for a shader as wide as the groupbox
	const t_vec2 min = core::cursor(), size(core::available().x - style::general::padding.x, height * style::scale);
	core::layout(size);
	return t_rect(min, min + size);
}

static void other_theme(const effects::t_fill& shader, float seconds) { // it leads there
	static bool light = false;
	light = !light;
	style::themes::set(light ? style::themes::light : style::themes::dark);
	ui::transition(shader, seconds);
}

static void themes_line() {
	const auto place = [] { return core::in_window(core::last.rect).center() / ui::size; }; // the button's, 0 to 1 across the window
	if (widgets::button("Burn"))
		other_theme(shaders::burn{ .from = place() }, 1.f);
	core::same_line();
	if (widgets::button("Wave"))
		other_theme(shaders::wave{ .from = place() }, 1.f);
	core::same_line();
	if (widgets::button("Crumble"))
		other_theme(shaders::crumble{}, 1.2f);
}

static void widgets_box() {
	render::groupbox::begin("On widgets", "", render::groupbox::four);
	widgets::button("Every button in here");
	{
		style::scoped look(style::fills::button, shaders::stripes{ .width = 8.f }); // up to the end of the scope
		widgets::button("Only this one");
	}
	core::same_line();
	{
		style::scoped look(style::fills::button, shaders::neon{});
		widgets::button("Past its edges");
	}
	static bool on = true;
	static float value = 60.f;
	static int picked = 0;
	const char* const choices[] = { "One", "Two" };
	widgets::toggle("Toggle", &on);
	widgets::slider_float("Slider", &value, 0.f, 100.f, "%.0f");
	widgets::segmented("Choices", &picked, choices, count(choices));
	themes_line();
	render::groupbox::end();
}

static void drawing_box() {
	render::groupbox::begin("Drawn by hand", "", render::groupbox::four);
	const float rounding = 8.f * style::scale;
	t_typeface* const font = style::themes::active.fonts.title.get();
	const t_vec2 pos = core::cursor();
	core::layout(render::text::size("On text", nullptr, font));
	render::text::draw(core::drawlist(), pos, shaders::shine{}, "On text", nullptr, font);
	const t_rect dots = tile(90.f), stripes = tile(50.f);
	effects::draw(core::drawlist(), dots.min, dots.max, shaders::dots{}, { rounding });
	effects::draw(core::drawlist(), stripes.min, stripes.max, shaders::stripes{ .color_a = t_color(255, 176, 64), .color_b = t_color(40, 40, 40), .width = 16.f }, { rounding });
	render::groupbox::end();
}

static void image_box() {
	render::groupbox::begin("With a picture", "", render::groupbox::four);
	const resources::images::t_image& picture = resources::images::get("test");
	const t_vec2 room = core::available();
	const float fit = picture.size.x > 0.f ? smaller(room.x / picture.size.x, room.y / picture.size.y) : 0.f;
	const t_vec2 min = core::cursor();
	core::layout(picture.size * fit);
	effects::draw(core::drawlist(), min, min + picture.size * fit, shaders::ripple{ .image = picture.texture }, { 8.f * style::scale });
	render::groupbox::end();
}

static void glass_box() {
	render::groupbox::begin("Over other things", "", render::groupbox::four);
	const t_rect area = tile(150.f);
	t_drawlist* drawlist = core::drawlist();
	const float line = render::text::size("a").y;
	int n = 0;
	for (float y = area.min.y; y + line < area.max.y; y += line)
		render::text::draw(drawlist, t_vec2(area.min.x, y), style::themes::active.text, n++ % 2 ? "it's bent at the edges of the glass, or by the picture in it" : "a shader can change whatever has been drawn under its shape");
	const t_vec2 half(70.f * style::scale, 45.f * style::scale), left(lerp(area.min.x, area.max.x, 0.25f), area.center().y), right(lerp(area.min.x, area.max.x, 0.75f), left.y);
	effects::draw(drawlist, left - half, left + half, shaders::lens{ .reach = 0.f }, { 24.f * style::scale }); // it only looks inwards
	effects::draw(drawlist, right - half, right + half, shaders::relief{ .image = resources::images::get("test").texture, .reach = 14.f }, { 24.f * style::scale });
	render::groupbox::end();
}

static void water_box() {
	render::groupbox::begin("Water over widgets", "", render::groupbox::four);
	const t_rect room(core::cursor(), core::cursor() + core::available());
	static bool on = true;
	static float value = 40.f;
	static int picked = 1;
	const char* const choices[] = { "Rain", "Calm", "Storm" };
	widgets::button("They work as before");
	widgets::toggle("Toggle", &on);
	widgets::slider_float("Slider", &value, 0.f, 100.f, "%.0f");
	widgets::segmented("Sea", &picked, choices, count(choices));
	effects::draw(core::drawlist(), room.min, room.max, shaders::water{}, { 8.f * style::scale });
	render::groupbox::end();
}

static void filled_box(const char* title, const effects::t_fill& shader) {
	render::groupbox::begin(title, "", render::groupbox::four);
	const t_rect room = tile((core::available().y - style::general::padding.y) / style::scale);
	effects::draw(core::drawlist(), room.min, room.max, shader, { 8.f * style::scale });
	render::groupbox::end();
}

static void smoke_words() { // where the fourth box would be there's only the smoke
	const char* const words = "The smoke is the window's background, stir it";
	const t_vec2 size = render::text::size(words), middle = ui::size * 0.75f;
	render::text::draw(core::drawlist(), floored(middle - size * 0.5f), style::themes::active.text, words);
}

static void pages() { // in the titlebar
	const char* const names[] = { "Shaders", "With a memory" };
	const t_vec2 size(240.f * style::scale, core::frame_height()), at = floored((t_vec2(ui::size.x, style::titlebar::height) - size) * 0.5f);
	const core::t_cell_before before = core::begin_cell(t_rect(at, at + size), true);
	widgets::segmented("###page", &gallery::page, names, count(names));
	core::end_cell(before);
}

void gallery::images() {
	resources::images::add("test", image_data::test, image_data::test_size);
}

void gallery::window() {
	if (page == 0)
		style::fills::window = shaders::aurora{}; // the theme's colors, also after it changes. these could be set once, before the first frame
	else
		style::fills::window = shaders::smoke{};
	style::fills::button = shaders::spotlight{};
	style::fills::accent = shaders::stripes{ .width = 6.f };

	window::begin("gallery", t_vec2(0.f, 0.f), ui::size);
	render::background();
	render::titlebar();
	pages();
	render::groupbox::area(t_rect(t_vec2(0.f, style::titlebar::height), ui::size));
	if (page == 0) {
		widgets_box();
		drawing_box();
		image_box();
		glass_box();
	}
	else {
		water_box();
		filled_box("A comet's tail", shaders::trail{});
		filled_box("The game of life", shaders::life{});
		smoke_words();
	}
	window::end();

	style::fills::window = style::fills::button = style::fills::accent = {};
}
