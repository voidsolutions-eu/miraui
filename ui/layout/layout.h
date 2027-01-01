#pragma once
#include <initializer_list>
#include <type_traits>

// where widgets go, when one under the other isn't it. each cell is a function that adds what's in it, a cell can have a
// row or a column in it again:
//   layout::row({ layout::fit(), layout::grow(), layout::fixed(90.f) },
//       [&] { widgets::text("Name"); },
//       [&] { widgets::text_box("##name", &name); }, // widgets are as wide as their cell
//       [&] { widgets::button("Save"); });
// sizes are at scale 1. between cells is style::layout::gap, and style::layout::align says where in a row the lower ones go
namespace mira::layout {
	struct t_edges;
	struct t_size {
		float size = 0.f, grows = 0.f; // grows: its share of what the others leave
		float min = 0.f, max = FLT_MAX;
		bool fits = false;
		float* user = nullptr; // what the user makes of it, see resizable()
		const char* label = nullptr;
		const t_edges* edges = nullptr;
	};
	constexpr t_size fixed(float size) { return { .size = size }; }
	constexpr t_size grow(float share = 1.f, float min = 0.f, float max = FLT_MAX) { return { .grows = share, .min = min, .max = max }; }
	constexpr t_size fit(float min = 0.f, float max = FLT_MAX) { return { .min = min, .max = max, .fits = true }; } // as big as what's in it
	// as big as the user wants it, they pull at the edge between it and the next cell, or go there with tab and use the arrows. the others keep
	// their least, and while there's less room than that it gets smaller without forgetting what it was. to have it the next time the app runs:
	//   static float side = 220.f;
	//   variables::keep("side", &side);
	//   layout::row({ layout::resizable(&side, 120.f), layout::grow(1.f, 300.f) }, files, editor);
	// label is what screen readers and tests call the edge, "Width" or "Height" when there's only one of them
	t_size resizable(float* size, float min = 40.f, float max = FLT_MAX, const char* label = nullptr);

	struct t_cell { // a function with what it captured, which only has to be there during the call
		void* data;
		void (*call)(void* data);
		void operator()() const { call(data); }
	};
	template<class T> t_cell cell(T& fill) { return { (void*)std::addressof(fill), [](void* data) { (*(std::remove_reference_t<T>*)data)(); } }; }

	struct t_edges { // what resizable() does, which an app that doesn't use it doesn't have
		void (*share)(const t_size* sizes, int count, float room, bool across, float* out); // in place of share()
		void (*add)(const t_size* sizes, int count, const t_rect& all, bool across, const float* out); // what's pulled at, once the cells are laid out
	};
	void share(const t_size* sizes, int count, float room, float* out); // how much of the room each gets, in pixels. out: those that don't grow have theirs in there already
	void row(const t_size* sizes, const t_cell* cells, int count);                  // side by side, over the width there is. 32 cells at most, like column()
	void column(const t_size* sizes, const t_cell* cells, int count, float height); // one under the other, 0 is the height that's left. for a header, what's between and a footer

	template<class... T> void row(std::initializer_list<t_size> sizes, T&&... fill) {
		const t_cell cells[] = { cell(fill)... };
		assert(sizes.size() == sizeof...(fill) && "a size for each cell");
		row(sizes.begin(), cells, smaller((int)sizes.size(), (int)sizeof...(fill)));
	}
	template<class... T> void column(std::initializer_list<t_size> sizes, T&&... fill) {
		const t_cell cells[] = { cell(fill)... };
		assert(sizes.size() == sizeof...(fill) && "a size for each cell");
		column(sizes.begin(), cells, smaller((int)sizes.size(), (int)sizeof...(fill)), 0.f);
	}

	// as many columns of the same width as fit without one getting narrower than min_width, filled row by row:
	//   layout::grid(140.f, (int)files.size(), [&](int i) { widgets::button(files[i].c_str()); });
	void grid(float min_width, int count, void (*fill)(void* data, int index), void* data);
	template<class T> requires std::is_invocable_v<T&, int>
	void grid(float min_width, int count, T&& fill) {
		grid(min_width, count, [](void* data, int index) { (*(std::remove_reference_t<T>*)data)(index); }, (void*)std::addressof(fill));
	}

	// one after the other in as many lines as it takes, each as wide as what's in it: tags, files, buttons that don't all fit next to
	// each other. between lines is the same gap as in them:
	//   layout::flow((int)tags.size(), [&](int i) { if (widgets::button(tags[i].c_str())) picked = i; });
	void flow(int count, void (*fill)(void* data, int index), void* data);
	template<class T> requires std::is_invocable_v<T&, int>
	void flow(int count, T&& fill) {
		flow(count, [](void* data, int index) { (*(std::remove_reference_t<T>*)data)(index); }, (void*)std::addressof(fill));
	}

	// what fill adds is one thing that can change places: a card, a tag, a preset. when it has another one than in the last frame it goes there
	// over a moment, and one that's new among others fades in. label is what it's told apart by, so it stays the same wherever it is. what the
	// widgets in it remember goes along with it:
	//   layout::grid(220.f, (int)cards.size(), [&](int i) {
	//       layout::glides(cards[i].name.c_str(), [&] { draw(cards[i]); });
	//   });
	// only its place among the others counts. it's no other one when all of them are somewhere else, by scrolling or by what's above them. with
	// less motion it's there at once, style::themes::active.glide says how fast it goes
	struct t_glide_options {
		bool anywhere = false; // it can come from another surface too: a card that goes to another column. there's only one with that label in the window then
	};
	void glide_cell(const char* label, const t_cell& fill, const t_glide_options& options);
	void glide_cell(int number, const t_cell& fill, const t_glide_options& options);
	template<class T> requires std::is_invocable_v<T&>
	void glides(const char* label, T&& fill, const t_glide_options& options = {}) { glide_cell(label, cell(fill), options); }
	template<class T> requires std::is_invocable_v<T&>
	void glides(int number, T&& fill, const t_glide_options& options = {}) { glide_cell(number, cell(fill), options); }

	struct t_columns { // of a grid, in the room there is now
		int count;
		float width, gap;
		float left(int column) const { return rounded((width + gap) * column); }
		float right(int column) const { return rounded((width + gap) * column + width); }
	};
	t_columns columns(float min_width);

	// how big something would be, without drawing it: a card around text, a panel that has to know its height first. what's in it
	// can't be used meanwhile, so run the same function again to have it. width 0 is the width there is
	t_vec2 measure_cell(const t_cell& fill, float width);
	template<class T> requires std::is_invocable_v<T&>
	t_vec2 measure(T&& fill, float width = 0.f) { return measure_cell(cell(fill), width); }
}
