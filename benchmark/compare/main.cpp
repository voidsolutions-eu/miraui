#include <ui/ui.h>
#include <algorithm>
#include <chrono>

// the same windows here and in dear imgui, each of them in what it looks like by default. only what the processor does for a frame is
// timed, up to its triangles, while the mouse moves over it. built with -DCELOSUI_COMPARE=ON

double imgui_frame(int window, float x, float y); // dear_imgui.cpp. how many seconds one took, like our_frame()
const char* imgui_version();

using namespace celosia;

static bool on[10];
static float value[10];
static int picked[4];
static std::string typed[4];

static void sixty() {
	for (int i = 0; i < 20; i++) {
		core::push_id(i);
		widgets::button("A button");
		if (i % 5 != 4)
			core::same_line();
		core::pop_id();
	}
	for (int i = 0; i < 10; i++) {
		core::push_id(100 + i);
		widgets::checkbox("A checkbox", &on[i]);
		core::pop_id();
	}
	for (int i = 0; i < 10; i++) {
		core::push_id(200 + i);
		widgets::slider_float("A slider", &value[i], 0.f, 1.f);
		core::pop_id();
	}
	static const char* const names[] = { "One", "Two", "Three" };
	for (int i = 0; i < 4; i++) {
		core::push_id(300 + i);
		widgets::combo("A combo", &picked[i], names, 3);
		core::pop_id();
	}
	for (int i = 0; i < 4; i++) {
		core::push_id(400 + i);
		widgets::text_box("A text box", &typed[i]);
		core::pop_id();
	}
	for (int i = 0; i < 12; i++)
		widgets::text("A line of text that's as long as they are most of the time");
}

static void many() { // only the first of them show
	for (int i = 0; i < 20000; i++) {
		core::push_id(i);
		widgets::checkbox("Row", &on[0]);
		core::pop_id();
	}
}

static double our_frame(int window, float x, float y) {
	input::add_mouse_pos(t_vec2(x, y));
	platform::poll();
	const auto begin = std::chrono::steady_clock::now();
	ui::build(window == 0 ? window::page<sixty> : window::page<many>);
	return std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
}

int main() {
	ui::fixed_step = 1.f / 60.f;
	if (!platform::create_offscreen(t_vec2(800.f, 1200.f)))
		return 1;
	initialize::fonts();
	printf("%-20s %14s %25s\n", "", "CelosUI", (std::string("Dear ImGui ") + imgui_version()).c_str());
	for (const int window : { 0, 1 }) {
		const int at_once = window == 0 ? 500 : 20;
		std::vector<double> times[2];
		for (int round = 0; round < 40; round++) // in turns, a processor isn't as fast all the time
			for (const int which : { 0, 1 })
				for (int i = 0; i < at_once; i++) {
					const double time = (which == 0 ? our_frame : imgui_frame)(window, 400.f + i % 50, 300.f + i % 30);
					if (i >= at_once / 5) // the first ones find the other's memory in the cache
						times[which].push_back(time);
				}
		const auto median = [](std::vector<double>& of) {
			std::nth_element(of.begin(), of.begin() + of.size() / 2, of.end());
			return of[of.size() / 2] * 1000.0;
		};
		printf("%-20s %11.4f ms %22.4f ms\n", window == 0 ? "60 widgets" : "20,000 checkboxes", median(times[0]), median(times[1]));
	}
	platform::destroy();
	initialize::destroy();
}
