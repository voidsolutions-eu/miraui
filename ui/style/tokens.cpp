#include "../ui.h"
#include "../render/quads.h"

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

t_vec4 t_tone::get() const { // most have only one of them in it. which ones is found out four at a time
	t_vec4 out(add[0], add[1], add[2], add[3]);
	int i = 0;
#ifdef CELOSUI_SSE
	__m128 sum = _mm_loadu_ps(add);
	const __m128 none = _mm_setzero_ps();
	for (; i + 4 <= role_count; i += 4)
		for (unsigned int in = _mm_movemask_ps(_mm_or_ps(_mm_cmpneq_ps(_mm_loadu_ps(color + i), none), _mm_cmpneq_ps(_mm_loadu_ps(opacity + i), none))); in; in &= in - 1) {
			const int which = i + std::countr_zero(in);
			sum = _mm_add_ps(sum, _mm_mul_ps(_mm_loadu_ps(&tones::colors[which].x), _mm_setr_ps(color[which], color[which], color[which], opacity[which])));
		}
	_mm_storeu_ps(&out.x, sum);
#endif
	for (; i < role_count; i++) {
		if (color[i] == 0.f && opacity[i] == 0.f)
			continue;
		const t_vec4& c = tones::colors[i];
		out.x += c.x * color[i];
		out.y += c.y * color[i];
		out.z += c.z * color[i];
		out.w += c.w * opacity[i];
	}
	out.w *= style::opacity;
	return out;
}
