// precompiled header, force-included into every project source file (the backends and the font data don't use it)
// only add headers that rarely change here, editing this file rebuilds everything

#pragma once
#define _CRT_SECURE_NO_WARNINGS

#ifdef _WIN32
#include <windows.h>
#include <d3d11.h>
#include <dwmapi.h>
#endif

#include <cassert>
#include <cfloat>
#include <cstring>
#include <iostream>
#include <array>
#include <cstdint>
#include <cmath>
#include <string>
#include <string_view>
#include <unordered_map>
#include <map>
#include <vector>

#include "basics.h"
#include "resources/typeface.h"

// the types and the small functions go by their own names in the whole library
using mira::t_id, mira::t_rgba, mira::t_texture, mira::t_drawlist, mira::t_typeface, mira::t_character;
using mira::t_buffer, mira::t_vertex, mira::t_index, mira::t_draw, mira::t_draw_data, mira::t_draw_frame, mira::reset_drawing, mira::widest_line;
using mira::t_vec2, mira::t_vec4, mira::t_color, mira::t_rect;
using mira::smaller, mira::larger, mira::clamp, mira::lerp, mira::saturate;
using mira::whole, mira::rounded, mira::floored, mira::length_squared, mira::dot, mira::pi;
using mira::rgba, mira::white, mira::packed, mira::to_hsv, mira::from_hsv;
using mira::hash, mira::hash_bytes, mira::hash_of;
using mira::last_character, mira::no_character, mira::read_character, mira::write_character;
using mira::count;
