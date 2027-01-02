#include "press.h"

#include <shaders/afterglow.h>
#include <shaders/press.h>

using namespace mira;

static const ui::t_kept kept(demo::press);

float demo::roll() {
	uint32_t& dice = press.dice;
	dice ^= dice << 13, dice ^= dice >> 17, dice ^= dice << 5;
	return (dice >> 8) * (1.f / 16777216.f);
}

void demo::cut(uint32_t seed, std::string_view word) {
	press.seed = seed;
	press.word = word;
	press.name = word.empty() ? name_of(seed) : press.word;
	press.born = press.time;
	press.rolled = -1.0;
}

void demo::cut_any() { cut(1 + (uint32_t)(roll() * (sigil_count - 1))); }

const demo::t_sigil& demo::sigil() {
	if (press.grown != press.seed || press.sigil.points.empty()) {
		grow_sigil(press.sigil, press.seed);
		press.grown = press.seed;
	}
	return press.sigil;
}

float demo::age_of(double born) { return accessibility::less_motion ? 1000.f : (float)(press.time - born) * press.pace; }

demo::t_print demo::fitted(const t_sigil& sigil, const t_rect& rect) {
	const t_vec2 size = sigil.box.size();
	const float fits = smaller(rect.width() / larger(size.x, 1.f), rect.height() / larger(size.y, 1.f));
	return { .at = rect.center() - sigil.box.center() * fits, .size = fits };
}

t_rect demo::plate(const t_rect& rect, bool inverted) {
	const t_rect whole(rounded(rect.min.x), rounded(rect.min.y), rounded(rect.max.x), rounded(rect.max.y));
	core::drawlist()->push_clip(whole.min, whole.max, true);
	core::drawlist()->fill_rect(whole.min, whole.max, on_plate(inverted ? 1.f : 0.f));
	return whole;
}

void demo::print(const t_rect& plate, const t_ink& ink, bool lingers) {
	core::drawlist()->pop_clip();
	effects::draw(core::drawlist(), plate.min, plate.max, shaders::press{ .paper = ink.paper.get(), .ink = ink.ink.get(), .hot = ink.hot.get(), .dots = ink.dots, .misprint = ink.misprint, .clouds = ink.clouds,
		.engraved = ink.engraved, .chrome = ink.chrome, .glow = ink.glow, .fallen = ink.fallen, .reach = 0.f });
	if (lingers && ink.glow > 0.01f && style::themes::luminance(t_color(ink.paper.get())) < style::themes::luminance(t_color(ink.ink.get()))) // light only stays where it's dark
		effects::draw(core::drawlist(), plate.min, plate.max, shaders::afterglow{ .tint = ink.ink.get(), .stays = 0.86f + 0.1f * ink.glow, .reach = 0.f });
}

t_rgba demo::on_plate(float ink, float fresh) { return rgba((int)(saturate(ink) * 255.f), (int)(saturate(fresh) * 255.f), 0, 255); }

float demo::words(const t_vec2& pos, const char* text, float size, t_rgba color) {
	t_typeface* const font = resources::fonts::get("mono", size);
	core::drawlist()->text(pos, color, text, nullptr, { .font = font });
	return font->measure(text).x;
}
