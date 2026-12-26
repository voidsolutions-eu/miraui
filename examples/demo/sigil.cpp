#include "sigil.h"

#include <algorithm>

using namespace celosia;
using demo::t_sigil;

namespace {
	struct t_dice { // the same numbers everywhere. only one roll in an expression, or compilers disagree which one comes first
		uint32_t state;
		float roll() {
			state += 0x6D2B79F5u;
			uint32_t t = state;
			t = (t ^ t >> 15) * (t | 1u);
			t ^= t + (t ^ t >> 7) * (t | 61u);
			return (float)((t ^ t >> 14) >> 8) * (1.f / 16777216.f);
		}
		float roll(float from, float to) { return from + (to - from) * roll(); }
		int whole(int from, int to) { return from + (int)(roll() * (to - from + 1)); } // to is one of them
		bool chance(float of) { return roll() < of; }
		float sign() { return chance(0.5f) ? -1.f : 1.f; }
	};

	enum e_shape { blade, spike, needle }; // a belly with a point at both ends, a heavy root that gets thin, a hairline
	struct t_teeth { int count = 0; float side = 1.f, deep = 0.f, from = 0.f; bool back = false; };
	struct t_pen { // how a stroke goes. the longest ones have most of it
		t_vec2 pos;
		float angle = 0.f, bend = 0.f, length = 100.f, width = 4.f;
		e_shape shape = spike;
		bool root = false;        // it comes out of something, so it doesn't begin with a point
		float root_width = 0.7f, peak = 0.35f, taper = -1.f, uneven = 0.f, wobble = 0.0004f;
		t_teeth teeth;
		bool hook = false, kink = false, fork = false;
		int echoes = 0;           // hairlines next to it
		float echo_gap = 5.f, echo_width = 0.7f;
		float micro = 0.f, barbs = 0.f; // a fine thorn every that many units, and pairs of them
		int depth = 0;            // thorns that have thorns
		float gap = 90.f, outward = 0.8f;
		float unit = 1.f;
		float born = 0.f, speed = 650.f, tip = 0.f;
	};
}
static constexpr float pen_step = 2.6f;

static float width_at(const t_pen& pen, float at) {
	const float taper = pen.taper >= 0.f ? pen.taper : pen.shape == blade ? 1.25f : pen.shape == spike ? 1.7f : 1.f;
	if (pen.shape == blade) {
		const float from = pen.root ? pen.root_width : 0.f;
		return at < pen.peak ? from + (1.f - from) * powf(at / pen.peak, 0.55f) : powf((1.f - at) / (1.f - pen.peak), taper);
	}
	const float rise = pen.root ? 1.f : smaller(1.f, at / (pen.shape == spike ? 0.06f : 0.13f));
	return sqrtf(rise) * powf(1.f - at, taper);
}

