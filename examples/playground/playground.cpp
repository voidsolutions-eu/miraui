#include "playground.h"
#include <ui/ui.h>
#include <ui/system/settings.h>
#include <shaders/yours.h>

#include <chrono>

// a shader is written on the left, and a moment after the last key everything on the right is drawn with it. its parameters have sliders
// there. that's done by effects::rewrite() and miraui_add_shader_compiler() in cmake, an app of yours can have it too

using namespace mira;
using shaders::yours;

namespace {
	struct t_sample {
		const char* name;
		const char* code;
		std::string now = code; // what the user made of it
	};
}
static t_sample samples[] = {
#include <samples.inc>
};
static int picked = 0;
static double due = 0.0;       // when the code is compiled, in ui::time
static float took = 0.f;       // milliseconds
static std::string untried;    // code that wasn't drawn for a second yet
static double since = DBL_MAX; // when that began, in ui::time
static effects::t_mistake mistake;
static effects::t_fill fill = yours{}; // with the values the user gave it
static bool behind = false;            // it's the window's background as well

static void compile() { // a moment after the last key
	if (due > ui::time) {
		if (due < DBL_MAX)
			ui::animate_in((float)(due - ui::time));
		return;
	}
	due = DBL_MAX;
	const auto start = std::chrono::steady_clock::now();
	if (effects::rewrite(yours::shader, samples[picked].now, &mistake)) // it's drawn with that from the next frame on
		untried = samples[picked].now, since = ui::time, variables::save();
	took = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
}

// one that never ends stops the graphics card, and not every browser gives it back to the page. it must not be drawn again right away
// when the app starts the next time, so which one it was is kept until it was there for a second
static void try_it() {
	static bool starts = true;
	if (std::exchange(starts, false) && !untried.empty() && untried == samples[picked].now)
		mistake.text = "the graphics card didn't get done with it the last time", due = DBL_MAX;
	if (!effects::mistakes.empty()) // it's drawn with the code from before again
		mistake = effects::mistakes[0], since = DBL_MAX;
	if (since == DBL_MAX)
		return;
	ui::redraw(), ui::animate(); // as often as the graphics card can
	if (ui::time > since + 1.0)
		untried.clear(), since = DBL_MAX;
}

static std::vector<unsigned char> hills() { // a picture for shaders that want one: the sun goes down behind them
	std::vector<unsigned char> pixels;
	for (int y = 0; y < 200; y++)
		for (int x = 0; x < 320; x++) {
			const float u = x / 200.f, v = y / 200.f, sun = saturate((0.14f - hypotf(u - 1.05f, v - 0.42f)) * 60.f);
			t_color color = lerp(t_color(70, 60, 130), t_color(255, 150, 90), smaller(v * 1.8f, 1.f));
			color = lerp(color, t_color(255, 240, 200), sun);
			for (int i = 0; i < 4; i++) // the nearer, the darker
				if (v > 0.47f + i * 0.12f + 0.05f * sinf(u * (6.f - i) + i * 2.f) + 0.015f * sinf(u * 17.f + i * 5.f))
					color = lerp(t_color(200, 95, 110), t_color(25, 20, 50), i / 3.f);
			for (const float part : { color.value.x, color.value.y, color.value.z, 1.f })
				pixels.push_back((unsigned char)(part * 255.f));
		}
	return pixels;
}

static void give_picture() { // to a shader that has none yet
	static const t_texture picture = platform::create_texture(320, 200, hills);
	for (const effects::t_parameter& parameter : yours::shader.parameters)
		if (t_texture* const its = (t_texture*)(fill.look + parameter.at); parameter.type == effects::parameter_image && !*its)
			*its = picture, effects::look_changed(fill);
}

static void usual_values() {
	fill = effects::t_fill(yours::shader);
}

static void status() { // under the code
	if (mistake.text.empty()) {
		char value[16];
		snprintf(value, sizeof(value), "%.1f ms", took);
		widgets::fold("Compiled###status", { .state = widgets::fold_done, .value = value });
		return;
	}
	const std::string where = mistake.line > 0 ? "Line " + std::to_string(mistake.line) : "A mistake";
	widgets::fold((where + "###status").c_str(), { .state = widgets::fold_failed, .about = mistake.text.c_str() });
	widgets::tooltip(mistake.text.c_str()); // all of it
}

static void code() {
	t_sample& sample = samples[picked];
	render::groupbox::begin("Code");
	layout::column({ layout::fit(), layout::grow(), layout::fit() }, [] {
		layout::row({ layout::grow(), layout::fit() }, [] {
			const char* names[count(samples)];
			for (int i = 0; i < count(samples); i++)
				names[i] = samples[i].name;
			if (widgets::combo("##which", &picked, names, count(names)))
				due = 0.0, usual_values();
			accessibility::name("Shader");
		}, [] {
			if (widgets::button("Start over"))
				variables::reset(samples[picked].name), due = 0.0, usual_values();
		});
	}, [&] {
		if (widgets::code_area((std::string("##") + sample.name).c_str(), &sample.now, 0, { .numbers = true, .marked = mistake.line }))
			due = ui::time + 0.25;
		accessibility::name("Code");
	}, status);
	render::groupbox::end();
}

