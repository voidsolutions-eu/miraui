#include "../ui.h"

static const t_id active_spacing = mira::animations::key("groupbox_active_spacing");
static const t_id text_color_key = mira::animations::key("Groupbox Text Color");

namespace {
	struct t_open {
		bool placed = false, tall = true; // placed: by the layout, otherwise they share groupbox::room. tall: it fills the cell, otherwise it's as tall as what's in it
		t_rect rect = {};
		mira::core::t_cell_before before = {};
	};
}
static std::vector<t_open> begun; // up to end(), there can be some in others

// where the groupbox at groupbox::index goes in groupbox::room, moved down by the tab switch animation:
// fullscreen takes all of it, two share the height, four make a 2x2 grid filled row by row
static t_rect shared(mira::render::groupbox::e_group_layout layout) {
	using mira::render::groupbox::e_group_layout;
	const t_vec2 padding = mira::style::frame::size_padding;
	const t_rect& room = mira::render::groupbox::room;
	const int columns = layout == e_group_layout::four ? 2 : 1;
	const int rows = layout == e_group_layout::fullscreen ? 1 : 2;
	const int cell = mira::render::groupbox::index % (columns * rows);
	const float left = room.min.x + padding.x;
	const float width = (room.max.x - padding.x - left) / columns;
	const float height = (room.height() / rows) - padding.y;

	const t_vec2 pos(left + width * (cell % columns), room.min.y + mira::animations::get(active_spacing) + padding.y + (height * (cell / columns)));
	const float gap = cell % columns < columns - 1 ? padding.x : 0.f; // between columns, the last one ends at the window's padding
	return t_rect(pos, pos + t_vec2(width - gap, height - padding.y));
}

void mira::render::groupbox::area(const t_rect& new_room) {
	room = new_room;
	index = 0;
}

float mira::render::groupbox::title_height(const char* description) { // fits the title and description with padding around them, never below style::groupbox::height
	float text = render::text::size("a", nullptr, style::themes::active.fonts.text.get()).y;
	if (description && *description)
		text += render::text::size("a", nullptr, style::themes::active.fonts.small_text.get()).y;
	return larger(style::groupbox::height, text + style::groupbox::padding * 2.f);
}

static bool has_title(const char* title, const char* description) { return mira::render::text::label_end(title) != title || (description && *description); }

void mira::render::groupbox::body(t_drawlist* drawlist, const t_vec2 offset, const t_vec2 offset_max, const char* title, const char* description) {
	const style::t_look::t_groupbox& look = style::themes::active.groupbox;
	const auto border = [&] { drawlist->rect(offset, offset_max, look.border, (float)style::general::rounding, larger(1.f, rounded(look.border_size * style::scale))); };
	if (!has_title(title, description)) { // only the panel
		render::panel(drawlist, offset, offset_max, look.fill, (float)style::general::rounding);
		return border();
	}
	const float height = title_height(description);
	const t_color a = look.title_start, b = look.title_end;
	t_color text_color = look.text;

	const bool see_through = style::groupbox::title_style == style::groupbox::minimal && look.title_minimal.get().w < 1.f; // then the panel shows behind all of the title
	render::panel(drawlist, t_vec2(offset.x, offset.y + (see_through ? 0.f : height / 2)), offset_max, look.fill, (float)style::general::rounding);

	switch (style::groupbox::title_style) {
	case style::groupbox::minimal:
		mira::widgets::add_rect_filled_half_rounded(drawlist, offset, t_vec2(offset_max.x, offset.y + height), look.title_minimal, (float)style::general::rounding);
		effects::gradient(drawlist, t_vec2(offset.x, offset.y + height - 2.f * style::scale), t_vec2(offset_max.x, offset.y + height), a, b); // underline
		break;
	case style::groupbox::full:
		if (!effects::draw(drawlist, offset, t_vec2(offset_max.x, offset.y + height), style::fills::title, { .rounding = (float)style::general::rounding, .color = a }))
			effects::gradient(drawlist, offset, t_vec2(offset_max.x, offset.y + height), a, b, (float)style::general::rounding, 0.f, look.slide); // slowly slides back and forth

		const float text_color_goal = style::themes::text_on(lerp(a.value, b.value, 0.5f * style::themes::active.effects.gradient)).value.x; // against the middle of the bar's gradient

		const float text_color_fl = animations::set(text_color_key, text_color_goal, 1.f);
		text_color = t_color(text_color_fl, text_color_fl, text_color_fl, text_color.value.w);

		break;
	}
	border();

	t_typeface* font_default = style::themes::active.fonts.text.get();
	t_typeface* font_default_smaller = style::themes::active.fonts.small_text.get();

	const float text_x = offset.x + style::frame::size_padding.x;
	const float center_y = offset.y + height / 2;
	const float title_text_height = render::text::size("a", nullptr, font_default).y;
	const float description_height = render::text::size("a", nullptr, font_default_smaller).y;

	if (description && *description) {
		const float top = center_y - (title_text_height + description_height) / 2; // title and description stacked, centered together
		render::text::draw(drawlist, t_vec2(text_x, top), text_color, title, render::text::label_end(title), font_default);
		render::text::draw(drawlist, t_vec2(text_x, top + title_text_height), text_color, description, nullptr, font_default_smaller);
	}
	else
		render::text::draw(drawlist, t_vec2(text_x, center_y - title_text_height / 2), text_color, title, render::text::label_end(title), font_default);
}

