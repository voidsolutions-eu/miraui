#include "press.h"
#include "glow.h"

#include <algorithm>

using namespace mira;

// specks of ink that form whatever is typed, or the sigil that's on the press. each of them is moved here and drawn again in
// every frame, by one thread and with a handful of draw calls

namespace {
	struct t_speck { t_vec2 pos, speed, goal; float own; }; // own: what tells it from the others, 0 to 1
	enum e_shape { letters, the_sigil, galaxy };
}
static constexpr const char* shape_names[] = { "Words", "Sigil", "Galaxy" };
static constexpr int most = 100000;

static struct {
	std::vector<t_speck> all;
	std::string text = "MIRA", formed;
	int shape = letters, formed_shape = -1;
	uint32_t formed_seed = 0;
	float many = 30000.f;
	t_vec2 formed_size;
	bool formed_mirrored = false;
	std::string told;
	int told_many = 0;
} swarm;
static const ui::t_kept kept(swarm);

static void form(const t_rect& sheet) { // where each of them belongs
	using demo::roll;
	const t_vec2 middle = sheet.center();
	if (swarm.shape == letters) {
		const std::string& text = swarm.text.empty() ? swarm.formed : swarm.text;
		const auto mask = resources::fonts::mask(text, resources::fonts::get("bold", 150.f / style::scale)); // it's only a shape, the specks have the size
		std::vector<int> inside;
		for (int i = 0; i < (int)mask.covered.size(); i++)
			if (mask.covered[i] > 110)
				inside.push_back(i);
		if (inside.empty())
			return;
		const float size = smaller(sheet.width() * 0.9f / mask.width, sheet.height() * 0.7f / mask.height);
		for (t_speck& speck : swarm.all) {
			const int at = inside[(size_t)(roll() * inside.size()) % inside.size()];
			const int across = ui::right_to_left ? mask.width - 1 - at % mask.width : at % mask.width; // letters aren't mirrored with the window
			speck.goal = middle + t_vec2((across + roll() - mask.width * 0.5f) * size, (at / mask.width + roll() - mask.height * 0.5f) * size);
		}
	}
	else if (swarm.shape == the_sigil) { // more of them where a stroke is wide
		const demo::t_sigil& sigil = demo::sigil();
		std::vector<float> until; // the width of all strokes up to there
		until.reserve(sigil.points.size());
		float all = 0.f;
		for (const demo::t_sigil::t_point& point : sigil.points)
			until.push_back(all += point.left + point.right + 0.8f);
		const float margin = 24.f * style::scale;
		const demo::t_print print = demo::fitted(sigil, t_rect(sheet.min + t_vec2(margin, margin), sheet.max - t_vec2(margin, margin)));
		for (t_speck& speck : swarm.all) {
			const size_t at = std::lower_bound(until.begin(), until.end(), roll() * all) - until.begin();
			const demo::t_sigil::t_point& point = sigil.points[smaller(at, sigil.points.size() - 1)];
			speck.goal = print.at + (point.pos + point.side * roll(-point.left, point.right)) * print.size;
		}
	}
	else
		for (t_speck& speck : swarm.all) { // an angle and how far out it is, it goes around from there
			const float out = powf(speck.own, 0.62f);
			const int arm = (int)(roll() * 3.f);
			speck.goal = t_vec2(arm * 2.f * pi / 3.f + out * 4.6f + (roll() + roll() - 1.f) * (0.75f - 0.35f * out), out);
		}
}

static void move(const t_rect& sheet, t_vec2 mouse, bool pulls) {
	const float step = demo::press.step;
	if (step <= 0.f) {
		if (accessibility::less_motion) // they're there at once
			for (t_speck& speck : swarm.all)
				if (swarm.shape != galaxy)
					speck.pos = speck.goal;
		return;
	}
	const float reach = 95.f * style::scale, reach_squared = reach * reach, time = (float)fmod(demo::now(), 6283.18);
	const t_vec2 middle = sheet.center();
	const float across = smaller(sheet.width() * 0.46f, sheet.height() * 0.95f);
	const float slows = expf(-4.2f * step);
	for (t_speck& speck : swarm.all) {
		t_vec2 goal = speck.goal;
		if (swarm.shape == galaxy) {
			const float angle = speck.goal.x + time * 0.16f / (0.25f + speck.goal.y), out = speck.goal.y * across;
			const float x = cosf(angle) * out, y = sinf(angle) * out;
			goal = middle + t_vec2(x * 0.95f + y * 0.2f, y * 0.42f - x * 0.24f);
		}
		const float eager = 9.f + 26.f * speck.own;
		t_vec2 force = (goal - speck.pos) * eager;
		const t_vec2 away = speck.pos - mouse;
		if (const float near_it = length_squared(away); near_it < reach_squared) {
			const float hard = (1.f - near_it / reach_squared) * (pulls ? -9000.f : 14000.f) * style::scale / (sqrtf(near_it) + 6.f);
			force = force + (away + t_vec2(-away.y, away.x) * 0.7f) * hard; // around it too
		}
		speck.speed = (speck.speed + force * step) * slows;
		speck.pos = speck.pos + speck.speed * step;
	}
}