// a walk that turns as it goes, with a width of its own on each side, and then what grows from it
static void draw_stroke(t_dice& dice, t_sigil& sigil, const t_pen& pen) {
	const int steps = larger(2, (int)ceilf(pen.length / pen_step)), first = (int)sigil.points.size();
	const float step = pen.length / steps, turns = pen.bend >= 0.f ? 1.f : -1.f, convex = -turns;
	const float hook_from = pen.hook ? dice.roll(0.55f, 0.85f) : 2.f;
	const float coil = pen.hook ? turns / (dice.roll(3.f, 13.f) * sqrtf(larger(0.4f, pen.length / 180.f))) : 0.f;
	const float kink_at = pen.kink ? dice.roll(0.3f, 0.7f) : 2.f;
	const float kink_way = pen.kink ? dice.sign() : 0.f, kink = pen.kink ? kink_way * dice.roll(0.35f, 0.85f) : 0.f;
	bool kinked = false;
	t_vec2 pos = pen.pos;
	float angle = pen.angle, bend = pen.bend;
	std::vector<float> angles(steps + 1);
	for (int i = 0; i <= steps; i++) {
		const float at = (float)i / steps, wide = width_at(pen, at);
		float left = pen.width * wide * (1.f + pen.uneven), right = pen.width * wide * (1.f - pen.uneven);
		if (pen.teeth.count && at > 0.12f && at < 0.84f) {
			const float along = fmodf(at * pen.teeth.count + pen.teeth.from, 1.f);
			(pen.teeth.side < 0.f ? left : right) += pen.teeth.deep * powf(pen.teeth.back ? 1.f - along : along, 2.6f) * powf(wide, 0.4f);
		}
		sigil.points.push_back({ pos, {}, left, right, pen.born + at * pen.length / pen.speed, lerp(pen.tip, 1.f, at) });
		angles[i] = angle;
		float turn = bend;
		if (at > hook_from) {
			const float far_in = (at - hook_from) / (1.f - hook_from);
			turn += (coil - bend) * far_in * far_in;
		}
		angle += turn * step;
		if (!kinked && at >= kink_at)
			angle += kink, kinked = true;
		bend += (pen.bend - bend) * 0.03f + (dice.roll() - 0.5f) * pen.wobble * step;
		pos = pos + t_vec2(cosf(angle), sinf(angle)) * step;
	}
	sigil.strokes.push_back({ first, steps + 1, {} });

	const auto point = [&](int i) { return sigil.points[first + i]; }; // a copy, there are more of them in a moment
	const auto side_of = [&](int i) { return t_vec2(-sinf(angles[i]), cosf(angles[i])); };
	const auto from_point = [&](int i) { return t_pen{ .pos = point(i).pos, .root = true, .unit = pen.unit, .born = point(i).born, .speed = pen.speed, .tip = point(i).tip }; };

	for (int echo = 0; echo < pen.echoes; echo++) { // alongside, further away in the middle
		const float way = pen.echoes > 1 ? echo * 2.f - 1.f : dice.sign();
		const int from = (int)roundf(dice.roll(0.06f, 0.2f) * steps), to = (int)roundf(dice.roll(0.62f, 0.92f) * steps), many = to - from + 1;
		if (many < 4)
			continue;
		const int begin = (int)sigil.points.size();
		for (int i = 0; i < many; i++) {
			const t_sigil::t_point of = point(from + i);
			const float swell = sinf(pi * i / (many - 1)), wide = pen.echo_width * powf(larger(swell, 0.f), 0.6f);
			const float away = (way > 0.f ? of.right : of.left) + pen.echo_gap * (0.5f + 0.9f * swell);
			sigil.points.push_back({ of.pos + side_of(from + i) * (away * way), {}, wide, wide, of.born + 0.12f, of.tip });
		}
		sigil.strokes.push_back({ begin, many, {} });
	}
	if (pen.micro > 0.f)
		for (int i = (int)roundf(pen.length / pen.micro); i > 0; i--) {
			const int at = (int)roundf(dice.roll(0.1f, 0.85f) * steps);
			const float wide = convex > 0.f ? point(at).right : point(at).left;
			if (wide < 1.2f)
				continue;
			t_pen thorn = from_point(at);
			thorn.length = dice.roll(3.f, 10.f) * pen.unit;
			thorn.pos = thorn.pos + side_of(at) * (convex * wide * 0.6f);
			thorn.angle = angles[at] + convex * dice.roll(0.45f, 0.95f);
			thorn.bend = -convex * 0.8f / thorn.length;
			thorn.width = larger(0.55f, 0.75f * pen.unit);
			thorn.taper = 1.2f, thorn.wobble = 0.f;
			draw_stroke(dice, sigil, thorn);
		}
	if (pen.depth > 0) // claws that curve back, mostly on the outside
		for (int i = (int)roundf(pen.length / pen.gap * dice.roll(0.7f, 1.6f)); i > 0; i--) {
			const int at = (int)roundf(dice.roll(0.15f, 0.8f) * steps);
			const float way = dice.chance(pen.outward) ? convex : -convex, wide = way > 0.f ? point(at).right : point(at).left;
			t_pen thorn = from_point(at);
			thorn.length = pen.length * dice.roll(0.18f, 0.48f);
			if (thorn.length < 6.f)
				continue;
			thorn.bend = -way * dice.roll(0.6f, 2.f) / thorn.length;
			thorn.angle = angles[at] + way * dice.roll(0.4f, 1.15f);
			thorn.shape = dice.chance(0.45f) ? blade : spike;
			thorn.width = larger(0.7f, wide * (thorn.shape == blade ? 1.25f : 1.1f));
			thorn.root_width = 0.85f;
			thorn.peak = dice.roll(0.2f, 0.4f);
			thorn.uneven = way * dice.roll(0.15f, 0.5f);
			thorn.taper = thorn.shape == blade ? 1.3f : dice.roll(1.5f, 2.1f);
			thorn.depth = pen.depth - 1, thorn.gap = pen.gap * 0.8f, thorn.speed = pen.speed * 0.8f, thorn.wobble = pen.wobble;
			thorn.hook = dice.chance(0.3f), thorn.kink = dice.chance(0.2f);
			draw_stroke(dice, sigil, thorn);
		}
	if (pen.fork) {
		const int at = steps - larger(2, (int)roundf(steps * 0.14f));
		const float length = pen.length * dice.roll(0.1f, 0.2f);
		for (const float way : { -1.f, 1.f }) {
			t_pen prong = from_point(at);
			prong.length = length, prong.bend = -way * 0.5f / length, prong.angle = angles[at] + way * dice.roll(0.25f, 0.6f);
			prong.width = larger(0.6f, (point(at).left + point(at).right) * 0.45f);
			prong.taper = 1.4f, prong.wobble = 0.f;
			draw_stroke(dice, sigil, prong);
		}
	}
	if (pen.barbs > 0.f)
		for (int i = (int)roundf(pen.length / pen.barbs); i > 0; i--) {
			const int at = (int)roundf(dice.roll(0.08f, 0.88f) * steps);
			const float length = dice.roll(4.f, 14.f) * pen.unit;
			for (const float way : { -1.f, 1.f }) {
				if (!dice.chance(0.8f))
					continue;
				t_pen barb = from_point(at);
				barb.length = length, barb.bend = -way * 0.6f / length, barb.angle = angles[at] + way * dice.roll(0.45f, 0.95f);
				barb.width = larger(0.6f, (way > 0.f ? point(at).right : point(at).left) * 1.3f);
				barb.taper = 1.3f, barb.wobble = 0.f;
				draw_stroke(dice, sigil, barb);
			}
		}
}

