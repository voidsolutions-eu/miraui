#include "ui.h"
#include "four.h"
#ifdef _WIN32
#include <clocale>
#else
#include <langinfo.h>
#endif

void celosia::to_hsv(float r, float g, float b, float& h, float& s, float& v) { // foley and van dam's, with the three channels put in order first
	float offset = 0.f;
	if (g < b) {
		std::swap(g, b);
		offset = -1.f;
	}
	if (r < g) {
		std::swap(r, g);
		offset = -2.f / 6.f - offset;
	}
	const float chroma = r - (g < b ? g : b);
	h = fabsf(offset + (g - b) / (6.f * chroma + 1e-20f));
	s = chroma / (r + 1e-20f);
	v = r;
}

void celosia::from_hsv(float h, float s, float v, float& r, float& g, float& b) {
	if (s == 0.f) {
		r = g = b = v;
		return;
	}
	h = fmodf(h, 1.f) / (60.f / 360.f);
	const int sixth = std::isnan(h) ? 0 : (int)h;
	const float along = h - (float)sixth;
	const float low = v * (1.f - s), falling = v * (1.f - s * along), rising = v * (1.f - s * (1.f - along));
	switch (sixth) {
	case 0: r = v; g = rising; b = low; break;
	case 1: r = falling; g = v; b = low; break;
	case 2: r = low; g = v; b = rising; break;
	case 3: r = low; g = falling; b = v; break;
	case 4: r = rising; g = low; b = v; break;
	default: r = v; g = low; b = falling; break;
	}
}

t_rgba celosia::pack(t_vec4 color) { return packed(t_four(color)); }

// ids. eight bytes at a time go in with a multiplication, what ends up in the upper half of it goes back into the lower one. and
// murmur's last step, so that ids next to each other end up far apart
static constexpr uint64_t spread = 0x9E3779B97F4A7C15u;
struct t_state {
	uint64_t all;
	t_state(size_t size, celosia::t_id seed) : all(((uint64_t)seed << 32 | (uint32_t)size) * spread) {}
	void take(uint64_t bytes) { all = ((all ^ all >> 32) ^ bytes) * spread; }
};
static celosia::t_id finish(uint64_t state) {
	celosia::t_id h = (celosia::t_id)(state ^ state >> 32);
	h = (h ^ h >> 16) * 0x85EBCA6Bu;
	h = (h ^ h >> 13) * 0xC2B2AE35u;
	h ^= h >> 16;
	return h ? h : 1u; // 0 is for no item
}

celosia::t_id celosia::hash_number(uint32_t number, t_id seed) { return finish(((uint64_t)seed << 32 | number) * spread); }

template<class T> static void by_eight(const char* c, size_t size, const T& take) { // the last ones have some of those before again when it isn't a multiple of eight
	const auto eight = [&](const char* at) { uint64_t out; memcpy(&out, at, sizeof(out)); take(out); };
	const auto four = [&](const char* at) { uint32_t out; memcpy(&out, at, sizeof(out)); return (uint64_t)out; };
	const auto one = [&](size_t i) { return (uint64_t)(unsigned char)c[i]; };
	if (size >= 8) {
		const char* const last = c + size - 8;
		for (; c < last; c += 8)
			eight(c);
		eight(last);
	}
	else if (size >= 4)
		take(four(c) << 32 | four(c + size - 4));
	else if (size > 0)
		take(one(0) << 16 | one(size / 2) << 8 | one(size - 1));
}

celosia::t_id celosia::hash_bytes(const void* data, size_t size, t_id seed) {
	t_state state(size, seed);
	by_eight((const char*)data, size, [&](uint64_t bytes) { state.take(bytes); });
	return finish(state.all);
}

celosia::t_id celosia::hash(std::string_view text, t_id seed) {
	constexpr uint64_t each = 0x0101010101010101u;
	uint64_t any = 0; // the highest bit of one of its bytes is set once there was a #
	t_state state(text.size(), seed);
	by_eight(text.data(), text.size(), [&](uint64_t bytes) {
		state.take(bytes);
		const uint64_t other = bytes ^ each * '#';
		any |= (other - each) & ~other;
	});
	if (any & each * 0x80) {
		const size_t last = text.rfind("###"); // what's from there on is all of it, whatever it says before
		if (last != text.npos)
			return hash_bytes(text.data() + last, text.size() - last, seed);
	}
	return finish(state.all);
}
celosia::t_id celosia::hash(const char* text, t_id seed) { return hash(std::string_view(text), seed); }

static const char* decimal_point() { // an app may have asked for numbers to be written the way they are in the user's country
#ifdef _WIN32
	return localeconv()->decimal_point;
#else
	return nl_langinfo(RADIXCHAR);
#endif
}