void demo::dust(const t_rect& room) {
	const float scale = style::scale;
	const t_rect sheet(room.min, t_vec2(room.max.x, room.max.y - 132.f * scale));
	const t_vec2 mouse = input::mouse_pos();
	bool hovered = false, held = false;
	const t_id id = core::id("##dust");
	core::set_cursor(sheet.min);
	core::layout(sheet.size());
	if (core::add(sheet, id, core::item_no_focus))
		core::button(sheet, id, &hovered, &held, core::item_no_focus);
	accessibility::item(accessibility::e_role::image, "Dust", { .value = swarm.shape == letters ? swarm.text.c_str() : shape_names[swarm.shape] });

	if (!core::trial) {
		const int many = clamp((int)swarm.many, 1000, most);
		const bool more = many != (int)swarm.all.size();
		while ((int)swarm.all.size() < many) {
			const t_vec2 from = sheet.min + t_vec2(roll(), roll()) * sheet.size();
			swarm.all.push_back({ from, t_vec2(0.f, 0.f), from, roll() });
		}
		swarm.all.resize(many);
		if (more || swarm.formed_mirrored != ui::right_to_left || swarm.formed != swarm.text || swarm.formed_shape != swarm.shape || (swarm.shape == the_sigil && swarm.formed_seed != press.seed) || swarm.formed_size.x != sheet.width() || swarm.formed_size.y != sheet.height()) {
			form(sheet);
			if (!swarm.text.empty())
				swarm.formed = swarm.text;
			swarm.formed_shape = swarm.shape;
			swarm.formed_seed = press.seed;
			swarm.formed_size = sheet.size();
			swarm.formed_mirrored = ui::right_to_left;
		}
		if (hovered && input::mouse_clicks(input::left) == 2) { // all of them fly off
			for (t_speck& speck : swarm.all) {
				const t_vec2 away = speck.pos - mouse;
				speck.speed = speck.speed + away * ((2600.f * scale * (0.3f + speck.own)) / (sqrtf(length_squared(away)) + 40.f * scale));
			}
			shake(mouse);
		}
		move(sheet, hovered || held ? mouse : t_vec2(-FLT_MAX, -FLT_MAX), held);
	}

	const t_rect inked = plate(sheet);
	{
		const float size = 2.1f * scale * lerp(1.5f, 0.8f, swarm.many / most), fast = 1.f / (700.f * scale);
		t_brush brush(core::drawlist());
		for (const t_speck& speck : swarm.all) // the fast ones are hot
			brush.dot(speck.pos, size * (0.7f + 0.8f * speck.own), on_plate(1.f, smaller(sqrtf(length_squared(speck.speed)) * fast, 1.f)));
	}
	print(inked, press.ink, true);
	moves();

	begin_panel("Dust", t_rect(room.min.x, sheet.max.y, room.max.x, room.max.y));
	layout::row({ layout::grow(1.4f), layout::fixed(250.f), layout::grow(1.f) },
		[&] {
			if (widgets::text_box("##text", &swarm.text, { .hint = "Type something", .max_length = 24 }).changed)
				swarm.shape = letters;
			accessibility::name("What they form");
		},
		[&] { widgets::segmented("##shape", &swarm.shape, shape_names, count(shape_names)); },
		[&] { widgets::slider_float("##many", &swarm.many, 1000.f, (float)most, ""); accessibility::name("How many"); });
	if (const int many = (int)swarm.all.size(); swarm.told_many != many) {
		swarm.told_many = many;
		char text[200];
		snprintf(text, sizeof(text), "%d,%03d specks of ink, each one moved and drawn again in every frame. The mouse scares them, holding it down pulls them in, and a double click blows them apart.", many / 1000, many % 1000);
		swarm.told = text;
	}
	core::layout(t_vec2(0.f, 2.f * scale));
	faint(swarm.told.c_str());
	end_panel();
}
