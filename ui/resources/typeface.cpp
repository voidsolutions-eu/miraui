#include "../ui.h"
#include "../render/quads.h"
#include "breaks.h"
#include "shaping.h"

// text a character at a time: how wide it is, where its lines end, and drawing it. what has to be put together first (from right to
// left, joined letters) goes to shaping.cpp

using namespace celosia;
namespace shaping = celosia::resources::shaping;

void t_characters::clear() {
	advances.fill(-1.f);
	alone.fill(-1.f);
	places.fill(-1);
	pages.clear();
	all.clear();
}

void t_characters::add(unsigned int c, const t_character& character) {
	const int place = all.size();
	all.push_back(character);
	if (c < first_ones) {
		places[c] = place;
		advances[c] = character.advance;
		if (c < 0x80 && c != '\n' && c != '\r')
			alone[c] = character.advance;
		return;
	}
	const unsigned int page = c >> 8;
	if (page >= pages.size())
		pages.resize(page + 1);
	if (!pages[page]) {
		pages[page] = std::make_unique<std::array<int, 256>>();
		pages[page]->fill(-1);
	}
	(*pages[page])[c & 0xFF] = place;
}

const t_character& t_typeface::character(unsigned int c) const {
	if (const t_character* there = characters.find(c))
		return *there;
	resources::fonts::load(const_cast<t_typeface*>(this), c);
	const t_character* const loaded = characters.find(c);
	assert(loaded);
	return *loaded;
}

static inline int next(const char* text, const char* end, unsigned int* c) {
	*c = (unsigned char)*text;
	const int length = *c < 0x80 ? 1 : read_character(c, text, end);
	if (resources::fonts::joins && text + length < end) // an emoji, or what comes after it can make it one
		if (const unsigned char after = (unsigned char)text[length]; *c >= 0x1F000 || after == 0xEF || after == 0xE2 || after == 0xF0)
			if (const int joined = resources::fonts::join(text, end, c))
				return joined;
	return length;
}
int celosia::resources::fonts::next(const char* text, const char* end, unsigned int* c) { return ::next(text, end, c); }

static bool plain(const char* text, const char* end) { // nothing but ascii's letters, digits and signs, like nearly all text. each of them is drawn by itself, and there's no line break
	constexpr uint64_t all = 0x0101010101010101u;
	uint64_t odd = 0; // the highest bit of each byte that isn't one, eight are looked at at once
	const auto look = [&odd](uint64_t eight) { odd |= (eight - all * ' ') | eight; };
	const size_t size = end - text;
	uint64_t eight;
	if (size >= 8) {
		for (; end - text > 8; text += 8) {
			memcpy(&eight, text, 8);
			look(eight);
		}
		memcpy(&eight, end - 8, 8); // some of them again
		look(eight);
	}
	else if (size >= 4) {
		uint32_t first, last;
		memcpy(&first, text, 4);
		memcpy(&last, end - 4, 4);
		look((uint64_t)first << 32 | last);
	}
	else
		for (; text < end; text++)
			look(all * (unsigned char)*text);
	return (odd & all * 0x80) == 0;
}

static bool is_blank(unsigned int c) { return c == ' ' || c == '\t'; }

static const char* next_line(const char* text, const char* end) { // the one after a line that ended there, without the spaces it broke at
	while (text < end && is_blank(*text))
		text++;
	return text < end && *text == '\n' ? text + 1 : text;
}

const char* t_typeface::wrap(const char* text, const char* end, float width) const {
	const char* line = text;
	float line_width = 0.f;
	for (const char* at = text; at < end; ) {
		unsigned int c;
		const char* const after = at + ::next(at, end, &c);
		if (c == '\n') {
			line = after;
			line_width = 0.f;
		}
		else if (c != '\r') {
			line_width += advance(c);
			if (line_width > width && !is_blank(c) && c != 0x3000) { // spaces hang over the end
				const char* const next = line + resources::breaks::last({ line, (size_t)(end - line) }, 0, (int)(at - line));
				if (next == line) // what can't be broken and doesn't fit is cut anywhere, but after a character, or this never ends
					return at > line ? at : after;
				const char* line_end = next;
				while (line_end > line && is_blank(line_end[-1]))
					line_end--;
				return line_end > line ? line_end : next;
			}
		}
		at = after;
	}
	return end;
}

