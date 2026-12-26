#include "press.h"
#include "glow.h"
#include "shader_text.h"

#include <shaders/cells.h>
#include <shaders/fire.h>
#include <shaders/foil.h>
#include <shaders/hole.h>
#include <shaders/horizon.h>
#include <shaders/rain.h>
#include <shaders/silk.h>
#include <shaders/halftone.h>
#include <shaders/sheet.h>

using namespace celosia;

// shaders next to all of the code they're made of. their sliders come from the shaders themselves, and every one of them can be
// worn by the widgets

namespace {
	struct t_exhibit {
		const char* name, * about;
		effects::t_fill fill;
		std::string_view code; // what's in the file
		enum { nothing, letters, city } behind = nothing; // what it's in front of, for those that bend that
	};
	enum e_wear { on_buttons, on_titles, on_accent, on_window, wear_count };
	struct t_slider { std::string name; float from = 0.f, to = 0.f, value = 0.f; };
}
static constexpr const char* wear_names[] = { "Buttons", "Titles", "Whatever is on", "The window" };

static std::vector<t_exhibit> make() {
	using namespace demo::shader_text;
	return {
		{ "Fire", "Noise that bends noise, and rises. The mouse parts them.", shaders::fire{}, fire },
		{ "Silk", "Sines that bend each other, lit from the side.", shaders::silk{}, silk },
		{ "Foil", "A trading card, a rare one. Move the mouse over it.", shaders::foil{}, foil },
		{ "Black hole", "Bends what's really drawn behind it, and follows the mouse.", shaders::hole{}, hole, t_exhibit::letters },
		{ "Cells", "They sleep until somebody comes close.", shaders::cells{}, cells },
		{ "Horizon", "It's always 1986 somewhere.", shaders::horizon{}, horizon },
		{ "Rain", "Every drop is a lens with the picture upside down in it.", shaders::rain{}, rain, t_exhibit::city },
		{ "Paper", "What everything in this window lies on.", shaders::sheet{ .clouds = 2.f }, sheet },
	};
}

static struct {
	std::vector<t_exhibit> all = make();
	int open = 0;
	int worn[wear_count] = { -1, -1, -1, -1 };
	std::vector<t_slider> sliders;
	int sliders_of = -1;
	std::string as_code;
	bool printed = true; // through another shader, that makes ink of them
	float dots = 2.f;
} museum;
static const ui::t_kept kept(museum);

static void read_sliders() { // the comment behind a parameter says how far it goes: "0 to 2"
	const t_exhibit& it = museum.all[museum.open];
	museum.sliders_of = museum.open;
	museum.sliders.clear();
	for (size_t at = it.code.find("\nparameter("); at != it.code.npos; at = it.code.find("\nparameter(", at + 1)) {
		const std::string line(it.code.substr(at + 1, it.code.find('\n', at + 1) - at - 1));
		const size_t name = line.find(", ") + 2, comment = line.find("//");
		if (comment == line.npos)
			continue;
		t_slider slider;
		slider.name = line.substr(name, line.find(',', name) - name);
		for (size_t i = comment; i < line.size() && slider.from == slider.to; i++)
			if (sscanf(line.c_str() + i, " %f to %f", &slider.from, &slider.to) != 2)
				slider.from = slider.to = 0.f;
		slider.value = (float)atof(effects::value(it.fill, slider.name).c_str());
		if (slider.from < slider.to)
			museum.sliders.push_back(slider);
	}
	museum.as_code = effects::as_code(it.fill);
}

void demo::wear() { // every frame before the widgets, what each of them has on
	effects::t_fill* const parts[wear_count] = { &style::fills::button, &style::fills::title, &style::fills::accent, &style::fills::window };
	for (int i = 0; i < wear_count; i++)
		if (museum.worn[i] >= 0)
			*parts[i] = museum.all[museum.worn[i]].fill;
		else if (i != on_window) // that has one of its own
			*parts[i] = {};
}

void demo::undress() {
	for (int& worn : museum.worn)
		worn = -1;
}

