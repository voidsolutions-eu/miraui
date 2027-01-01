#include "../../ui.h"

void mira::widgets::render_frame_animated(t_id id, t_vec2 p_min, t_vec2 p_max, t_color fill_col, float rounding)
{

    t_color animated_color = mira::animations::set(mira::animations::key("render_frame_animated", id), t_vec4(fill_col), mira::style::themes::active.color_speed);
    core::drawlist()->fill_rect(p_min, p_max, animated_color, rounding);
}

void mira::widgets::render_row_animated(t_id id, const t_rect& rect, t_color fill_col, bool eases_in) {
    const t_id key = animations::key("render_frame_animated", id);
    const bool there = animations::values.contains(key);
    if (fill_col.value.w <= 0.f && !there)
        return;
    if (!there && eases_in)
        animations::set(key, t_vec4(fill_col.value.x, fill_col.value.y, fill_col.value.z, 0.f));
    render_frame_animated(id, rect.min, rect.max, fill_col, (float)style::general::rounding * 0.5f);
}
