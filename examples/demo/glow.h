#pragma once
#include "../../ui/ui.h"

// draws soft dots, thousands of them with one draw call: all of them are pieces of the same small picture.
// nothing else may be drawn into the same list while there's one of these
namespace demo {
	using namespace celosia;

	void glow_images();

	class t_brush {
	public:
		explicit t_brush(t_drawlist* drawlist);
		~t_brush();
		t_brush(const t_brush&) = delete;

		void dot(const t_vec2& center, float radius, t_rgba color) { quad(center - t_vec2(radius, radius), center + t_vec2(radius, radius), color); }
		void quad(const t_vec2& min, const t_vec2& max, t_rgba color); // a dot that isn't round

	private:
		void room(int indices, int vertices) {
			if (index_room < indices || vertex_room < vertices)
				more();
		}
		void more();
		void give_back();

		t_drawlist* drawlist;
		t_vertex* vertex = nullptr;
		t_index* index = nullptr;
		int next = 0, vertex_room = 0, index_room = 0;
	};
}
