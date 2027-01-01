#include "../ui.h"

// layout::resizable(): the edge of a cell that the user pulls at. where the edges are is known once the cells are laid out, so what was
// pressed there follows the mouse in the frame after that, before its cells are: what's in them never lags behind the mouse

using mira::layout::t_size;

static float grabbed = 0.f; // how far from the middle of the edge it was pressed
static const mira::ui::t_kept kept(grabbed);

static mira::t_id id_of(const t_size& size) { return mira::hash("##edge", mira::hash_of(size.user)); }

static bool is_behind(const t_size* sizes, int count, int i) { // the edge is on the side of the ones that grow, they're what gives it room
    bool before = false;
    for (int k = 0; k < count; k++) {
        if (k > i && sizes[k].grows > 0.f)
            return true;
        before |= sizes[k].grows > 0.f;
    }
    return !before;
}

static float edge_of(const t_size* sizes, int count, int i, const float* out) { // the middle of it, from where the first cell begins
    const float gap = rounded(mira::style::layout::gap);
    float at = 0.f;
    for (int k = 0; k < i; k++)
        at += out[k] + gap;
    return is_behind(sizes, count, i) ? at + out[i] + gap * 0.5f : at - gap * 0.5f;
}

static void give(const t_size* sizes, int count, float room, float* out) { // the others have their least in any case, and of several the first one comes first
    using namespace mira;
    const auto at_scale = [](float size) { return size == FLT_MAX ? FLT_MAX : rounded(size * style::scale); };
    float left = room;
    for (int i = 0; i < count; i++)
        left -= sizes[i].user || sizes[i].grows > 0.f ? at_scale(sizes[i].min) : out[i];
    for (int i = 0; i < count; i++)
        if (sizes[i].user) {
            const float least = at_scale(sizes[i].min), more = smaller(at_scale(*sizes[i].user), at_scale(sizes[i].max)) - least;
            out[i] = least + clamp(more, 0.f, larger(left, 0.f));
            left -= out[i] - least;
        }
    layout::share(sizes, count, room, out);
}

static void share(const t_size* sizes, int count, float room, bool across, float* out) {
    using namespace mira;
    give(sizes, count, room, out);
    if (core::measuring() || core::trial)
        return;
    for (int i = 0; i < count; i++) {
        if (!sizes[i].user || core::active() != id_of(sizes[i]))
            continue;
        const t_vec2 mouse = input::mouse_pos(), from = core::cursor();
        const float by = (across ? mouse.x - from.x : mouse.y - from.y) - grabbed - edge_of(sizes, count, i, out);
        if (by == 0.f) // it stays as the user wants it, also while there's no room for all of that
            continue;
        float grow = 0.f, grow_before = 0.f; // those before it give some of the room too, then it moves by less than it grows
        for (int k = 0; k < count; k++) {
            grow += sizes[k].grows;
            grow_before += k < i ? sizes[k].grows : 0.f;
        }
        const bool behind = is_behind(sizes, count, i);
        *sizes[i].user = (out[i] + (behind ? by : -by) / (behind && grow > 0.f ? 1.f - grow_before / grow : 1.f)) / style::scale;
        give(sizes, count, room, out);
        *sizes[i].user = out[i] / style::scale;
    }
}

static void edges(const t_size* sizes, int count, const t_rect& all, bool across, const float* out) {
    using namespace mira;
    if (core::measuring())
        return;
    const core::t_last last = core::last; // a tooltip after the row is for what was added last
    const float scale = style::scale, reach = larger(rounded(style::layout::gap) * 0.5f, rounded(2.f * scale)), thickness = larger(1.f, rounded(scale));
    for (int i = 0; i < count; i++) {
        if (!sizes[i].user)
            continue;
        const t_id id = id_of(sizes[i]);
        const float at = (across ? all.min.x : all.min.y) + edge_of(sizes, count, i, out);
        const t_rect rect = across ? t_rect(at - reach, all.min.y, at + reach, all.max.y) : t_rect(all.min.x, at - reach, all.max.x, at + reach);
        const bool visible = core::add(rect, id);
        bool hovered = false, held = false;
        core::button(rect, id, &hovered, &held, core::item_no_focus | core::item_moves); // what's typed into keeps the keyboard
        if (core::activated(id))
            grabbed = (across ? input::mouse_pos().x : input::mouse_pos().y) - at;
        if (hovered || held)
            ui::cursor = across ? ui::cursor_resize_x : ui::cursor_resize_y;

        float value = out[i] / scale;
        const float most = sizes[i].max == FLT_MAX ? (across ? all.width() : all.height()) / scale : sizes[i].max;
        const bool behind = is_behind(sizes, count, i);
        const int less = across ? keys::left : keys::up, more = across ? keys::right : keys::down;
        const float step = input::key_down(keys::shift) ? 50.f : 10.f;
        if (core::focus_key(id, behind ? more : less))
            value += step;
        if (core::focus_key(id, behind ? less : more))
            value -= step;
        if (double given; accessibility::given_number(id, &given))
            value = (float)given;
        if (value != out[i] / scale && !core::trial)
            *sizes[i].user = clamp(value, sizes[i].min, larger(sizes[i].min, most));
        if (accessibility::active)
            accessibility::item(accessibility::e_role::slider, sizes[i].label ? sizes[i].label : across ? accessibility::words.width : accessibility::words.height,
                { .amount = out[i] / scale, .min = sizes[i].min, .max = most, .step = 10.f });

        const float shown = animations::set(animations::key("edge", id), hovered || held ? 1.f : 0.f, style::themes::active.color_speed);
        if (visible && shown > 0.01f) {
            const t_color color = style::t_tone(style::themes::active.table.edge).alpha(shown);
            if (across)
                core::drawlist()->fill_rect(t_vec2(rounded(at) - thickness, all.min.y), t_vec2(rounded(at) + thickness, all.max.y), color, thickness);
            else
                core::drawlist()->fill_rect(t_vec2(all.min.x, rounded(at) - thickness), t_vec2(all.max.x, rounded(at) + thickness), color, thickness);
        }
    }
    core::last = last;
}

t_size mira::layout::resizable(float* size, float min, float max, const char* label) {
    static constexpr t_edges pulled = { ::share, ::edges };
    return { .min = min, .max = max, .user = size, .label = label, .edges = &pulled };
}
