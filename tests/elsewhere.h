#pragma once
#include <ui/ui.h>
#include <thread>

// calls f on another thread, and waits for it. a page has none, there it's only taken for one
template<class F> void elsewhere(const F& f) {
#ifdef __EMSCRIPTEN__
	mira::ui::its_thread = false;
	f();
	mira::ui::its_thread = true;
#else
	std::thread(f).join();
#endif
}
