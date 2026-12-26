#pragma once

#include "draw_list.h"
#include <array>
#include <bit>
#include <cstring>
#if defined(__SSE2__) || defined(_M_X64)
#define CELOSUI_SSE
#include <emmintrin.h>
#endif

// letters, pictures and round corners are all quads, writing them is a good part of what a frame takes. so it's done four numbers at
// once where the processor can, with the same results

namespace celosia::quads {
	struct t_four { // numbers, a rect's min and max mostly
#ifdef CELOSUI_SSE
		__m128 n;
		t_four(__m128 n) : n(n) {}
		t_four(float a, float b, float c, float d) : n(_mm_setr_ps(a, b, c, d)) {} // from the registers they're in. read from where they were just written one by one the processor would have to wait for that
		float left() const { return _mm_cvtss_f32(n); }
		float right() const { return _mm_cvtss_f32(_mm_movehl_ps(n, n)); }
#else
		float n[4];
		t_four(float a, float b, float c, float d) : n{ a, b, c, d } {}
		float left() const { return n[0]; }
		float right() const { return n[2]; }
#endif
		t_four(const t_vec2& a, const t_vec2& b) : t_four(a.x, a.y, b.x, b.y) {}
	};
	inline t_four moved(const t_four& rect, float scale, float x, float y) {
#ifdef CELOSUI_SSE
		return _mm_add_ps(_mm_mul_ps(rect.n, _mm_set1_ps(scale)), _mm_setr_ps(x, y, x, y));
#else
		return { x + rect.n[0] * scale, y + rect.n[1] * scale, x + rect.n[2] * scale, y + rect.n[3] * scale };
#endif
	}

	// one's vertices, around it from the corner that's in min. place and uv: min and max
	inline void write(t_vertex* to, const t_four& place, const t_four& uv, t_rgba color) {
#ifdef CELOSUI_SSE
		static_assert(sizeof(t_vertex) == 20 && offsetof(t_vertex, uv) == 8);
		_mm_storeu_ps(&to[0].pos.x, _mm_movelh_ps(place.n, uv.n));
		_mm_storeu_ps(&to[1].pos.x, _mm_shuffle_ps(place.n, uv.n, _MM_SHUFFLE(1, 2, 1, 2)));
		_mm_storeu_ps(&to[2].pos.x, _mm_movehl_ps(uv.n, place.n));
		_mm_storeu_ps(&to[3].pos.x, _mm_shuffle_ps(place.n, uv.n, _MM_SHUFFLE(3, 0, 3, 0)));
		to[0].color = to[1].color = to[2].color = to[3].color = color;
#else
		for (int i = 0; i < 4; i++) {
			const int x = i == 1 || i == 2 ? 2 : 0, y = i < 2 ? 1 : 3;
			to[i] = { t_vec2(place.n[x], place.n[y]), t_vec2(uv.n[x], uv.n[y]), color };
		}
#endif
	}

	// four vertices next to each other in a grid, which has its columns at x and u
	inline void write_row(t_vertex* to, const t_four& x, const t_four& u, float y, float v, t_rgba color) {
#ifdef CELOSUI_SSE
		const __m128 ys = _mm_set1_ps(y), vs = _mm_set1_ps(v);
		const __m128 left = _mm_unpacklo_ps(x.n, ys), right = _mm_unpackhi_ps(x.n, ys), left_uv = _mm_unpacklo_ps(u.n, vs), right_uv = _mm_unpackhi_ps(u.n, vs);
		_mm_storeu_ps(&to[0].pos.x, _mm_movelh_ps(left, left_uv));
		_mm_storeu_ps(&to[1].pos.x, _mm_movehl_ps(left_uv, left));
		_mm_storeu_ps(&to[2].pos.x, _mm_movelh_ps(right, right_uv));
		_mm_storeu_ps(&to[3].pos.x, _mm_movehl_ps(right_uv, right));
		to[0].color = to[1].color = to[2].color = to[3].color = color;
#else
		for (int i = 0; i < 4; i++)
			to[i] = { t_vec2(x.n[i], y), t_vec2(u.n[i], v), color };
#endif
	}

	// indices four at a time, as one number. what's added is small enough that none of them goes over into the next
	using t_indices = std::array<t_index, 4>;
	constexpr uint64_t packed(const t_indices& of) { return std::bit_cast<uint64_t>(of); }

	inline void write_indices(t_index* to, const uint64_t* pattern, int count, t_index first) { // from the vertex first on. there are two left for the last one when it isn't a multiple of four
		const uint64_t from = first * 0x0001000100010001u;
		for (; count >= 4; count -= 4, to += 4, pattern++) {
			const uint64_t four = *pattern + from;
			memcpy(to, &four, sizeof(four));
		}
		if (count) {
			const uint64_t two = *pattern + from;
			memcpy(to, &two, sizeof(two) / 2);
		}
	}

	inline constexpr uint64_t two_quads[] = { packed({ 0, 1, 2, 0 }), packed({ 2, 3, 4, 5 }), packed({ 6, 4, 6, 7 }) };
	inline void write_indices(t_index* to, int count, t_index first) { // of that many quads, one after the other
		for (; count >= 2; count -= 2, to += 12, first += 8)
			write_indices(to, two_quads, 12, first);
		if (count)
			write_indices(to, two_quads, 6, first);
	}
}