static void draw_axis(t_dice& dice, t_sigil& sigil, float size, float unit, float speed) {
	for (const float way : { -1.f, 1.f })
		draw_stroke(dice, sigil, { .pos = t_vec2(0.f, -size * 0.04f), .angle = way * pi * 0.5f, .length = size * (way < 0.f ? dice.roll(0.4f, 0.54f) : dice.roll(0.46f, 0.6f)), .width = 6.f * unit,
			.shape = spike, .root = true, .taper = 1.5f, .wobble = 0.f, .speed = speed });
}

// what's on the right of the axis. the left one is another one of these, mirrored: they balance without being the same
static void draw_half(t_dice& dice, t_sigil& sigil, const demo::t_traits& of, bool second, float size, float unit, float speed, float born) {
	const float heavy = 8.5f * unit, up = -pi * 0.5f, hairline = 0.6f * larger(1.f, unit);
	const auto half = [&](int count) { return second ? count / 2 : count - count / 2; };
	{ // the lens around the middle
		t_pen pen{ .shape = blade, .peak = 0.45f, .uneven = 0.45f, .echo_gap = 5.f * unit, .echo_width = hairline, .unit = unit, .born = born + 0.15f, .speed = speed * 0.7f, .tip = 0.1f };
		pen.length = size * dice.roll(0.24f, 0.36f);
		pen.pos = t_vec2(0.f, -size * dice.roll(0.1f, 0.16f));
		pen.angle = -up - dice.roll(0.8f, 1.2f);
		pen.bend = dice.roll(1.6f, 2.5f) / pen.length;
		pen.width = heavy * dice.roll(0.6f, 0.95f);
		pen.fork = dice.chance(0.3f);
		pen.echoes = dice.chance(0.7f) ? 1 : 0;
		draw_stroke(dice, sigil, pen);
	}
	{ // the crossguard
		t_pen pen{ .shape = blade, .root = true, .root_width = 0.5f, .peak = 0.3f, .uneven = -0.2f, .echo_gap = 6.f * unit, .echo_width = hairline, .micro = size * 0.035f, .depth = 1, .gap = size * 0.12f, .unit = unit, .born = born + 0.3f, .speed = speed * 0.8f, .tip = 0.05f };
		pen.length = size * dice.roll(0.2f, 0.34f);
		pen.pos = t_vec2(0.f, -size * dice.roll(0.2f, 0.3f));
		pen.angle = -dice.roll(0.f, 0.4f);
		pen.bend = -dice.roll(0.6f, 1.9f) / pen.length;
		pen.width = heavy * dice.roll(0.8f, 1.25f);
		pen.teeth = { .count = dice.whole(4, 8), .side = -1.f, .deep = dice.roll(4.f, 10.f) * unit, .from = dice.roll(), .back = dice.chance(0.5f) };
		pen.hook = dice.chance(0.6f);
		pen.fork = dice.chance(0.4f);
		pen.echoes = dice.chance(0.5f) ? 1 : 0;
		draw_stroke(dice, sigil, pen);
	}
	for (int i = 0; i < half(of.claws); i++) {
		t_pen pen{ .shape = blade, .root = true, .root_width = 0.45f, .echo_width = hairline, .gap = size * 0.09f, .outward = 0.85f, .unit = unit, .born = born + 0.4f + i * 0.3f, .speed = speed };
		pen.pos = t_vec2(0.f, size * dice.roll(-0.18f, 0.38f));
		pen.length = size * dice.roll(0.25f, 0.63f);
		const float way = dice.sign();
		pen.bend = way * dice.roll(1.6f, 3.4f) / pen.length;
		pen.angle = up + dice.roll(0.4f, pi - 0.4f);
		pen.width = heavy * dice.roll(0.9f, 1.5f);
		pen.peak = dice.roll(0.2f, 0.45f);
		pen.uneven = way * dice.roll(0.2f, 0.55f);
		pen.taper = dice.roll(1.1f, 1.5f);
		if (dice.chance(0.5f))
			pen.teeth = { .count = dice.whole(4, 9), .side = -way, .deep = dice.roll(4.f, 10.f) * unit, .from = dice.roll(), .back = dice.chance(0.6f) };
		pen.hook = dice.chance(0.75f);
		pen.fork = dice.chance(0.3f);
		pen.kink = dice.chance(0.25f);
		pen.depth = dice.chance(0.4f) ? 2 : 1;
		pen.echoes = dice.chance(0.65f) ? dice.whole(1, 2) : 0;
		pen.echo_gap = dice.roll(4.f, 9.f) * unit;
		pen.micro = dice.chance(0.6f) ? size * 0.03f : 0.f;
		draw_stroke(dice, sigil, pen);
	}
	for (int i = dice.whole(2, 4); i > 0; i--) { // short ones along the axis, to its ends
		t_pen pen{ .shape = blade, .root = true, .root_width = 0.5f, .peak = 0.25f, .echo_gap = 4.f * unit, .echo_width = hairline, .unit = unit, .speed = speed * 0.7f, .tip = 0.1f };
		pen.pos = t_vec2(0.f, size * dice.roll(-0.4f, 0.45f));
		const float way = pen.pos.y < 0.f ? -1.f : 1.f;
		pen.length = size * dice.roll(0.08f, 0.24f);
		pen.angle = way * (-up - dice.roll(0.3f, 0.9f));
		pen.bend = way * dice.roll(1.f, 2.4f) / pen.length;
		pen.width = heavy * dice.roll(0.55f, 0.9f);
		pen.uneven = way * 0.3f;
		if (dice.chance(0.5f))
			pen.teeth = { .count = dice.whole(2, 4), .side = -way, .deep = dice.roll(3.f, 7.f) * unit, .from = dice.roll(), .back = true };
		pen.hook = dice.chance(0.5f);
		pen.echoes = dice.chance(0.4f) ? 1 : 0;
		pen.born = born + fabsf(pen.pos.y) / speed;
		draw_stroke(dice, sigil, pen);
	}
	for (int i = 0; i < half(of.eyes); i++) { // loops that close
		t_pen pen{ .shape = blade, .peak = 0.5f, .wobble = 0.f, .unit = unit, .born = born + 0.7f + i * 0.3f, .speed = speed * 0.5f, .tip = 0.2f };
		const float around = 2.f * pi, way = dice.sign();
		pen.length = around * size * dice.roll(0.035f, 0.085f) * 0.95f;
		pen.pos.x = size * dice.roll(0.03f, 0.15f);
		pen.pos.y = size * dice.roll(-0.2f, 0.3f);
		pen.angle = dice.roll(0.f, around);
		pen.bend = way * around * 0.93f / pen.length;
		pen.width = heavy * dice.roll(0.55f, 0.95f);
		pen.uneven = way * dice.roll(0.4f, 0.7f);
		draw_stroke(dice, sigil, pen);
	}
	for (int i = 0, many = half(of.spikes); i < many; i++) { // the crown
		t_pen pen{ .shape = spike, .taper = 1.6f, .unit = unit, .born = born + 0.9f + i * 0.08f, .speed = speed * 0.8f, .tip = 0.2f };
		pen.length = size * dice.roll(0.1f, 0.38f);
		pen.pos.x = size * dice.roll(0.01f, 0.1f);
		pen.pos.y = -size * dice.roll(0.28f, 0.44f);
		pen.angle = up + 0.15f + 1.3f * i / many + dice.roll(-0.1f, 0.1f);
		const float way = dice.sign();
		pen.bend = way * dice.roll(0.3f, 0.9f) / pen.length;
		pen.width = heavy * dice.roll(0.5f, 1.f);
		pen.kink = dice.chance(0.35f);
		pen.fork = dice.chance(0.2f);
		draw_stroke(dice, sigil, pen);
	}
	for (int i = 0; i < half(of.whips); i++) {
		t_pen pen{ .width = heavy * 0.18f, .shape = needle, .taper = 1.2f, .barbs = size * 0.07f, .unit = unit, .born = born + 0.8f + i * 0.3f, .speed = speed * 1.2f };
		pen.length = size * dice.roll(0.45f, 0.8f);
		pen.pos = t_vec2(size * 0.04f, size * dice.roll(-0.1f, 0.3f));
		pen.angle = dice.roll(-0.24f, 0.96f);
		const float way = dice.sign();
		pen.bend = way * dice.roll(0.6f, 1.6f) / pen.length;
		pen.hook = dice.chance(0.8f);
		draw_stroke(dice, sigil, pen);
	}
	for (int i = 0; i < half(of.shards); i++) { // loose ones, further out
		t_pen pen{ .shape = blade, .peak = 0.4f, .wobble = 0.f, .unit = unit, .speed = speed * 0.5f, .tip = 0.5f };
		const float out = size * dice.roll(0.2f, 0.75f), angle = dice.roll(-0.6f, 0.6f) * pi;
		pen.pos = t_vec2(cosf(angle) * out, sinf(angle) * out);
		pen.pos.x = fabsf(pen.pos.x) + 4.f;
		pen.angle = angle + dice.roll(-0.5f, 0.5f);
		pen.bend = dice.roll(-0.03f, 0.03f);
		pen.length = dice.roll(8.f, 30.f) * unit;
		pen.width = dice.roll(2.5f, 6.f) * unit;
		pen.uneven = dice.roll(-0.4f, 0.4f);
		pen.born = born + dice.roll(1.2f, 3.2f);
		draw_stroke(dice, sigil, pen);
	}
}

