#pragma once
#include "demo.h"
#include "sigil.h"

// what all pages share: the sigil that's on the press, the ink, and the paper it goes on
namespace demo {
	struct t_ink { // of the shader "press"
		style::t_tone paper = style::tones::background, ink = style::tones::text, hot = style::tones::accent;
		float dots = 1.f, misprint = 1.4f, clouds = 1.f, engraved = 1.f, chrome = 0.f, glow = 0.f, fallen = 0.f;
	};
	struct t_stamp { t_sigil sigil; t_vec2 pos; float size; double born; }; // pos from the middle of the sheet

	struct t_press {
		uint32_t seed = 1;
		std::string word;       // what it was made from, empty when it was a number
		std::string name = name_of(1);
		t_sigil sigil;
		uint32_t grown = 0;     // the seed of that one
		double born = 0.0;      // when the pen began
		double rolled = -1.0;   // when the roller began, below 0 it isn't there
		std::vector<t_stamp> stamps;
		t_smear smear;
		float pace = 1.f, reach = 30.f;
		t_ink ink;
		uint32_t dice = 1;
		double time = 0.0, last_time = -1.0;
		float step = 0.f;
		t_vec2 wave_from;
		float wave_age = 1.f, wave_strength = 1.f;
		std::string page; // the one that's open, to know when another one is
	};
	inline t_press press;

	void cut(uint32_t seed, std::string_view word = {}); // a new one, the pen draws it
	void cut_any();
	const t_sigil& sigil();        // the one that's on the press
	float age_of(double born);     // seconds, all of them for who wants less motion
	t_print fitted(const t_sigil& sigil, const t_rect& rect); // as large as it gets in there

	// what the window is printed with, on the page Look
	struct t_sheet {
		const char* name, * about;
		style::themes::t_theme theme;
		float chrome = 0.f, glow = 0.f;
		uint32_t shown = 1; // the sigil on its card
	};
	inline t_sheet sheets[] = { { "Paper", "Red and black" }, { "Ink", "The other way round" }, { "Phosphor", "A tube from 1981" }, { "Oxide", "Black on red" }, { "Glass", "No press at all" } };
	void choose(int sheet, bool instant = false);
	void spill(int sheet, t_vec2 from); // the same, in a blot that spreads from there
	int chosen_sheet();

	// a print: plate() begins one, what's drawn after it is ink (see draw_sigil()), and print() puts it on paper
	t_rect plate(const t_rect& rect, bool inverted = false); // on whole pixels, that's what it returns
	void print(const t_rect& plate, const t_ink& ink = press.ink, bool lingers = false); // lingers: on a tube it fades slowly where it was
	t_rgba on_plate(float ink, float fresh = 0.f);
	float words(const t_vec2& pos, const char* text, float size, t_rgba color); // on the plate, how wide they are

	float roll(); // 0 to 1
	inline float roll(float from, float to) { return from + (to - from) * roll(); }
}
