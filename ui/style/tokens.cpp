#include "../ui.h"
#include "../four.h"
#include <bit>

using celosia::style::t_tone;
using celosia::style::tones::role_count;

t_tone t_tone::alpha(float alpha) const {
	t_tone out = *this;
	for (float& o : out.opacity)
		o = 0.f;
	out.add[3] = alpha;
	return out;
}

t_tone t_tone::mix(const t_tone& other, float amount) const {
	t_tone out = *this;
	for (int i = 0; i < role_count; i++)
		out.color[i] = color[i] * (1.f - amount) + other.color[i] * amount;
	for (int i = 0; i < 3; i++)
		out.add[i] = add[i] * (1.f - amount) + other.add[i] * amount;
	return out;
}

t_tone t_tone::brightness(float factor) const {
	t_tone out = *this;
	for (float& c : out.color)
		c *= factor;
	for (int i = 0; i < 3; i++)
		out.add[i] *= factor;
	return out;
}

static celosia::t_four mixed(const t_tone& tone) { // most have only one of them in it. which ones is found out for all of them at once
#ifdef CELOSUI_SSE
	static_assert(role_count == 12);
	const auto any = [&](int from) { return _mm_or_si128(_mm_castps_si128(_mm_loadu_ps(tone.color + from)), _mm_castps_si128(_mm_loadu_ps(tone.opacity + from))); };
	const __m128i ones = _mm_packs_epi16(_mm_packs_epi32(any(0), any(4)), _mm_packs_epi32(any(8), _mm_setzero_si128())); // a byte for each role, 0 when it isn't in it
	__m128 sum = _mm_loadu_ps(tone.add);
	for (unsigned int in = ~_mm_movemask_epi8(_mm_cmpeq_epi8(ones, _mm_setzero_si128())) & 0xFFF; in; in &= in - 1) {
		const int which = std::countr_zero(in);
		const __m128 much = _mm_set1_ps(tone.color[which]), of_alpha = _mm_set_ss(tone.opacity[which]);
		sum = _mm_add_ps(sum, _mm_mul_ps(_mm_loadu_ps(&celosia::style::tones::colors[which].x), _mm_shuffle_ps(much, _mm_unpacklo_ps(much, of_alpha), _MM_SHUFFLE(1, 0, 0, 0))));
	}
	return _mm_mul_ps(sum, _mm_setr_ps(1.f, 1.f, 1.f, celosia::style::opacity));
#else
	t_vec4 out(tone.add[0], tone.add[1], tone.add[2], tone.add[3]);
	for (int i = 0; i < role_count; i++) {
		if (tone.color[i] == 0.f && tone.opacity[i] == 0.f)
			continue;
		const t_vec4& c = celosia::style::tones::colors[i];
		out.x += c.x * tone.color[i];
		out.y += c.y * tone.color[i];
		out.z += c.z * tone.color[i];
		out.w += c.w * tone.opacity[i];
	}
	out.w *= celosia::style::opacity;
	return out;
#endif
}
t_vec4 t_tone::get() const { return mixed(*this); }
t_tone::operator t_rgba() const { return packed(mixed(*this)); }
