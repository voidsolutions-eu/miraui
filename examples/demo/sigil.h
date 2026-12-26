#pragma once
#include "../../ui/ui.h"

// grows sigils: blades, claws and thorns that a pen draws one after the other, from nothing but a number. the same number is
// always the same sigil. they're a thousand units across with their middle at (0, 0)
namespace demo {
	using namespace celosia;

	struct t_sigil {
		struct t_point {
			t_vec2 pos, side;  // side: one long, to the right of where the pen goes
			float left, right; // how wide it is there
			float born;        // seconds until the pen gets there
			float tip;         // 0 where a stroke begins at the middle, 1 at the furthest end of what grew from it
		};
		struct t_stroke { int first, count; t_rect box; };
		struct t_portal { t_vec2 pos; float radius, inside; }; // a ring to look through, inside is how large another sigil is in it
		std::vector<t_point> points;
		std::vector<t_stroke> strokes;
		std::vector<t_portal> portals;
		t_rect box;       // around all of it
		float done = 0.f; // when the last stroke is drawn
	};
	void grow_sigil(t_sigil& sigil, uint32_t seed, bool portals = false);

	// what can be said about one without growing it
	inline constexpr int sigil_count = 1000000;
	struct t_traits { int claws, eyes, spikes, whips, shards; const char* price; };
	t_traits traits(uint32_t seed);
	std::string name_of(uint32_t seed);
	uint32_t seed_of(std::string_view word); // a number is that one, anything else becomes one
	uint32_t mix(uint32_t seed, uint32_t with);

	// ink that's pushed around with the mouse, and creeps back
	class t_smear {
	public:
		void push(const t_vec2& from, const t_vec2& to, float step);
		void move(const t_rect& room, float step);
		bool wet() const { return !cells.empty() && alive > 0.f; }
		t_vec2 at(const t_vec2& pos) const; // how far what was there has gone

	private:
		struct t_cell { t_vec2 speed, moved; };
		std::vector<t_cell> cells, next;
		t_rect room;
		int across = 0, down = 0;
		float alive = 0.f; // seconds until it's dry
	};

	// draws one the way a printing plate has it, for the shader "press": red is ink, green is how fresh it is, and blue is how far
	// into a stroke it is, for its relief
	struct t_print {
		t_vec2 at;                 // the middle
		float size = 1.f;          // pixels a unit
		float age = FLT_MAX;       // seconds since the pen began
		float bar = FLT_MAX, bar_speed = 1.f; // a roller that's at this height prints it instead, that many pixels a second
		t_vec2 mouse = { -FLT_MAX, -FLT_MAX };
		float reach = 0.f;         // how far the thorns go to it, in pixels
		const t_smear* smear = nullptr;
		bool inverted = false;     // paper on ink
		float circle = 0.f;        // cut off that far from the middle, in pixels
		float heavy = 1.f;         // thicker strokes, for small ones
	};
	void draw_sigil(t_drawlist* drawlist, const t_sigil& sigil, const t_print& print);
}