static void draw_portal(t_dice& dice, t_sigil& sigil, const t_sigil::t_portal& portal, float born) { // a ring, a hairline around it, and spikes
	const float around = 2.f * pi, radius = portal.radius, wide = radius * 0.045f, outer = radius * 1.1f;
	draw_stroke(dice, sigil, { .pos = portal.pos + t_vec2(radius, 0.f), .angle = pi * 0.5f, .bend = 1.f / radius, .length = around * radius * 1.01f, .width = wide, .shape = needle, .root = true, .taper = 0.f, .wobble = 0.f, .born = born, .speed = around * radius / 0.9f });
	draw_stroke(dice, sigil, { .pos = portal.pos + t_vec2(outer, 0.f), .angle = pi * 0.5f, .bend = 1.f / outer, .length = around * outer, .width = larger(0.9f, radius * 0.008f), .shape = needle, .root = true, .taper = 0.f, .wobble = 0.f, .born = born + 0.3f, .speed = around * radius / 1.2f });
	const int many = dice.whole(10, 18);
	const float way = dice.sign(), swirl = way * dice.roll(0.15f, 0.55f);
	for (int i = 0; i < many; i++) {
		const float angle = around * i / many + dice.roll(-0.075f, 0.075f), length = radius * (i % 2 ? dice.roll(0.16f, 0.26f) : dice.roll(0.32f, 0.62f));
		draw_stroke(dice, sigil, { .pos = portal.pos + t_vec2(cosf(angle), sinf(angle)) * (radius + wide * 0.5f), .angle = angle, .bend = swirl / length, .length = length, .width = wide * (i % 2 ? 0.6f : 0.9f),
			.shape = spike, .root = true, .taper = 1.5f, .wobble = 0.f, .kink = dice.chance(0.15f), .born = born + 0.5f + i * 0.03f, .speed = length / 0.5f, .tip = 0.6f });
	}
}

