#pragma once

#include "resources/typeface.h"
#include <cstdio>

// Dear ImGui's names for what's in types.h, basics.h, draw_list.h and typeface.h, for code that was written with them. nothing in mira uses them

using ImVec2 = mira::t_vec2;
using ImVec4 = mira::t_vec4;
using ImColor = mira::t_color;
using ImRect = mira::t_rect;
using ImGuiID = mira::t_id;
using ImU32 = mira::t_rgba;
using ImTextureID = mira::t_texture;
using ImFont = mira::t_typeface;
using ImDrawList = mira::t_drawlist; // its functions go by both names, but its buffers are vertices, indices and draws
using ImDrawVert = mira::t_vertex;
using ImDrawIdx = mira::t_index;
using ImDrawCmd = mira::t_draw;
using ImDrawData = mira::t_draw_data;
using ImDrawFlags = int;
enum : int {
	ImDrawFlags_None = 0,
	ImDrawFlags_Closed = 1 << 0,
	ImDrawFlags_RoundCornersTopLeft = 1 << 4,
	ImDrawFlags_RoundCornersTopRight = 1 << 5,
	ImDrawFlags_RoundCornersBottomLeft = 1 << 6,
	ImDrawFlags_RoundCornersBottomRight = 1 << 7,
	ImDrawFlags_RoundCornersNone = 1 << 8,
	ImDrawFlags_RoundCornersTop = ImDrawFlags_RoundCornersTopLeft | ImDrawFlags_RoundCornersTopRight,
	ImDrawFlags_RoundCornersBottom = ImDrawFlags_RoundCornersBottomLeft | ImDrawFlags_RoundCornersBottomRight,
	ImDrawFlags_RoundCornersLeft = ImDrawFlags_RoundCornersTopLeft | ImDrawFlags_RoundCornersBottomLeft,
	ImDrawFlags_RoundCornersRight = ImDrawFlags_RoundCornersTopRight | ImDrawFlags_RoundCornersBottomRight,
	ImDrawFlags_RoundCornersAll = ImDrawFlags_RoundCornersTop | ImDrawFlags_RoundCornersBottom,
};
#define ImDrawCallback_ResetRenderState mira::reset_drawing

#define IM_COL32(R, G, B, A) mira::rgba((R), (G), (B), (A))
#define IM_COL32_WHITE mira::white
#define IM_COL32_BLACK mira::rgba(0, 0, 0)
#define IM_COL32_BLACK_TRANS 0u
#define IM_COL32_R_SHIFT 0
#define IM_COL32_G_SHIFT 8
#define IM_COL32_B_SHIFT 16
#define IM_COL32_A_SHIFT 24
#define IM_COL32_A_MASK 0xFF000000u
#define IM_PI mira::pi
#define IM_TRUNC(VALUE) mira::whole((float)(VALUE))
#define IM_ROUND(VALUE) mira::rounded((float)(VALUE))
#define IM_ARRAYSIZE(ARRAY) ((int)(sizeof(ARRAY) / sizeof(*(ARRAY))))
#define IM_ASSERT(WHAT) assert(WHAT)
#define ImFormatString snprintf

template<class T> constexpr T ImMin(T a, T b) { return mira::smaller(a, b); }
template<class T> constexpr T ImMax(T a, T b) { return mira::larger(a, b); }
template<class T> constexpr T ImClamp(T value, T low, T high) { return mira::clamp(value, low, high); }
template<class T> constexpr T ImLerp(T a, T b, float t) { return mira::lerp(a, b, t); }
constexpr ImVec2 ImLerp(const ImVec2& a, const ImVec2& b, const ImVec2& t) { return mira::lerp(a, b, t); }
constexpr float ImSaturate(float value) { return mira::saturate(value); }
constexpr float ImTrunc(float value) { return mira::whole(value); }
constexpr ImVec2 ImTrunc(const ImVec2& value) { return mira::whole(value); }
inline float ImFloor(float value) { return floorf(value); }
inline ImVec2 ImFloor(const ImVec2& value) { return mira::floored(value); }
constexpr float ImLengthSqr(const ImVec2& value) { return mira::length_squared(value); }
constexpr float ImDot(const ImVec2& a, const ImVec2& b) { return mira::dot(a, b); }
inline float ImFabs(float value) { return fabsf(value); }
inline float ImSqrt(float value) { return sqrtf(value); }
inline float ImFmod(float a, float b) { return fmodf(a, b); }
inline float ImPow(float a, float b) { return powf(a, b); }
inline float ImSin(float value) { return sinf(value); }
inline float ImCos(float value) { return cosf(value); }

inline ImGuiID ImHashStr(const char* text, size_t size = 0, ImGuiID seed = 0) { return mira::hash(size ? std::string_view(text, size) : std::string_view(text), seed); }
inline ImGuiID ImHashData(const void* data, size_t size, ImGuiID seed = 0) { return mira::hash_bytes(data, size, seed); }

namespace ImGui {
	inline ImVec4 ColorConvertU32ToFloat4(ImU32 color) { return ImColor(color); }
	inline ImU32 ColorConvertFloat4ToU32(const ImVec4& color) { return mira::packed(color); }
	inline void ColorConvertRGBtoHSV(float r, float g, float b, float& h, float& s, float& v) { mira::to_hsv(r, g, b, h, s, v); }
	inline void ColorConvertHSVtoRGB(float h, float s, float v, float& r, float& g, float& b) { mira::from_hsv(h, s, v, r, g, b); }
}