void mira::render::groupbox::begin(const char* title, const char* description, e_group_layout layout) {
	core::t_surface* const surface = core::surface();
	const t_vec2 padding = style::frame::size_padding;
	const float height = has_title(title, description) ? title_height(description) : 0.f;
	const t_vec2 around(padding.x * 2.f, padding.y * 2.f + height);

	core::push_id(ui::tab_current.c_str()); // the scroll area is per tab, titles can repeat in other tabs without sharing it (its scroll)
	const t_id child = core::id(title);
	core::pop_id();

	t_open now = { .placed = surface->in_cell || surface->kind != core::t_surface::window };
	const bool measuring = core::measuring();
	bool shows = !measuring;
	if (now.placed) {
		const t_vec2 pos = whole(core::cursor()), room = core::room();
		const core::t_surface* const last = core::find(hash_of(child, surface->id));
		now.tall = core::is_tall();
		now.rect = t_rect(pos, pos + larger(t_vec2(room.x, now.tall ? room.y : last ? around.y + (float)last->content_height : 0.f), around + t_vec2(1.f, 1.f)));
		now.before = core::begin_cell(now.rect, true);
		shows &= now.tall || last; // how tall it is comes from the last frame
	}
	else
		now.rect = shared(layout);
	const t_rect& rect = now.rect;
	begun.push_back(now);

	if (!measuring) {
		accessibility::begin(hash("##groupbox", child), accessibility::e_role::group, title, { .help = description });
		accessibility::extent(rect);
	}
	if (shows)
		body(core::drawlist(), rect.min, rect.max, title, description);
	surface->cursor = rect.min + t_vec2(padding.x, padding.y + height);
	scroll_area::begin(child, t_vec2(rect.width() - padding.x, rect.height() - around.y));
	core::surface()->margin = padding.x; // the same as on the left
	if (!measuring)
		tab_content.children.push_back(core::drawlist());
}

void mira::render::groupbox::end() {
	const t_open now = begun.back();
	begun.pop_back();
	const core::t_surface* const inside = core::surface();
	const float content = inside->cursor_max.y - inside->cursor_start.y, around = now.rect.height() - inside->size.y;
	scroll_area::end();
	const bool measuring = core::measuring();
	if (!measuring)
		accessibility::end();
	if (!now.placed) {
		index += 1;
		return;
	}
	core::end_cell(now.before);
	const t_vec2 size(now.rect.width(), measuring && !now.tall ? around + content : now.rect.height());
	core::layout(size);
	core::surface()->panels = { core::surface()->panels.count + 1, now.rect.min.y + size.y };
}
