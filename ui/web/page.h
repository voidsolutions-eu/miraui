#pragma once

// what's done in javascript, see page.js. positions and sizes are in the display's pixels, a window is known by its ui there. null is the
// app's first one
#include <memory>

namespace mira::ui { class t_state; }
namespace mira::dialog { struct t_pick; }

extern "C" {
	bool miraui_open_page();  // finds the canvas for the first window or makes one, and hears what happens there from now on. true when it's in front of the page, with a place of its own
	void miraui_close_page(); // all of them are gone
	void miraui_start();      // the browser calls miraui_turn() for each frame from now on, see platform_web.cpp
	void miraui_wake();       // the next one is due

	// windows
	void miraui_open_window(mira::ui::t_state* window, bool apart);
	void miraui_close_window(mira::ui::t_state* window);
	void miraui_place(mira::ui::t_state* window, float x, float y, float width, float height); // in the page
	void miraui_show(mira::ui::t_state* window, bool shown);
	void miraui_focus(mira::ui::t_state* window); // in front as well
	void miraui_fullscreen(mira::ui::t_state* window, bool on);
	bool miraui_blurs();      // the page can be blurred behind them, and there's something to see of it
	void miraui_blur(mira::ui::t_state* window, float radius, float rounding);
	void miraui_set_cursor(mira::ui::t_state* window, const char* name);
	void miraui_set_title(const char* title);
	void miraui_preview(mira::ui::t_state* window, float x, float y, float width, float height, float border_size, float rounding, const char* fill, const char* border, float opacity);

	void miraui_take_text(mira::ui::t_state* window, bool takes, unsigned int box, float x, float y, float width, float height); // box: see miraui_describe()
	void miraui_drop_composition(mira::ui::t_state* window);
	void miraui_copy(mira::ui::t_state* window, const char* text);
	void miraui_open_link(const char* address);

	// files. a path leads to the app's own, which are in its memory
	void miraui_pick_files(std::shared_ptr<mira::dialog::t_pick>* pick, int what, bool several, const char* endings, const char* name); // what is its e_what. endings: ".png,.jpg", or everything. miraui_picked() gets the answer
	void miraui_take_drops(mira::ui::t_state* window); // and what's pasted
	void miraui_save_file(const char* path); // the browser puts it where the user finds it
	void miraui_keep_file(const char* path); // until the next visit, when the browser lets the page
	void miraui_kept_file(const char* path); // puts that where it was
	void miraui_say_so(const char* text);    // where the app would be
	char* miraui_argument(int which);        // that it was started with, to be freed. null after the last one
	char* miraui_script();                   // the name of the file the app is in, to be freed

	// for screen readers, see readers_web.cpp. inside and after: where its element goes, in which one and behind which one in there
	void miraui_describe(mira::ui::t_state* window, unsigned int thing, unsigned int inside, unsigned int after, const char* about);
	void miraui_describe_place(mira::ui::t_state* window, unsigned int thing, float x, float y, float width, float height);
	void miraui_forget(mira::ui::t_state* window, unsigned int thing);
	void miraui_keyboard_on(mira::ui::t_state* window, unsigned int thing); // 0 when it's on none of them
	void miraui_place_keyboard(mira::ui::t_state* window);                  // there, or where the last miraui_take_text() said
	void miraui_types_in(mira::ui::t_state* window, unsigned int box, const char* text, int from, int to, unsigned int list, unsigned int row);
	void miraui_announce(const char* text, bool now);

	// webgl
	void* miraui_create_context(bool on_page); // in the first window's canvas, or in one that nobody sees. null when the browser has no webgl 2
	void miraui_destroy_context();
	bool miraui_context_lost();     // the browser took it away
	bool miraui_has_timers();       // it can say how long the gpu takes
	bool miraui_draws_into_floats();
	void miraui_fit_image(mira::ui::t_state* window, int width, int height);              // what the page shows of its canvas
	void miraui_copy_image(mira::ui::t_state* window, int x, int y, int width, int height); // the top left part of the first one's goes there in this one's
}
