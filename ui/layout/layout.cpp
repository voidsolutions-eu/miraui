#include "../ui.h"
#include "glides.h"
#include <algorithm>

// cells narrow the surface's layout down to a part of it (core::begin_cell()). how wide or tall one is that fits what's in
// it, and how tall it is to line it up, comes from measuring it first: a run of the same function that only takes up room

using mira::layout::t_size, mira::layout::t_cell;

static constexpr int max_cells = 32; // of a row or column, more are for grid()

static void fill_in(const t_cell& cell, int index) { // index: its ids are its own, -1 when it isn't one of several
    if (index >= 0)
        mira::core::push_id(index);
    cell();
    if (index >= 0)
        mira::core::pop_id();
}

enum e_panels { no_panel, a_panel, panels }; // groupboxes in a cell. a_panel: one, and nothing under it, so it can be as tall as what's next to it

static t_vec2 measure_in(const t_cell& cell, int index, t_vec2 size, bool fills, bool tall = false, e_panels* has = nullptr) { // in a cell that big at the cursor
    using namespace mira;
    core::begin_measure();
    const t_vec2 pos = core::cursor();
    const core::t_cell_before before = core::begin_cell(t_rect(pos, pos + size), fills, tall);
    const auto& in_it = core::surface()->panels;
    const int first = in_it.count;
    fill_in(cell, index);
    const t_vec2 out = core::end_cell(before);
    if (has)
        *has = in_it.count == first ? no_panel : in_it.count == first + 1 && in_it.bottom >= pos.y + out.y ? a_panel : panels;
    core::end_measure();
    return larger(out, t_vec2(0.f, 0.f));
}

// the ones that grow share what's left, one that hits its limit leaves the rest to the others
void mira::layout::share(const t_size* sizes, int count, float room, float* out) {
    const float scale = mira::style::scale;
    const auto at_scale = [&](float size) { return size == FLT_MAX ? FLT_MAX : rounded(size * scale); };
    const auto settled = [&](int i) { return out[i] >= 0.f; };
    float left = room;
    for (int i = 0; i < count; i++) {
        out[i] = sizes[i].grows > 0.f ? -1.f : larger(out[i], 0.f);
        left -= larger(out[i], 0.f);
    }
    for (bool again = true; again; ) {
        again = false;
        float shares = 0.f, over = 0.f; // over: how much more the limits add up to than what they'd get
        for (int i = 0; i < count; i++)
            shares += settled(i) ? 0.f : sizes[i].grows;
        if (shares <= 0.f)
            break;
        const auto get = [&](int i) { return left * sizes[i].grows / shares; };
        for (int i = 0; i < count; i++)
            if (!settled(i))
                over += clamp(get(i), at_scale(sizes[i].min), larger(at_scale(sizes[i].min), at_scale(sizes[i].max))) - get(i);
        float taken = 0.f;
        for (int i = 0; i < count; i++) { // too much: the ones at their least are settled, too little: the ones at their most
            if (settled(i))
                continue;
            const float least = at_scale(sizes[i].min), most = larger(least, at_scale(sizes[i].max));
            const bool at_least = over > 0.f && get(i) < least, at_most = over < 0.f && get(i) > most;
            if (at_least || at_most) {
                out[i] = larger(at_least ? least : most, 0.f);
                taken += out[i];
                again = true;
            }
        }
        if (again) {
            left -= taken;
            continue;
        }
        float at = 0.f; // on whole pixels, the last one ends where the room does
        for (int i = 0; i < count; i++)
            if (!settled(i)) {
                const float least = at_scale(sizes[i].min), most = larger(least, at_scale(sizes[i].max));
                const float to = at + clamp(get(i), least, most);
                out[i] = larger(rounded(to) - rounded(at), 0.f);
                at = to;
            }
    }
}

static const mira::layout::t_edges* edges_in(const t_size* sizes, int count) { // that the user can pull at, null without any
    for (int i = 0; i < count; i++)
        if (sizes[i].edges)
            return sizes[i].edges;
    return nullptr;
}

