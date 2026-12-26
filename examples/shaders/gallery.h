#pragma once

#include <ui/ui.h>

namespace gallery {
	void images();
	void window(); // the whole window, for ui::render()
	inline int page = 0; // which of its two it shows, the ones with a memory are on the second

	namespace image_data { // compiled into the binary, see ui/resources/embed_resources.cmake
		extern const unsigned char* const test;
		extern const int test_size;
	}
}