static void clear_portals(t_sigil& sigil) { // nothing goes through them, that's where the next one is
	std::vector<t_sigil::t_stroke> kept;
	for (const t_sigil::t_stroke& stroke : sigil.strokes)
		for (int i = stroke.first, from = -1; i <= stroke.first + stroke.count; i++) {
			const bool ends = i == stroke.first + stroke.count || std::any_of(sigil.portals.begin(), sigil.portals.end(),
				[&](const t_sigil::t_portal& portal) { return length_squared(sigil.points[i].pos - portal.pos) < portal.radius * portal.radius * 0.93f; });
			if (!ends && from < 0)
				from = i;
			else if (ends && from >= 0) {
				if (i - from >= 2)
					kept.push_back({ from, i - from, {} });
				from = -1;
			}
		}
	sigil.strokes = std::move(kept);
}

void demo::grow_sigil(t_sigil& sigil, uint32_t seed, bool portals) {
	constexpr float size = 1000.f, unit = size / 600.f, speed = 650.f;
	t_dice dice{ seed };
	const t_traits of = traits(seed);
	sigil.points.clear(), sigil.strokes.clear(), sigil.portals.clear();
	draw_axis(dice, sigil, size, unit, speed);
	draw_half(dice, sigil, of, false, size, unit, speed, 0.f);
	const size_t before = sigil.points.size();
	draw_half(dice, sigil, of, true, size * dice.roll(0.7f, 1.2f), unit, speed, 0.2f);
	for (size_t i = before; i < sigil.points.size(); i++) {
		t_sigil::t_point& point = sigil.points[i];
		point.pos.x = -point.pos.x;
		std::swap(point.left, point.right);
	}
	if (portals) {
		const auto add = [&](t_vec2 pos, float radius) { sigil.portals.push_back({ pos, radius, radius * 0.955f / (size * 0.5f) }); };
		{
			const float x = dice.roll(-0.02f, 0.02f), y = -dice.roll(0.02f, 0.12f);
			add(t_vec2(x, y) * size, size * dice.roll(0.085f, 0.135f));
		}
		const int want = dice.whole(3, 5);
		for (int tries = 0; tries < 80 && (int)sigil.portals.size() < want; tries++) {
			const float angle = dice.roll(0.f, 2.f * pi), radius = size * dice.roll(0.045f, 0.1f), out = dice.roll(size * 0.18f, size * 0.45f - radius);
			const t_vec2 pos(cosf(angle) * out, sinf(angle) * out);
			if (std::all_of(sigil.portals.begin(), sigil.portals.end(), [&](const t_sigil::t_portal& other) { return length_squared(other.pos - pos) > powf(other.radius + radius + size * 0.05f, 2.f); }))
				add(pos, radius);
		}
		clear_portals(sigil);
		for (size_t i = 0; i < sigil.portals.size(); i++)
			draw_portal(dice, sigil, sigil.portals[i], 0.2f + i * 0.25f);
	}
	sigil.done = 0.f;
	sigil.box = {};
	for (t_sigil::t_stroke& stroke : sigil.strokes) {
		t_sigil::t_point* const points = sigil.points.data() + stroke.first;
		const int last = stroke.count - 1;
		stroke.box = t_rect(points[0].pos, points[0].pos);
		for (int i = 0; i <= last; i++) {
			const t_vec2 way = points[smaller(i + 1, last)].pos - points[larger(i - 1, 0)].pos;
			const float length = sqrtf(length_squared(way)), wide = larger(points[i].left, points[i].right);
			points[i].side = length > 0.0001f ? t_vec2(-way.y / length, way.x / length) : t_vec2(1.f, 0.f);
			stroke.box.min = t_vec2(smaller(stroke.box.min.x, points[i].pos.x - wide), smaller(stroke.box.min.y, points[i].pos.y - wide));
			stroke.box.max = t_vec2(larger(stroke.box.max.x, points[i].pos.x + wide), larger(stroke.box.max.y, points[i].pos.y + wide));
		}
		sigil.done = larger(sigil.done, points[last].born);
		sigil.box.min = t_vec2(smaller(sigil.box.min.x, stroke.box.min.x), smaller(sigil.box.min.y, stroke.box.min.y));
		sigil.box.max = t_vec2(larger(sigil.box.max.x, stroke.box.max.x), larger(sigil.box.max.y, stroke.box.max.y));
	}
}