static void sizes_of(const t_size* sizes, const t_cell* cells, int count, t_vec2 room, bool across, float* out) {
    const float scale = mira::style::scale;
    std::fill_n(out, count, 0.f);
    for (int i = 0; i < count; i++) {
        if (sizes[i].fits) {
            const t_vec2 size = measure_in(cells[i], i, room, !across);
            const float fitting = ceilf(across ? size.x : size.y), least = rounded(sizes[i].min * scale);
            out[i] = larger(least, sizes[i].max == FLT_MAX ? fitting : smaller(fitting, rounded(sizes[i].max * scale)));
        }
        else if (sizes[i].grows <= 0.f)
            out[i] = rounded(sizes[i].size * scale);
    }
    const float left = (across ? room.x : room.y) - rounded(mira::style::layout::gap) * (count - 1);
    if (const mira::layout::t_edges* const edges = edges_in(sizes, count))
        edges->share(sizes, count, left, across, out);
    else
        share(sizes, count, left, out);
}

void mira::layout::row(const t_size* sizes, const t_cell* cells, int count) {
    assert(count <= max_cells);
    count = smaller(count, max_cells);
    if (count <= 0)
        return;
    const t_vec2 pos = core::cursor(), room = core::room();
    const float gap = rounded(style::layout::gap);
    float widths[max_cells], heights[max_cells] = {};
    sizes_of(sizes, cells, count, room, true, widths);
    float tallest = 0.f;
    const bool tall = core::is_tall();
    e_panels has[max_cells] = {};
    if (style::layout::align > 0.f)
        for (int i = 0; i < count; i++) {
            heights[i] = measure_in(cells[i], i, t_vec2(widths[i], room.y), !sizes[i].fits, tall, &has[i]).y;
            tallest = larger(tallest, heights[i]);
        }
    float x = pos.x, bottom = pos.y;
    for (int i = 0; i < count; i++) {
        const bool same = !tall && has[i] == a_panel; // groupboxes next to each other are as tall as the tallest
        const t_vec2 at(x, pos.y + (has[i] ? 0.f : whole((tallest - heights[i]) * style::layout::align)));
        const core::t_cell_before before = core::begin_cell(t_rect(at, t_vec2(x + widths[i], pos.y + (same ? tallest : room.y))), !sizes[i].fits, tall || same);
        fill_in(cells[i], i);
        bottom = larger(bottom, at.y + core::end_cell(before).y);
        x += widths[i] + gap;
    }
    if (const t_edges* const edges = edges_in(sizes, count))
        edges->add(sizes, count, t_rect(pos, t_vec2(x - gap, tall ? pos.y + room.y : bottom)), true, widths);
    core::layout(t_vec2(x - gap - pos.x, bottom - pos.y));
}

void mira::layout::column(const t_size* sizes, const t_cell* cells, int count, float height) {
    assert(count <= max_cells);
    count = smaller(count, max_cells);
    if (count <= 0)
        return;
    const t_vec2 pos = core::cursor(), room(core::room().x, height > 0.f ? height : core::room().y);
    const float gap = rounded(style::layout::gap);
    float heights[max_cells];
    sizes_of(sizes, cells, count, room, false, heights);
    float y = pos.y;
    for (int i = 0; i < count; i++) {
        const core::t_cell_before before = core::begin_cell(t_rect(t_vec2(pos.x, y), t_vec2(pos.x + room.x, y + heights[i])), true, true);
        fill_in(cells[i], i);
        core::end_cell(before);
        y += heights[i] + gap;
    }
    if (const t_edges* const edges = edges_in(sizes, count))
        edges->add(sizes, count, t_rect(pos, t_vec2(pos.x + room.x, y - gap)), false, heights);
    core::layout(t_vec2(room.x, y - gap - pos.y));
}

mira::layout::t_group::t_group(t_id id, float x, double y) : surface(core::surface()), before(surface->group) {
    if (core::measuring())
        return;
    const t_vec2 from = surface->glide + t_vec2(surface->pos.x + x, (float)(core::content_top(surface) + y - surface->cut));
    surface->group = { .id = id, .x = x, .y = y, .view = t_rect(surface->clip.min - from, surface->clip.max - from) };
}
mira::layout::t_group::t_group() : t_group(hash_of(core::surface()->groups++, hash("##group", core::surface()->id)), core::cursor().x - core::surface()->glide.x - core::surface()->pos.x,
    (double)(core::cursor().y - core::surface()->glide.y) - core::content_top(core::surface())) {}

