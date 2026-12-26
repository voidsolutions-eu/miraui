#pragma once

#include "types.h"
#include <cmath>
#if defined(__SSE2__) || defined(_M_X64)
#define CELOSUI_SSE
#include <emmintrin.h>
#endif

// four numbers at once where the processor can do that, a color or a rect's min and max. the results are the same as one after
// the other. it's for what's done many times in every frame

namespace celosia {
	struct t_four {
#ifdef CELOSUI_SSE
		__m128 n;
		t_four(__m128 n) : n(n) {}
		t_four(float a, float b, float c, float d) : n(_mm_setr_ps(a, b, c, d)) {} // from the registers they're in. read from where they were just written one by one the processor would have to wait for that
		t_four(const t_vec4& v) : n(_mm_movelh_ps(half(&v.x), half(&v.z))) {} // half and half, that's how one comes from a function
		operator t_vec4() const { t_vec4 out; _mm_storeu_ps(&out.x, n); return out; }
		float left() const { return _mm_cvtss_f32(n); }
		float right() const { return _mm_cvtss_f32(_mm_movehl_ps(n, n)); }
		static __m128 half(const float* of) { return _mm_castpd_ps(_mm_load_sd((const double*)of)); }
#else
		float n[4];
		t_four(float a, float b, float c, float d) : n{ a, b, c, d } {}
		t_four(const t_vec4& v) : n{ v.x, v.y, v.z, v.w } {}
		operator t_vec4() const { return { n[0], n[1], n[2], n[3] }; }
		float left() const { return n[0]; }
		float right() const { return n[2]; }
#endif
		t_four(const t_vec2& a, const t_vec2& b) : t_four(a.x, a.y, b.x, b.y) {}
	};

	inline t_rgba packed(const t_four& color) { // the numbers a t_color makes of it
#ifdef CELOSUI_SSE
		const __m128 inside = _mm_min_ps(_mm_max_ps(color.n, _mm_setzero_ps()), _mm_set1_ps(1.f));
		const __m128i whole = _mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(inside, _mm_set1_ps(255.f)), _mm_set1_ps(0.5f)));
		const __m128i half = _mm_packs_epi32(whole, whole);
		return (t_rgba)_mm_cvtsi128_si32(_mm_packus_epi16(half, half));
#else
		return t_color::one_by_one(color);
#endif
	}

	inline bool closer_than(float by, const t_four& a, const t_four& b) { // all four of them
#ifdef CELOSUI_SSE
		return _mm_movemask_ps(_mm_cmplt_ps(_mm_andnot_ps(_mm_set1_ps(-0.f), _mm_sub_ps(a.n, b.n)), _mm_set1_ps(by))) == 15;
#else
		return fabsf(a.n[0] - b.n[0]) < by && fabsf(a.n[1] - b.n[1]) < by && fabsf(a.n[2] - b.n[2]) < by && fabsf(a.n[3] - b.n[3]) < by;
#endif
	}
}
