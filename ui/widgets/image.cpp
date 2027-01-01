#include "../ui.h"

void mira::widgets::image(const char* name, t_vec2 size, float rounding) {
    const mira::resources::images::t_image image = mira::resources::images::get(name); // a copy, it's a pointer and a size
    if (!image.texture)
        return;
    if (size.x <= 0.f || size.y <= 0.f)
        size = image.size;

    const t_rect bb(core::cursor(), core::cursor() + size);
    core::layout(bb);
    const bool visible = core::add(bb, 0);
    accessibility::item(accessibility::e_role::image, name);
    if (!visible)
        return;
    core::drawlist()->image(image.texture, bb.min, bb.max, t_vec2(0, 0), t_vec2(1, 1), white, rounding);
}
