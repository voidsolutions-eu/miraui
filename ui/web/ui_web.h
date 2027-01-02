#pragma once

#include "../effects/memory.h"
#include <GLES3/gl3.h>

// mira::platform in a browser: a canvas is the window, the page it's in is the screen, and webgl 2 draws into it. row 0 of everything that's
// drawn into is its top one, like for the other renderers, so the shaders are the same. only what goes onto the page is turned around

namespace mira_web {
	[[noreturn]] void run(void (*window)()); // the browser calls for the frames from now on, ui::run() ends with this
	mira::ui::t_state* current_window();     // the one that's worked with, as page.js knows it. null is the first one
	void forget_typed();                     // the text field has something else in it than readers_web.cpp told it

	struct t_program { // a vertex and a pixel shader. the browser makes them in the background, the first use() waits for it
		bool start(GLuint vertices, const void* pixels, size_t size); // vertices: renderer::place or renderer::cover
		bool use(std::string* printed = nullptr); // what's drawn from now on, false when there's something wrong with it. that's in printed then, or on the console
		void destroy();
	private:
		GLuint id = 0, pixels = 0;
		bool ready = false, broken = false;
	};

	struct t_picture { // a texture that can be drawn into
		GLuint texture = 0, target = 0;
		int width = 0, height = 0;
		bool create(GLenum format, int width, int height, int levels = 1); // false when it's too big
		void destroy();
	};

	namespace textures { // the renderer's own handle of a t_texture, its name and whether it only has an alpha
		inline void* native(GLuint name, bool mask = false) { return (void*)((uintptr_t)name << 1 | (mask ? 1 : 0)); }
		inline GLuint name(const void* native) { return (GLuint)((uintptr_t)native >> 1); }
		inline bool is_mask(const void* native) { return ((uintptr_t)native & 1) != 0; }
		bool fits(int width, int height); // the browser takes one that big
		void make(GLuint* name, bool levels = false); // it's the one that's bound then. read smoothly, and past its edges it's what's at the edge
	}

	namespace webgl { // the context and the window's frames, see canvas_webgl.cpp
		// the window's that is being worked with
		inline t_picture canvas;   // what frames are drawn into, it always has the last one. the page gets a copy
		inline bool blank = true;  // nothing was drawn into it yet

		inline void* context = nullptr;   // emscripten's handle of it
		bool create_device(bool on_page); // one for all windows. false when the browser has no webgl 2
		void destroy_device();
		bool create_frames(t_vec2 size);
		void destroy_frames();
		void begin_frame(); // plans it, and clears what's going to be drawn again
		void show(mira::ui::t_state* window); // the canvas, on the page. null is the first one
		void begin_timer(); // around a frame, for platform::frame_stats.gpu_ms
		void end_timer();
	}

	namespace renderer { // draws the draw lists, for all windows. see renderer_webgl.cpp
		inline GLuint place = 0, cover = 0; // the vertex shaders
		enum { effect_block, batch_block, placing_block }; // where each shader finds its constants
		bool create(); // false when it only got halfway
		void destroy();
		bool draw(const t_draw_data& data); // what core::drawing::plan() made of it, into the canvas. false when there's no memory for it
		void vertices_begin(); // the canvas and the draw lists' vertices are what's drawn with again after a cover
		void cover_begins();   // cover.hlsl's triangle over other pictures than the canvas comes next, or over it before draw()
		void draw_into(const t_picture& picture);
		void blend(bool on);   // or the shader's output replaces what's there
		void use_texture(int unit, GLuint name);
		GLuint compile(GLenum kind, const void* code, size_t size);
	}

	namespace effect_renderer { // webgl's side of mira::effects, see effects_webgl.cpp
		bool create(); // what all windows share
		void destroy();
		void update_backdrop(); // before each frame, keeps the window's backdrop the size of the canvas
		void destroy_window();  // what a window has of its own
		void upload_constants(); // of all of the frame's effects, before it's drawn
		void clear(const mira::core::changes::t_region& parts); // of what's drawn into
		struct t_memories { // for shaders that have one, see memory_webgl.cpp
			void (*draw)(const mira::effects::t_step& step); // the program and its constants are set
			void (*destroy)();
		};
		inline const t_memories* memories = nullptr; // null when the app has no such shader
		void draw_steps(int command = -1); // of effects::steps, that one's or all that don't read what's behind them. the canvas isn't what's drawn into after that
	}
}
