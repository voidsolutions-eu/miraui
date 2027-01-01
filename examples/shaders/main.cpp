#include "gallery.h"

int main() {
	gallery::images();
	mira::variables::title = { "shader", "s" };
	mira::platform::resizable = true;
	mira::platform::min_size = mira::t_vec2(600.f, 420.f);
	return mira::ui::run("MiraUI shaders", gallery::window);
}
