#pragma once
#include "../ui.h"

// what the shaders with a memory remember. a shader has one for each place it's drawn in: two pictures with four 16 bit floats in every
// pixel. a step draws what the shader makes of the newest one into the other. there are as many a second as the shader's fps says,
// whatever the display does, so it moves the same everywhere, and none anymore once nothing changes from one to the next.
// all of this is only in an app that has such a shader, the first t_fill of one calls effects::remember()

namespace celosia::effects {
	struct t_memory {
		void* newest = nullptr; // first, the renderers read it through the t_texture: the picture its last step drew. null as long as there's none
		std::unique_ptr<void, void (*)(void*)> pictures = { nullptr, nullptr }; // both of them, the renderer's
		t_id id = 0;
		int device = 0;         // platform::devices_restored, they're gone when it's another one
		int version = 0;        // t_shader::reloaded, what's in them can mean something else after that
		int frame = 0;          // the last one it was drawn in
		double used = 0.0;      // ui::time then

		// as of its last step
		bool fresh = true;      // there was none yet
		double time = 0.0;      // the shaders', each one goes on by its length
		t_vec2 mouse, mouse_was; // like t_inputs::mouse
		t_vec2 area;            // what the pictures show, in units of a ui at scale 1
		float margin = 0.f;     // what of that is around the shape, for one that draws outside
		int width = 0, height = 0; // of the newest

		// for the next ones
		double length = 0.0;    // in seconds, 0: there's one in every frame
		int due = 0;            // they're taken when the shape shows
		float outside = 0.f, grid = 1.f; // in framebuffer pixels
		std::vector<float> given; // everything but the time and the mouse
		int quiet = 0;          // steps in a row that were given the same
		int asks_at = 0;        // when there were that many it's asked if they still change anything
		bool asked = false;     // the answer is on its way
		bool outdated = false;  // but it's about a step from before something else was given
		bool still = false;     // they don't
	};

	struct t_step { // of this frame's
		t_memory* memory;
		int command;       // the one of effects::commands that shows it
		int first;         // its constants in effects::constants, as many as the command has
		int width, height; // of the picture it draws
		bool asks;         // platform::memory_changes() will know if it changed anything
	};
	inline std::vector<t_step> steps; // in the order they're drawn. what reads what's behind it draws its own right before it's drawn itself

	enum e_shows : char { shows_not, shows_same, shows_new, shows_maybe_new }; // one of effects::commands in the parts of the frame that are drawn: with the same behind it as before or something else, or that isn't known

	struct t_memories { // for the rest of the library, see memory.cpp
		void (*new_frame)();
		t_memory* (*find)(const t_shader& shader, t_vec2 min, t_vec2 max); // of the one that's drawn there now. null when it can't have one
		void (*ask)(t_memory& memory, t_command& command, const t_fill& fill, t_inputs& in); // how many steps it takes, everything it's given is there
		bool (*again)(t_command& command); // finds the memory of one from another frame, false when it's gone
		void (*plan)(std::vector<e_shows>& shows); // works out the frame's steps
	};
	inline const t_memories* memories = nullptr; // null when the app has no such shader

	int memory_slot(const t_shader& shader); // which one of t_command::textures it is
}

namespace celosia::platform { // glfw/memory_vulkan.cpp and win32/memory_d3d11.cpp
	void start_memories();                                             // there will be some
	bool fit_memory(effects::t_memory& memory, int width, int height); // makes room for a step that's as big. false when there isn't any
	int memory_changes(effects::t_memory& memory);                     // the last step that was asked did, 0: it didn't, -1: the gpu isn't there yet
}