static void show(t_exhibit& it, const t_rect& at, bool large) {
	const t_rect rect(rounded(at.min.x), rounded(at.min.y), rounded(at.max.x), rounded(at.max.y));
	t_drawlist* const drawlist = core::drawlist();
	const t_vec4 low = effects::theme::accent().value, high = effects::theme::accent_end().value;
	const float size = rect.height();
	if (it.behind != t_exhibit::nothing) {
		drawlist->fill_rect(rect.min, rect.max, rgba(10, 10, 12, 255));
		drawlist->push_clip(rect.min, rect.max, true);
	}
	if (it.behind == t_exhibit::letters && large) {
		t_typeface* const font = resources::fonts::get("bold", 96.f);
		const float line = font->size * 0.92f;
		const char* const words[] = { "NOTHING", "ESCAPES", "A GOOD", "SHADER" };
		for (int i = 0; i < 8 && line * i < size; i++) {
			const float wide = font->measure(words[i % 4]).x;
			drawlist->text(t_vec2(rect.center().x - wide * 0.5f, rect.min.y + line * i), t_color(lerp(t_vec4(0.95f, 0.93f, 0.88f, 1.f), i & 1 ? low : high, 0.5f)), words[i % 4], nullptr, { .font = font });
		}
	}
	else if (it.behind == t_exhibit::letters)
		for (int i = 0; i < 6; i++)
			drawlist->fill_rect(t_vec2(rect.min.x, rect.min.y + size * i / 6.f), t_vec2(rect.max.x, rect.min.y + size * (i + 0.5f) / 6.f), t_color(lerp(low, high, i / 5.f)));
	else if (it.behind == t_exhibit::city) { // its lights at night, out of focus
		const auto lights = [&](const auto& light) {
			for (int i = 0; i < 46; i++) {
				const auto dice = [&](float by) { const float at = i * by; return at - floorf(at); };
				const float up = dice(0.7548777f), round = size * (0.03f + 0.06f * dice(0.3819f)) * (0.6f + up);
				t_vec4 color = lerp(lerp(low, high, dice(0.271f)), t_vec4(1.f, 0.85f, 0.6f, 1.f), dice(0.913f) * 0.6f);
				color.w = 0.45f + 0.35f * dice(0.137f);
				light(t_vec2(lerp(rect.min.x, rect.max.x, dice(0.5698403f)), lerp(rect.min.y, rect.max.y, 0.12f + 0.8f * up)), round, color);
			}
		};
		{
			demo::t_brush brush(drawlist);
			lights([&](const t_vec2& at, float round, t_vec4 color) { color.w *= 0.4f, brush.dot(at, round * 2.6f, t_color(color)); });
		}
		lights([&](const t_vec2& at, float round, const t_vec4& color) { drawlist->fill_circle(at, round * 0.8f, t_color(color)); });
	}
	if (it.behind != t_exhibit::nothing)
		drawlist->pop_clip();
	effects::t_fill fill = it.fill;
	if (!large) // often enough for something small
		fill.fps = 30.f, effects::set_value(fill, "fps", "30");
	if (!large && it.behind == t_exhibit::city)
		effects::set_value(fill, "drops", "20");
	effects::draw(drawlist, rect.min, rect.max, fill, { .color = effects::theme::background });
	if (museum.printed && it.name != std::string_view("Paper"))
		effects::draw(drawlist, rect.min, rect.max, shaders::halftone{ .dots = large ? museum.dots : 1.f, .reach = 0.f });
}

void demo::exhibits(const t_rect& room) {
	const float scale = style::scale, wide = clamp(room.width() * 0.42f, 330.f * scale, 460.f * scale), line = larger(1.f, rounded(scale));
	t_exhibit& it = museum.all[museum.open];
	constexpr int columns = 4;
	const float card = 84.f * scale, each = (room.width() - wide) / columns;

	// the large one, a real widget so the mouse and readers know it
	const t_rect stage(room.min, t_vec2(room.max.x - wide, room.max.y - card * 2.f));
	if (core::add(stage, 0))
		show(it, stage, true);
	accessibility::item(accessibility::e_role::image, it.name, { .help = it.about });

	for (int i = 0; i < (int)museum.all.size(); i++) { // a contact sheet of all of them
		const t_vec2 from(room.min.x + each * (i % columns), stage.max.y + card * (i / columns));
		const t_rect rect(from, from + t_vec2(each, card));
		const t_id id = core::id(museum.all[i].name);
		const bool visible = core::add(rect, id);
		accessibility::item(accessibility::e_role::button, museum.all[i].name, { .state = museum.open == i ? accessibility::state_picked : 0u });
		if (!visible)
			continue;
		bool hovered = false, held = false;
		if (core::button(rect, id, &hovered, &held))
			museum.open = i;
		const float over = animations::set(animations::key("over", id), hovered || museum.open == i ? 1.f : 0.f, 14.f);
		show(museum.all[i], rect, false);
		t_drawlist* const drawlist = core::drawlist();
		drawlist->rect(rect.min - t_vec2(line, line), rect.max, style::tones::text, 0.f, line);
		const char* const name = museum.all[i].name;
		const t_vec2 tag = core::font()->measure(name) + t_vec2(14.f, 6.f) * scale, at(rect.min.x, rect.max.y - tag.y); // its name on a label
		const style::t_tone paper = style::tones::background, ink = style::tones::text;
		drawlist->fill_rect(at, at + tag - t_vec2(0.f, line), paper.mix(ink, over));
		drawlist->text(at + t_vec2(7.f, 3.f) * scale, ink.mix(paper, over), name);
	}
	moves();

	if (museum.sliders_of != museum.open)
		read_sliders();
	begin_panel("The shader", t_rect(room.max.x - wide, room.min.y, room.max.x, room.max.y));
	heading(it.name, 26.f);
	faint(it.about);
	core::layout(t_vec2(0.f, 2.f * scale));
	widgets::toggle("Print it", &museum.printed);
	widgets::tooltip("Another shader reads what this one drew, and makes ink of it");
	if (museum.printed)
		widgets::slider_float("dot size", &museum.dots, 1.f, 8.f, "%.0f");
	core::layout(t_vec2(0.f, 4.f * scale));
	core::push_id(museum.open);
	bool changed = false;
	for (t_slider& slider : museum.sliders)
		if (widgets::slider_float(slider.name.c_str(), &slider.value, slider.from, slider.to, slider.to > 20.f ? "%.0f" : "%.2f")) {
			char text[32];
			snprintf(text, sizeof(text), "%.3f", slider.value);
			effects::set_value(it.fill, slider.name, text);
			changed = true;
		}
	if (changed)
		museum.as_code = effects::as_code(it.fill);
	core::layout(t_vec2(0.f, 4.f * scale));

	widgets::text("Put it on");
	layout::flow(wear_count, [&](int i) {
		bool on = museum.worn[i] == museum.open;
		if (widgets::checkbox(wear_names[i], &on))
			museum.worn[i] = on ? museum.open : -1;
	});
	core::layout(t_vec2(0.f, 4.f * scale));
	widgets::text("This draws it");
	widgets::code("##call", museum.as_code, { .language = "cpp" });
	widgets::text("And this is all of it");
	widgets::code("##code", it.code, { .language = "hlsl" });
	core::pop_id();
	end_panel();
}
