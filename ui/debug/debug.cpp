#include "debug.h"

void mira::debug::log([[maybe_unused]] std::string str) { // prints nothing in release builds
#ifdef MIRAUI_DEBUG
	std::cout << "\033[1;35m" << "[DEBUG] " << "\033[0m" << str << "\n";
#endif
}
