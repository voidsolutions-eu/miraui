#include "../ui.h"

static void tab_style(const celosia::core::t_label& name, const t_rect bb, const char* label, bool hovered, bool held) {
    const t_id id = name.id;
    const celosia::style::t_look::t_tab& look = celosia::style::themes::active.tab;
    const float rounding = (float)celosia::style::general::rounding;
    const t_vec2 padding = celosia::style::frame::size_padding;
    const bool active = celosia::ui::tab_active == label;
    const float glow = celosia::animations::set(celosia::animations::key("tab_glow", id), active ? 1.f : 0.f);
    const bool edge = !celosia::style::fills::tab.has_edge();
    if (edge && glow > 0.01f) { // the active tab glows in the accent, fading in and out
        t_vec4 color = look.glow.get();
        color.w *= glow;
        celosia::effects::glow(celosia::core::drawlist(), bb.min, bb.max, t_color(color), rounding, look.glow_size * celosia::style::scale);
    }

    if (celosia::style::fills::tab) {
        const float hover = celosia::animations::set(celosia::animations::key("tab_hover", id), hovered ? 1.f : 0.f, celosia::style::themes::active.color_speed);
        celosia::effects::draw(celosia::core::drawlist(), bb.min, bb.max, celosia::style::fills::tab, { rounding, hover, glow, 1.f, t_color(0, 0, 0, 0) }); // it's see-through by itself
    }
    if (edge)
        celosia::widgets::render_frame_border_animated(id, bb.min, bb.max, active ? look.border_active : look.border.get(hovered, held && hovered), rounding);
    celosia::render::text::draw_aligned(celosia::core::drawlist(), bb.min + padding, bb.max - padding, t_vec2(0.5f, 0.5f), look.text, label, name.end, &name.size, &bb);
}

bool celosia::widgets::tab_button(const char* label, const t_vec2& size_arg) {
    const t_vec2 padding = style::frame::size_padding;
    const core::t_label name = core::label(label);
    const t_id id = name.id;

    const t_vec2 pos = core::cursor();
    const t_vec2 size( // 0 is the sidebar's width and the text's height
        size_arg.x > 0.f ? size_arg.x : style::sidebar::width - padding.x * 2,
        size_arg.y > 0.f ? size_arg.y : name.size.y + padding.y * 2.0f);
    const t_rect bb(pos, t_vec2(pos.x + size.x, pos.y + size.y));
    core::layout(size, padding.y);
    const bool visible = core::add(bb, id);
    accessibility::item(accessibility::e_role::tab, label, { .state = ui::tab_active == label ? accessibility::state_picked : 0u });
    if (!visible)
        return false;

    bool hovered, held;
    const bool pressed = core::button(bb, id, &hovered, &held);

    if(pressed) 
        celosia::ui::tab_active = label; // change tab

    if (style::drawing::tab) {
        t_item tab = item(id, label, bb, bb, hovered, held);
        tab.amount = animations::set(animations::key("tab_active", id), ui::tab_active == label ? 1.f : 0.f, style::themes::active.color_speed);
        style::drawing::tab(tab);
    }
    else
        tab_style(name, bb, label, hovered, held);
    return pressed;
}