static bool write_short(char* to, size_t size, const char* format, double value) { // false when it's none of those
	static constexpr double shift[] = { 1.0, 10.0, 100.0, 1000.0, 10000.0, 100000.0, 1000000.0 };
	char* const end = to + size;
	const auto text = [&] { // up to the number, or to the end
		for (; *format && to < end; format++) {
			if (*format == '%' && *++format != '%')
				return;
			*to++ = *format;
		}
	};
	text();
	int digits = 6;
	if (*format == '.' && format[1] >= '0' && format[1] <= '6') {
		digits = format[1] - '0';
		format += 2;
	}
	const double all = fabs(value) * shift[digits]; // nothing of it gets lost, a float has 24 bits and this takes 14 more
	if (*format != 'f' || (double)(float)value != value || !(all < 1e15))
		return false;
	format++;
	uint64_t whole = (uint64_t)all;
	const double rest = all - (double)whole;
	whole += rest > 0.5 || (rest == 0.5 && (whole & 1)); // to the even one from the middle, like it does

	char number[32];
	char* c = number + sizeof(number);
	const auto digit = [&] {
		*--c = (char)('0' + whole % 10);
		whole /= 10;
	};
	for (int i = 0; i < digits; i++)
		digit();
	if (digits > 0) {
		const std::string_view point = decimal_point();
		if (point.size() > 4)
			return false;
		c -= point.size();
		memcpy(c, point.data(), point.size());
	}
	do
		digit();
	while (whole);
	if (std::signbit(value))
		*--c = '-';
	const size_t length = number + sizeof(number) - c;
	if (length >= (size_t)(end - to))
		return false;
	memcpy(to, c, length);
	to += length;
	text();
	if (*format || to >= end)
		return false;
	*to = 0;
	return true;
}
void celosia::format_number(char* to, size_t size, const char* format, double value) {
	if (!write_short(to, size, format, value))
		snprintf(to, size, format, value);
}

int celosia::read_character(unsigned int* c, const char* text, const char* end) {
	const auto byte = [&](int i) { return text + i < end ? (unsigned int)(unsigned char)text[i] : 0u; }; // 0 past the end, which ends a character too
	const unsigned int first = byte(0);
	if (first < 0x80) {
		*c = first;
		return 1;
	}
	*c = no_character;
	const int length = first >= 0xF8 || first < 0xC0 ? 0 : first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : 2;
	if (length == 0)
		return 1;
	unsigned int value = first & (0x7Fu >> length);
	for (int i = 1; i < length; i++) {
		if ((byte(i) & 0xC0) != 0x80) // that one isn't a part of it
			return i;
		value = value << 6 | (byte(i) & 0x3F);
	}
	const unsigned int least = length == 2 ? 0x80 : length == 3 ? 0x800 : 0x10000; // it would have fit into fewer bytes otherwise
	if (value >= least && value <= last_character && (value < 0xD800 || value >= 0xE000))
		*c = value;
	return length;
}

void celosia::write_character(std::string& to, unsigned int c) {
	if (c == 0 || c > last_character || (c >= 0xD800 && c < 0xE000))
		c = no_character;
	if (c < 0x80)
		to += (char)c;
	else if (c < 0x800)
		to += { (char)(0xC0 | c >> 6), (char)(0x80 | (c & 0x3F)) };
	else if (c < 0x10000)
		to += { (char)(0xE0 | c >> 12), (char)(0x80 | (c >> 6 & 0x3F)), (char)(0x80 | (c & 0x3F)) };
	else
		to += { (char)(0xF0 | c >> 18), (char)(0x80 | (c >> 12 & 0x3F)), (char)(0x80 | (c >> 6 & 0x3F)), (char)(0x80 | (c & 0x3F)) };
}

static constexpr struct { unsigned int first, last, by; } large_letters[] = { { 'A', 'Z', 32 }, { 0xC0, 0xD6, 32 }, { 0xD8, 0xDE, 32 }, { 0x391, 0x3A1, 32 }, { 0x3A3, 0x3A9, 32 }, { 0x400, 0x40F, 80 }, { 0x410, 0x42F, 32 } };

static bool in_pairs(unsigned int c, bool* large) { // each large letter has its small one behind it
	if (c == 0x130 || c == 0x131 || !((c >= 0x100 && c < 0x138) || (c >= 0x139 && c < 0x149) || (c >= 0x14A && c < 0x178) || (c >= 0x179 && c < 0x17F)))
		return false;
	*large = (c % 2 == 0) == (c < 0x138 || (c >= 0x14A && c < 0x178));
	return true;
}

unsigned int celosia::small_letter(unsigned int c) {
	for (const auto& row : large_letters)
		if (c >= row.first && c <= row.last)
			return c + row.by;
	bool large = false;
	return in_pairs(c, &large) && large ? c + 1 : c;
}

unsigned int celosia::large_letter(unsigned int c) {
	for (const auto& row : large_letters)
		if (c >= row.first + row.by && c <= row.last + row.by)
			return c - row.by;
	bool large = true;
	return in_pairs(c, &large) && !large ? c - 1 : c;
}