t_vec2 t_typeface::measure(const char* text, const char* end, float height, float wrap_width) const {
	if (!end)
		end = text ? text + strlen(text) : text; // an empty string_view has none
	if (height <= 0.f)
		height = size;
	if (wrap_width <= 0.f && height == size) { // nearly all text is one line of ascii
		float even = 0.f, odd = 0.f; // two sums at the same time. letters are whole pixels wide, so it's the same in any order
		uint32_t signs = 0;
		const auto add = [&](float& sum, char c) {
			const float advance = characters.alone[(unsigned char)c];
			sum += advance;
			signs |= std::bit_cast<uint32_t>(advance);
		};
		const char* at = text;
		for (; end - at >= 2 && !(signs >> 31); at += 2) {
			add(even, at[0]);
			add(odd, at[1]);
		}
		if (end - at == 1)
			add(even, *at);
		if (!(signs >> 31))
			return t_vec2(even + odd, height);
	}
	return measure_lines(text, end, height, wrap_width);
}
t_vec2 t_typeface::measure_lines(const char* text, const char* end, float height, float wrap_width) const {
	const float scale = height == size ? 1.f : height / size;
	if (shaping::needed(text, end)) {
		const shaping::t_layout& layout = shaping::layout(const_cast<t_typeface*>(this), { text, (size_t)(end - text) }, wrap_width / scale);
		return t_vec2(layout.width * scale, layout.lines.size() * size * scale);
	}

	t_vec2 out;
	float line_width = 0.f;
	const char* line_end = nullptr; // where it wraps, null until that's known
	for (const char* at = text; at < end; ) {
		if (wrap_width > 0.f) {
			if (!line_end)
				line_end = wrap(at, end, wrap_width / scale);
			if (at >= line_end) {
				out.x = larger(out.x, line_width);
				out.y += height;
				line_width = 0.f;
				line_end = nullptr;
				at = next_line(at, end);
				continue;
			}
		}
		unsigned int c;
		at += ::next(at, end, &c);
		if (c == '\n') {
			out.x = larger(out.x, line_width);
			out.y += height;
			line_width = 0.f;
		}
		else if (c != '\r')
			line_width += advance(c) * scale;
	}
	out.x = larger(out.x, line_width);
	if (line_width > 0.f || out.y == 0.f)
		out.y += height;
	return out;
}

static bool cut_off(t_vec2* min, t_vec2* max, t_vec2* uv_min, t_vec2* uv_max, const t_rect& clip) { // false when nothing is left
	if (min->x < clip.min.x) {
		uv_min->x += (1.f - (max->x - clip.min.x) / (max->x - min->x)) * (uv_max->x - uv_min->x);
		min->x = clip.min.x;
	}
	if (min->y < clip.min.y) {
		uv_min->y += (1.f - (max->y - clip.min.y) / (max->y - min->y)) * (uv_max->y - uv_min->y);
		min->y = clip.min.y;
	}
	if (max->x > clip.max.x) {
		uv_max->x = uv_min->x + (clip.max.x - min->x) / (max->x - min->x) * (uv_max->x - uv_min->x);
		max->x = clip.max.x;
	}
	if (max->y > clip.max.y) {
		uv_max->y = uv_min->y + (clip.max.y - min->y) / (max->y - min->y) * (uv_max->y - uv_min->y);
		max->y = clip.max.y;
	}
	return min->y < max->y;
}