// words

uint32_t demo::mix(uint32_t seed, uint32_t with) {
	uint32_t mixed = (seed ^ 0x9e3779b9u) * 0x85ebca6bu ^ (with + 0x632be5abu) * 0xc2b2ae35u;
	mixed ^= mixed >> 15, mixed *= 0x2c1b3c6du;
	return mixed ^ mixed >> 12;
}

uint32_t demo::seed_of(std::string_view word) {
	uint32_t number = 0, mixed = 0x811c9dc5u;
	bool digits = !word.empty() && word.size() < 9;
	for (const char letter : word) {
		digits &= letter >= '0' && letter <= '9';
		number = number * 10 + (uint32_t)(letter - '0');
		const unsigned char lower = letter >= 'A' && letter <= 'Z' ? (unsigned char)(letter + 32) : (unsigned char)letter;
		mixed = (mixed ^ lower) * 0x01000193u;
	}
	return digits ? number : mixed | 0x80000000u; // further away than any number that's typed
}

demo::t_traits demo::traits(uint32_t seed) {
	static constexpr const char* prices[] = { "salt", "a secret", "three coins", "your wifi password", "a good story", "the last slice", "silence", "a black candle", "an apology", "one clean sock", "tea, no milk", "your oldest key",
		"a compliment", "exact change", "a tooth, any tooth", "nothing. suspicious" };
	t_dice dice{ mix(seed, 77) };
	t_traits of{};
	of.claws = dice.whole(6, 10);
	of.eyes = dice.chance(0.8f) ? dice.whole(1, 4) : 0;
	of.spikes = dice.whole(8, 16);
	of.whips = dice.whole(2, 4);
	of.shards = dice.whole(16, 32);
	of.price = prices[dice.whole(0, count(prices) - 1)];
	return of;
}

