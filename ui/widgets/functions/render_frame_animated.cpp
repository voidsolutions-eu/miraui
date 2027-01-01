#include "../../ui.h"

void mira::widgets::render_frame_animated(t_id id, t_vec2 p_min, t_vec2 p_max, t_color fill_col, float rounding)
{

    t_color animated_color = mira::animations::set(mira::animations::key("render_frame_animated", id), t_vec4(fill_col), mira::style::themes::active.color_speed);
    core::drawlist()->fill_rect(p_min, p_max, animated_color, rounding);
}