void t_typeface::draw(t_drawlist* drawlist, const t_vec2& pos, t_rgba color, const char* text, const char* end, float height, float wrap_width, const t_rect& clip, bool cut) const {
	const float left = whole(pos.x), scale = height == size ? 1.f : height / size;
	float x = left, y = whole(pos.y);
	if (y > clip.max.y)
		return;
	constexpr int most = 10000; // characters at once, an index doesn't reach further than 16384 of them
	const t_rgba untinted = color | 0x00FFFFFFu;
	if (wrap_width <= 0.f && !cut && end - text <= most && plain(text, end)) { // nothing decides which way this goes for a letter, they're all written. the next one goes over one that doesn't show
		if (y + size * scale < clip.min.y)
			return;
		const int count = (int)(end - text);
		const t_drawlist::t_room room = drawlist->reserve(count * 6, count * 4);
		t_vertex* v = room.vertices;
		const float first = clip.min.x, last = clip.max.x;
		for (const char* at = text; at < end; ) {
			const t_character* what;
			for (; at < end && (what = characters.find((unsigned char)*at)); at++) {
				const t_four place = quads::moved({ what->min, what->max }, scale, x, y);
				quads::write(v, place, { what->uv_min, what->uv_max }, what->colored ? untinted : color);
				v += (int)(what->visible & (place.left() <= last) & (place.right() >= first)) * 4;
				x += what->advance * scale;
			}
			if (at < end) // it has to be drawn into the texture first
				character((unsigned char)*at);
		}
		const int shown = (int)(v - room.vertices) / 4;
		quads::write_indices(room.indices, shown, room.first);
		drawlist->give_back((count - shown) * 6, (count - shown) * 4);
		return;
	}
	if (shaping::needed(text, end)) {
		t_typeface* const font = const_cast<t_typeface*>(this);
		shaping::draw(drawlist, font, scale, pos, color, clip, shaping::layout(font, { text, (size_t)(end - text) }, wrap_width / scale), cut);
		return;
	}
	const bool wraps = wrap_width > 0.f;
	const float width = wrap_width / scale;
	height = size * scale;

	const char* at = text;
	for (; at < end && y + height < clip.min.y; y += height) { // the lines above the clip rect
		const char* const newline = (const char*)memchr(at, '\n', end - at);
		at = wraps ? next_line(wrap(at, newline ? newline : end, width), end) : newline ? newline + 1 : end;
	}

	const char* line_end = nullptr;
	while (at < end && y <= clip.max.y) {
		const int count = smaller((int)(end - at), most); // of bytes, it's at most as many characters
		const char* const stop = at + count;
		const t_drawlist::t_room room = drawlist->reserve(count * 6, count * 4);
		t_vertex* v = room.vertices;
		while (at < stop) {
			if (wraps) {
				if (!line_end)
					line_end = wrap(at, end, width);
				if (at >= line_end) {
					x = left;
					y += height;
					line_end = nullptr;
					at = next_line(at, end);
					if (y > clip.max.y)
						break;
					continue;
				}
			}
			unsigned int c;
			at += ::next(at, end, &c);
			if (c == '\n') {
				x = left;
				y += height;
				if (y > clip.max.y)
					break;
				continue;
			}
			if (c == '\r')
				continue;

			const t_character& what = character(c);
			if (what.visible) {
				t_vec2 low(x + what.min.x * scale, y + what.min.y * scale), high(x + what.max.x * scale, y + what.max.y * scale);
				t_vec2 uv_min = what.uv_min, uv_max = what.uv_max;
				if (low.x <= clip.max.x && high.x >= clip.min.x && (!cut || cut_off(&low, &high, &uv_min, &uv_max, clip))) {
					quads::write(v, { low, high }, { uv_min, uv_max }, what.colored ? untinted : color);
					v += 4;
				}
			}
			x += what.advance * scale;
		}
		const int shown = (int)(v - room.vertices) / 4;
		quads::write_indices(room.indices, shown, room.first);
		drawlist->give_back((count - shown) * 6, (count - shown) * 4);
	}
}