std::string demo::name_of(uint32_t seed) {
	static constexpr const char* first[] = { "Az", "Bel", "Cor", "Dra", "Eth", "Fen", "Gor", "Hex", "Ith", "Jor", "Kar", "Lil", "Mal", "Nyx", "Oth", "Pyr", "Qua", "Rav", "Sar", "Tor", "Ur", "Vex", "Wyr", "Xan", "Yth", "Zul", "Mor", "Bal", "Cel", "Ash", "Vor", "Thal" };
	static constexpr const char* second[] = { "a", "e", "i", "o", "u", "ara", "ezi", "ori", "umi", "ae", "ith", "oth", "az", "el", "ur", "yx" };
	static constexpr const char* third[] = { "bael", "dor", "gath", "kor", "leth", "mir", "noth", "phel", "rax", "roth", "sha", "thys", "vane", "xis", "zar", "mora" };
	static constexpr const char* title[] = { "the Patient", "the Unpaid", "of Tuesday", "the Folded", "who Knows", "the Damp", "of Nine Doors", "the Polite", "the Unfinished", "of Static", "the Late", "the Borrowed", "of Small Print", "the Sharp", "who Hums", "the Overinked" };
	const uint32_t dice = mix(seed, 5);
	return std::string(first[dice % 32]) + second[dice >> 5 & 15] + third[dice >> 9 & 15] + " " + title[dice >> 13 & 15];
}

// on the plate

namespace {
	class t_triangles { // room for a few thousand at a time, what isn't needed goes back
	public:
		explicit t_triangles(t_drawlist* drawlist) : drawlist(drawlist), uv(drawlist->white_pixel()) {}
		~t_triangles() { give_back(); }
		void room(int points) { // for a stroke with that many
			const int need_vertices = points * 3, need_indices = points * 12;
			if (vertices >= need_vertices && indices >= need_indices)
				return;
			give_back();
			vertices = larger(12288, need_vertices), indices = larger(49152, need_indices);
			const t_drawlist::t_room more = drawlist->reserve(indices, vertices);
			vertex = more.vertices, index = more.indices, next = more.first;
		}
		void point(const t_vec2& left, const t_vec2& middle, const t_vec2& right, t_rgba edge, t_rgba inner, bool joined) {
			vertex[0] = { left, uv, edge };
			vertex[1] = { middle, uv, inner };
			vertex[2] = { right, uv, edge };
			if (joined) {
				static constexpr int corners[] = { -3, -2, 0, -2, 1, 0, -2, -1, 1, -1, 2, 1 };
				for (const int corner : corners)
					*index++ = (t_index)(next + corner);
				indices -= 12;
			}
			vertex += 3, next += 3, vertices -= 3;
		}

	private:
		void give_back() {
			if (vertex)
				drawlist->give_back(indices, vertices);
		}
		t_drawlist* drawlist;
		t_vec2 uv;
		t_vertex* vertex = nullptr;
		t_index* index = nullptr;
		int next = 0, vertices = 0, indices = 0;
	};
}

void demo::draw_sigil(t_drawlist* drawlist, const t_sigil& sigil, const t_print& print) {
	const t_rect clip = drawlist->clip();
	const float size = print.size, margin = print.reach + (print.smear && print.smear->wet() ? 120.f * style::scale : 0.f) + 4.f;
	const float around = 200.f * style::scale, around_squared = around * around, circle = print.circle * print.circle, apart = 2.2f * style::scale;
	const bool smeared = print.smear && print.smear->wet();
	t_triangles triangles(drawlist);
	for (const t_sigil::t_stroke& stroke : sigil.strokes) {
		const t_vec2 from = print.at + stroke.box.min * size, to = print.at + stroke.box.max * size;
		if (to.x + margin < clip.min.x || from.x - margin > clip.max.x || to.y + margin < clip.min.y || from.y - margin > clip.max.y || larger(to.x - from.x, to.y - from.y) < 1.5f)
			continue;
		const t_sigil::t_point* const points = sigil.points.data() + stroke.first;
		if (points[0].born > print.age)
			continue;
		const int skip = larger(1, (int)(apart / (pen_step * size)));
		triangles.room(stroke.count / skip + 2);
		bool joined = false;
		for (int i = 0; i < stroke.count; i = i < stroke.count - 1 ? smaller(i + skip, stroke.count - 1) : stroke.count) {
			const t_sigil::t_point& point = points[i];
			t_vec2 pos = print.at + point.pos * size;
			float age = print.age - point.born;
			if (print.bar != FLT_MAX)
				age = (print.bar - pos.y) / print.bar_speed;
			if (age < 0.f || (circle > 0.f && length_squared(pos - print.at) > circle)) {
				joined = false;
				continue;
			}
			float fresh = age < 5.f ? expf(-1.3f * age) : 0.f;
			if (print.reach > 0.f) {
				const t_vec2 way = print.mouse - pos;
				if (const float squared = length_squared(way); squared < around_squared * 4.f && squared > 0.01f) {
					const float away = sqrtf(squared), pull = print.reach * powf(point.tip, 1.7f) * expf(-squared / around_squared);
					pos = pos + way * (smaller(pull, away * 0.5f) / away);
				}
			}
			if (smeared) {
				const t_vec2 moved = print.smear->at(pos);
				pos = pos + moved;
				fresh = larger(fresh, saturate((sqrtf(length_squared(moved)) / style::scale - 2.f) / 24.f));
			}
			const float left = point.left * size * print.heavy, right = point.right * size * print.heavy, wide = smaller(left, right);
			const float deep = saturate((larger(left, right) / style::scale - 2.5f) / 3.f);
			const int alpha = (int)(saturate(0.25f + wide * 2.f) * 255.f), ink = print.inverted ? 0 : 255, heat = (int)(fresh * 255.f);
			triangles.point(pos - point.side * (left + 0.5f), pos, pos + point.side * (right + 0.5f), rgba(ink, heat, 0, alpha), rgba(ink, heat, (int)(deep * 255.f), alpha), joined);
			joined = true;
		}
	}
}

