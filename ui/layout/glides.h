#pragma once

// what glides() is made of, for the layouts and lists that things can change places in
namespace celosia::layout {
	class t_group { // the places of what's added up to its end are counted from where it begins: a flow, a grid, a list
	public:
		t_group();                              // it begins at the cursor
		t_group(t_id id, float x, double y);    // or there in what's in the surface
		~t_group() { surface->group = before; }
		t_group(const t_group&) = delete;
	private:
		core::t_surface* const surface;
		const core::t_surface::t_group before;
	};

	class t_glide { // what's added up to its end is as far from its place as it still has to go
	public:
		explicit t_glide(t_id id);
		~t_glide();
		t_glide(const t_glide&) = delete;
	private:
		void move(t_vec2 by);
		core::t_surface* surface = nullptr; // null when it does nothing
		core::t_surface::t_group group;     // the one it's in
		double cut = 0.0;
		t_vec2 begins, content_max, by;
		float shows = 1.f;
		bool covered = false;
		int which = -1, vertices = 0, areas = 0;
	};

	// what was dragged was let go of there, it sets off from there in the frame after that one
	struct t_let_go {
		t_id id = 0;             // of its t_glide
		t_vec2 pos;              // its top left
		int frame = -2;
		bool only_moved = false; // only when it got another place by it
	};
	inline t_let_go let_go;
}
