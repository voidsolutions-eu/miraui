#include "../../ui.h"

void mira::widgets::render_frame_border_animated(t_id id, t_vec2 p_min, t_vec2 p_max, t_color fill_col, float rounding) // any component using this will be animated with no need for any further setup
{

    t_color animated_color = mira::animations::set(mira::animations::key("render_frame_border_animated", id), t_vec4(fill_col), mira::style::themes::active.color_speed);

    const float border_size = mira::style::frame::border_size;
    core::drawlist()->rect(p_min, p_max, animated_color, rounding, border_size);
}