mira::layout::t_columns mira::layout::columns(float min_width) {
    const float room = core::room().x, gap = rounded(style::layout::gap), least = larger(rounded(min_width * style::scale), 1.f);
    const int count = larger((int)((room + gap) / (least + gap)), 1);
    return { count, (room - gap * (count - 1)) / count, gap };
}

void mira::layout::grid(float min_width, int count, void (*fill)(void* data, int index), void* data) {
    if (count <= 0)
        return;
    const t_group group;
    const t_vec2 pos = core::cursor(), room = core::room();
    const t_columns all = columns(min_width);
    const t_id key = core::measuring() ? 0 : hash("##panels", core::surface()->group.id);
    const bool with_panels = key && core::kept(key, false); // then those of a line are as tall, so it's measured first
    const int panels_before = core::surface()->panels.count;
    float y = pos.y;
    for (int i = 0; i < count; i += all.count) {
        const int end = smaller(i + all.count, count);
        float bottom = y, tallest = 0.f;
        uint32_t same = 0; // which of them have one
        for (int k = i; with_panels && k < smaller(end, i + 32); k++) {
            e_panels has = no_panel;
            const auto one = [&] { fill(data, k); };
            tallest = larger(tallest, measure_in(cell(one), -1, t_vec2(all.right(k - i) - all.left(k - i), room.y), true, false, &has).y);
            same |= (has == a_panel ? 1u : 0u) << (k - i);
        }
        for (int k = i; k < end; k++) {
            const bool tall = k - i < 32 && (same >> (k - i) & 1);
            const core::t_cell_before before = core::begin_cell(t_rect(pos.x + all.left(k - i), y, pos.x + all.right(k - i), tall ? y + tallest : pos.y + room.y), true, tall);
            const int place = core::push_place(k);
            fill(data, k);
            core::pop_place(place);
            bottom = larger(bottom, y + core::end_cell(before).y);
        }
        y = bottom + all.gap;
    }
    if (const bool has = core::surface()->panels.count != panels_before; key && has != with_panels)
        core::keep(key, has);
    core::layout(t_vec2(room.x, y - all.gap - pos.y));
}

void mira::layout::flow(int count, void (*fill)(void* data, int index), void* data) {
    if (count <= 0)
        return;
    static std::vector<t_vec2> sizes; // what's in one can be a flow too, its sizes come after these
    const size_t first = sizes.size();
    const t_group group;
    const t_vec2 pos = core::cursor(), room = core::room();
    const float gap = rounded(style::layout::gap);
    for (int i = 0; i < count; i++) {
        const auto one = [&] {
            const int place = core::push_place(i);
            fill(data, i);
            core::pop_place(place);
        };
        const t_vec2 size = measure_in(cell(one), -1, room, false);
        sizes.push_back(t_vec2(ceilf(size.x), size.y));
    }
    float widest = 0.f, y = pos.y;
    for (int i = 0, end = 0; i < count; i = end) {
        float width = -gap, height = 0.f;
        for (; end < count && (end == i || width + gap + sizes[first + end].x <= room.x); end++) {
            width += gap + sizes[first + end].x;
            height = larger(height, sizes[first + end].y);
        }
        float x = pos.x;
        for (int k = i; k < end; k++) {
            const t_vec2 size = sizes[first + k], at(x, y + whole((height - size.y) * style::layout::align));
            const core::t_cell_before before = core::begin_cell(t_rect(at, t_vec2(at.x + size.x, pos.y + room.y)), false);
            const int place = core::push_place(k);
            fill(data, k);
            core::pop_place(place);
            core::end_cell(before);
            x += size.x + gap;
        }
        widest = larger(widest, width);
        y += height + gap;
    }
    sizes.resize(first);
    core::layout(t_vec2(widest, y - gap - pos.y));
}

t_vec2 mira::layout::measure_cell(const t_cell& fill, float width) {
    return measure_in(fill, -1, t_vec2(width > 0.f ? width : core::room().x, core::room().y), core::fill_width(-1.f) >= 0.f);
}
