#include "../ui.h"

// the window most apps have, of parts an app can also put together by itself. in a file of its own, one that does has nothing of this in its executable

void celosia::window::begin() {
	begin("window", t_vec2(0.f, 0.f), ui::size);
	render::background();
	render::titlebar();
	const t_vec2 below(0.f, style::titlebar::height);
	render::groupbox::area(t_rect(below, ui::size));
	core::t_surface* const s = core::surface();
	s->padding = style::frame::size_padding; // lines of widgets begin there, and end as far from the other edges
	core::set_cursor(below + s->padding);
}

void celosia::window::page_of(void (*fill)()) {
	begin();
	render::groupbox::begin("##page", "", render::groupbox::fullscreen);
	fill();
	render::groupbox::end();
	end();
}