static void large_button() {
	if (yours::shader.uses & effects::uses_backdrop) { // it changes what's under it
		const t_rect room(core::cursor(), core::cursor() + core::available());
		const char* const text = "A shader can change whatever has been drawn under its shape";
		const t_vec2 size = render::text::size(text);
		effects::background(core::drawlist(), room.min, room.max, style::tones::frame, style::tones::accent, style::tones::accent_end, style::general::rounding * style::scale);
		for (float y = room.min.y + size.y * 0.5f; y + size.y < room.max.y; y += size.y * 1.5f)
			render::text::draw(core::drawlist(), floored(t_vec2(room.center().x - size.x * 0.5f, y)), style::themes::active.text, text);
	}
	widgets::button("##large", t_vec2(-FLT_MIN, -FLT_MIN));
	accessibility::name("A large button");
}

static void large_text() {
	t_typeface* const font = resources::fonts::get("bold", 64.f);
	const t_vec2 pos = core::cursor();
	core::layout(render::text::size("Text", nullptr, font));
	render::text::draw(core::drawlist(), pos, fill, "Text", nullptr, font);
}

static void preview() { // each widget in here is drawn with the shader
	static float corners = 8.f;
	static int theme = 0;
	const char* const themes[] = { "Dark", "Light" };
	render::groupbox::begin("On widgets");
	const style::scoped button(style::fills::button, fill), accent(style::fills::accent, fill);
	const style::scoped rounding(style::general::rounding, (int)corners);
	layout::column({ layout::grow(1.f, 60.f), layout::fit() }, large_button, [&] {
		layout::row({ layout::grow(), layout::grow(), layout::fit() }, [&] {
			if (widgets::button("Usual values", t_vec2(-FLT_MIN, 0.f)))
				usual_values();
			if (widgets::segmented("Theme", &theme, themes, count(themes)))
				style::themes::set(theme == 0 ? style::themes::dark : style::themes::light);
		}, [&] {
			widgets::toggle("The window too", &behind);
			widgets::slider_float("Corners", &corners, 0.f, 17.f, "%.0f");
		}, large_text);
	});
	render::groupbox::end();
}

static void range_of(const effects::t_parameter& parameter, float* from, float* to) { // of its slider: "0 to 1" in its comment, or by what it is without being changed
	for (const char* at = parameter.comment; *at; at++)
		if (sscanf(at, "%f to %f", from, to) == 2 && *from < *to)
			return;
	static effects::t_fill usual;
	if (!usual || usual.version != yours::shader.reloaded)
		usual = effects::up_to_date(effects::t_fill(yours::shader));
	const float most = fabsf((float)atof(effects::value(usual, parameter.name).c_str())) * 3.f;
	*to = most > 0.f ? most : 1.f, *from = 0.f;
}

static void parameter_row(const effects::t_parameter& parameter) { // what the slider changes is in the fill, the way the shader gets it
	void* const at = fill.look + parameter.at;
	float from = 0.f, to = 1.f;
	bool changed = false;
	switch (parameter.type) {
		case effects::parameter_float:
		case effects::parameter_pixels:
			range_of(parameter, &from, &to);
			changed = widgets::slider_float(parameter.name, (float*)at, from, to, to <= 0.1f ? "%.4f" : to <= 1.f ? "%.3f" : to <= 20.f ? "%.2f" : "%.0f");
			break;
		case effects::parameter_int: changed = widgets::number(parameter.name, (int*)at); break;
		case effects::parameter_bool: changed = widgets::toggle(parameter.name, (bool*)at); break;
		case effects::parameter_color: {
			t_vec4 color = ((effects::t_tint*)at)->get(); // it may be one of the theme's
			if ((changed = widgets::color_edit(parameter.name, &color.x)))
				*(effects::t_tint*)at = color;
			break;
		}
		default: return;
	}
	if (*parameter.comment)
		widgets::tooltip(parameter.comment);
	if (changed)
		effects::look_changed(fill);
}

static void parameters() {
	std::vector<effects::t_parameter> all;
	for (const effects::t_parameter& parameter : yours::shader.parameters) {
		const std::string_view name = parameter.name;
		if ((name != "fps" && name != "reach") || samples[picked].now.find(name) != std::string::npos) // these two have all shaders, also when they don't say so
			all.push_back(parameter);
	}
	render::groupbox::begin("Parameters");
	layout::grid(200.f, (int)all.size(), [&](int i) { parameter_row(all[i]); });
	const std::string file = samples[picked].name;
	widgets::code("app.cpp", "style::fills::button = shaders::" + file.substr(0, file.find('.')) + effects::as_code(fill).substr(strlen("shaders::yours")) + ";");
	render::groupbox::end();
}

void playground() {
	static float side = 540.f, below = 300.f;
	for (t_sample& sample : samples)
		variables::keep(sample.name, &sample.now); // the next time it's there again
	variables::keep("picked", &picked);
	variables::keep("untried", &untried);
	variables::keep("side", &side);
	variables::keep("below", &below);

	fill = effects::up_to_date(fill); // the code may have other parameters than it had
	give_picture();
	style::fills::window = behind ? fill : effects::t_fill();
	window::begin();
	layout::row({ layout::resizable(&side, 260.f), layout::grow(1.f, 260.f) }, code, [] {
		layout::column({ layout::grow(1.f, 160.f), layout::resizable(&below, 100.f) }, preview, parameters);
	});
	window::end();
	try_it();
	compile();
}
