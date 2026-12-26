#include "glow.h"

using namespace celosia;

static constexpr int tile = 32;
static constexpr float edge = 0.5f / tile;

void demo::glow_images() {
	static std::vector<unsigned char> png;
	std::vector<unsigned char> rgba(tile * tile * 4, 255);
	for (int y = 0; y < tile; y++)
		for (int x = 0; x < tile; x++) { // a small bright middle with light around it
			const float across = (x + 0.5f) / tile * 2.f - 1.f, down = (y + 0.5f) / tile * 2.f - 1.f, away = sqrtf(across * across + down * down);
			const float alpha = saturate(1.f - away) * (0.75f * expf(-away * away * 14.f) + 0.25f * expf(-away * 2.f)) * 1.25f;
			rgba[(y * tile + x) * 4 + 3] = (unsigned char)(saturate(alpha) * 255.f + 0.5f);
		}
	png = resources::images::png(rgba, tile, tile);
	resources::images::add("glow", png.data(), (int)png.size());
}

demo::t_brush::t_brush(t_drawlist* drawlist) : drawlist(drawlist) { drawlist->push_texture(resources::images::get("glow").texture); }

demo::t_brush::~t_brush() {
	give_back();
	drawlist->pop_texture();
}

void demo::t_brush::give_back() {
	if (vertex)
		drawlist->give_back(index_room, vertex_room);
}

void demo::t_brush::more() {
	give_back();
	vertex_room = 8192, index_room = 16384;
	const t_drawlist::t_room room = drawlist->reserve(index_room, vertex_room);
	vertex = room.vertices, index = room.indices, next = room.first;
}

void demo::t_brush::quad(const t_vec2& min, const t_vec2& max, t_rgba color) {
	room(6, 4);
	vertex[0] = { min, t_vec2(edge, edge), color };
	vertex[1] = { t_vec2(max.x, min.y), t_vec2(1.f - edge, edge), color };
	vertex[2] = { max, t_vec2(1.f - edge, 1.f - edge), color };
	vertex[3] = { t_vec2(min.x, max.y), t_vec2(edge, 1.f - edge), color };
	for (const int corner : { 0, 1, 2, 0, 2, 3 })
		*index++ = (t_index)(next + corner);
	vertex += 4, next += 4, vertex_room -= 4, index_room -= 6;
}
