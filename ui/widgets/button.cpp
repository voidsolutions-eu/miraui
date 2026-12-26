#include "../ui.h"

static void draw(const celosia::core::t_label& name, const t_rect bb, const char* label, bool hovered, bool held) {
    const t_id id = name.id;
    const celosia::style::t_look::t_button& look = celosia::style::themes::active.button;
    const float rounding = (float)celosia::style::general::rounding;
    const t_vec2 padding = celosia::style::frame::size_padding;
    const float glow = celosia::animations::set(celosia::animations::key("button_glow", id), hovered ? 1.f : 0.f);
    const bool edge = !celosia::style::fills::button.has_edge();
    if (edge && glow > 0.01f) { // hovered buttons glow faintly in the accent
        t_vec4 color = look.glow.get();
        color.w *= glow;
        celosia::effects::glow(celosia::core::drawlist(), bb.min, bb.max, t_color(color), rounding, look.glow_size * celosia::style::scale);
    }

    const bool pushed = held && hovered;
    const float press = celosia::style::fills::button ? celosia::animations::set(celosia::animations::key("button_held", id), held ? 1.f : 0.f, celosia::style::themes::active.color_speed) : 0.f;
    const t_color fill = celosia::animations::set(celosia::animations::key("button_fill", id), look.fill.get(hovered, pushed).get(), celosia::style::themes::active.color_speed);
    if (!celosia::effects::draw(celosia::core::drawlist(), bb.min, bb.max, celosia::style::fills::button, { rounding, glow, press, 1.f, fill }))
        celosia::core::drawlist()->fill_rect(bb.min, bb.max, fill, rounding);
    if (edge)
        celosia::widgets::render_frame_border_animated(id, bb.min, bb.max, look.border.get(hovered, pushed), rounding);
    celosia::render::text::draw_aligned(celosia::core::drawlist(), bb.min + padding, bb.max - padding, t_vec2(0.5f, 0.5f), look.text, label, name.end, &name.size, &bb);
}

bool celosia::widgets::button(const char* label, const t_vec2& size_arg) {
    const t_vec2 padding = style::frame::size_padding;
    const core::t_label name = core::label(label);
    const t_id id = name.id;

    const t_vec2 pos = core::cursor();
    const t_vec2 size = core::item_size(size_arg, core::fill_width(name.size.x + padding.x * 2.0f), name.size.y + padding.y * 2.0f);

    const t_rect bb(pos, t_vec2(pos.x + size.x, pos.y + size.y));
    core::layout(size, padding.y);
    const bool visible = core::add(bb, id);
    accessibility::item(accessibility::e_role::button, label);
    if (!visible)
        return false;

    bool hovered, held;
    const bool pressed = core::button(bb, id, &hovered, &held);

    if (style::drawing::button)
        style::drawing::button(item(id, label, bb, bb, hovered, held));
    else
        draw(name, bb, label, hovered, held);
    return pressed;
}