// the smear: a coarse grid of how fast the ink goes and how far it is from home

void demo::t_smear::push(const t_vec2& from, const t_vec2& to, float step) {
	if (cells.empty() || step <= 0.f)
		return;
	const float cell = 16.f * style::scale, around = 34.f * style::scale, fastest = 2600.f * style::scale;
	t_vec2 speed = (to - from) * (1.f / step);
	if (const float fast = sqrtf(length_squared(speed)); fast > fastest)
		speed = speed * (fastest / fast);
	const t_vec2 way = to - from;
	const float long_squared = larger(length_squared(way), 0.0001f);
	for (int y = 0; y < down; y++)
		for (int x = 0; x < across; x++) {
			const t_vec2 at = room.min + t_vec2((float)x, (float)y) * cell, off = at - from;
			const t_vec2 away = off - way * saturate((off.x * way.x + off.y * way.y) / long_squared);
			const float close = expf(-length_squared(away) / (around * around)) * 0.85f;
			t_vec2& now = cells[y * across + x].speed;
			now = now + (speed - now) * close;
		}
	alive = 6.f;
}

void demo::t_smear::move(const t_rect& now, float step) {
	const float cell = 16.f * style::scale;
	const int wide = (int)(now.width() / cell) + 2, tall = (int)(now.height() / cell) + 2;
	if (wide != across || tall != down || now.min.x != room.min.x || now.min.y != room.min.y) {
		room = now, across = wide, down = tall, alive = 0.f;
		cells.assign(across * down, {});
		next = cells;
	}
	if (alive <= 0.f || step <= 0.f)
		return;
	const float slows = expf(-2.f * step), returns = expf(-1.1f * step), most = 110.f * style::scale;
	for (int y = 0; y < down; y++)
		for (int x = 0; x < across; x++) {
			const t_vec2 back = t_vec2((float)x, (float)y) - cells[y * across + x].speed * (step / cell); // what's here now came from there
			const float left = clamp(back.x, 0.f, across - 1.001f), top = clamp(back.y, 0.f, down - 1.001f);
			const int column = (int)left, row = (int)top;
			const float right = left - column, below = top - row;
			const t_cell* const of = &cells[row * across + column];
			const auto between = [&](t_vec2 t_cell::* what) { return (of[0].*what * (1.f - right) + of[1].*what * right) * (1.f - below) + (of[across].*what * (1.f - right) + of[across + 1].*what * right) * below; };
			t_cell& to = next[y * across + x];
			to.speed = between(&t_cell::speed) * slows;
			to.moved = (between(&t_cell::moved) + to.speed * step) * returns;
			if (const float gone = sqrtf(length_squared(to.moved)); gone > most)
				to.moved = to.moved * (most / gone);
		}
	std::swap(cells, next);
	alive -= step;
	if (alive <= 0.f)
		std::fill(cells.begin(), cells.end(), t_cell{});
}

t_vec2 demo::t_smear::at(const t_vec2& pos) const {
	const float cell = 16.f * style::scale;
	const t_vec2 place = (pos - room.min) * (1.f / cell);
	const float left = clamp(place.x, 0.f, across - 1.001f), top = clamp(place.y, 0.f, down - 1.001f);
	const int column = (int)left, row = (int)top;
	const float right = left - column, below = top - row;
	const t_cell* const of = &cells[row * across + column];
	return (of[0].moved * (1.f - right) + of[1].moved * right) * (1.f - below) + (of[across].moved * (1.f - right) + of[across + 1].moved * right) * below;
}
