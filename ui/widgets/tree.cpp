#include "../ui.h"
#include "../core/forget.h"
#include "tree_rows.h"
#include <algorithm>
#include <cmath>
#include <utility>

// tree(): a surface with the rows that show. in a frame the app's rows come first (tree_rows.h), then the keys, and at last what's drawn. a
// row goes where its number says, so it costs the same wherever it is. one that opens or closes takes a moment for that, the rows in it
// are cut off where it ends and the others go along

using namespace mira;
using namespace mira::widgets;
using accessibility::e_role;
using t_one = t_tree_rows::t_one;

namespace {
    struct t_remembered { // from one frame to the next
        struct t_where { t_id id = 0, in = 0; int index = 0, at = -1, count = 0; }; // a row. at: from the top, count: so many were next to each other there
        t_where current;              // the one the keys are on
        t_where chosen;               // the picked one, mostly the same
        void* told = nullptr;         // what the app was told that is
        bool elsewhere = false;       // the app picked one that doesn't show
        t_where first;                // the first one on the screen
        t_tree_rows::t_span on_screen, cut_off; // the ones that show, and those between them that don't
        t_where stop, left;           // the one that tab stops at, and the one that the keyboard was on before
        t_id arrow = 0;               // the one whose arrow was clicked. the keyboard is on it then, but the keys go on from the current one
        int held = -1, clicks = 0;    // where the one is that was clicked, while the button is down
        int to_show = -1, more_to_show = 0; // this one has to come into view, and so many under it
        bool opened = false;          // one was since the last frame
        float tallest = 0.f;          // of the widgets in a row
        t_id widget = 0;              // the one in a row that the keyboard is on
        int widget_at = -1, widget_next = -1; // which one of its row that is, and will be

        t_where moving;               // the one that opens or closes right now, and so many rows are in it
        int moving_rows = 0;
        bool opens = false;
    };

    class t_tree : t_remembered {
    public:
        t_tree_done build(const char* label, const t_tree_source& source, void* picked, bool picks);
        double seen = 0.0; // when it was built last
        int count() const { return rows.count(); }
    private:
        t_where where(const t_one& one) const { return { one.id, one.in, one.index, one.at, rows.branch(one.branch).count }; }
        void follow_rows(void* picks);
        void go_to(const t_one& one);
        void send_keyboard(t_id to) { core::focus(to), now.sent = true; } // it's there in the next frame
        void toggle(const t_one& one, bool on);
        void settle();
        void move();
        void take_keys();
        void take_clicks();
        void show(int at, int more = 0);
        void body(const t_rect& rect);
        void row(const t_one& one, const t_rect& rect, bool shows);
        void text(const t_rect& rect, bool over);
        void widgets_in(const t_one& one, const t_rect& rect, bool shows);

        // in this frame
        const t_tree_source* source = nullptr;
        t_tree_done done;
        t_id body_id = 0;
        bool picks = false;
        float line = 0.f, side = 0.f, row_height = 0.f;
        float amount = 1.f, shown = 0.f; // of the one that moves: how far open it is, and how much of what's in it can be seen
        double hidden = 0.0;             // and can't
        struct { int clicked = -1, clicked_right = -1, let_go_of = -1, asked = -1, to_open = -1, to_close = -1, reached = -1, typed_in = -1; bool on_arrow = false, sent = false; } now; // rows. asked: a reader wants it picked, or open. reached: it gave it the keyboard. typed_in: that's on a widget in there
        t_table_value value;
        struct { std::string text; t_rect rect; core::t_surface* surface; } cut; // the text under the mouse, when there's no room for all of it

        t_tree_rows rows;
    };
}
static std::unordered_map<t_id, t_tree> remembered;

static float row_height_of(const t_tree_source& source) {
    if (source.row_height > 0.f)
        return larger(rounded(source.row_height * style::scale), 1.f);
    return larger(whole(core::font_size() * 1.75f), source.show->kind == t_table_value::nothing ? whole(core::frame_height() + 4.f * style::scale) : 0.f);
}
static float height_of(const t_tree_source& source, float row_height, double content) { // content: of all rows
    if (source.max_rows > 0)
        return (float)clamp(content, (double)row_height, (double)row_height * source.max_rows);
    return larger(whole((source.height > 0.f ? 0.f : core::room().y) + source.height * style::scale), row_height * 3.f);
}

void t_tree::go_to(const t_one& one) {
    current = where(one);
    if (picks) {
        done.changed |= !chosen.id || told != one.row;
        chosen = current, elsewhere = false;
        told = one.row;
    }
}

void t_tree::follow_rows(void* by_app) {
    const bool other_picked = picks && by_app != told;
    if (other_picked && by_app && !core::trial) // the app may have opened what it's in
        rows.look_again();
    bool other = rows.follow(*source, body_id, on_screen, cut_off, core::trial);
    if (core::trial)
        return;
    for (const t_where& one : { current, chosen }) // these may have another name now
        other |= one.id && rows.at(one.at).id != one.id;
    if (other) {
        // what the user looks at stays where it is on the screen when others come over it: the row that the keys are on, or the first one that shows
        const bool sees_current = current.at >= on_screen.from && current.at < on_screen.to;
        const t_one top = first.id ? rows.find(first.in, first.id, first.index) : t_one();
        double by = top.row ? top.at - first.at : 0;
        for (t_where* const one : { &current, &chosen }) {
            const t_where before = *one;
            if (!before.id)
                continue;
            if (const t_one now = rows.find(before.in, before.id, before.index); now.row) {
                *one = where(now);
                if (one == &current && sees_current)
                    by = now.at - before.at;
                continue;
            }
            // it's gone, the keys go on from what's there now. nothing else is picked instead, unless the app closed what it's in
            const t_one over = rows.closed_over(before.in), next = over.row ? over : rows.at(smaller(before.at, rows.count() - 1));
            const t_where there = next.row ? where(next) : t_where();
            if (one == &current) {
                current = there;
                if (core::has_keyboard(before.id) && next.row)
                    send_keyboard(next.id);
            }
            else if (!over.row && next.row == told && there.index == before.index && there.count == before.count) // it only has another name
                chosen = there;
            else {
                chosen = over.row ? there : t_where();
                told = over.row;
                done.changed = true;
            }
        }
        core::t_surface* const surface = core::find(body_id);
        if (surface && by != 0.0 && (surface->scroll_target > 0.0 || sees_current)) {
            surface->scroll_target += by * row_height;
            surface->scroll_eased += by * row_height;
            ui::animate();
        }
        if (moving.id) {
            const t_one still = rows.find(moving.in, moving.id, moving.index);
            if (!still.row || still.opened < 0)
                rows.closed(), moving = {};
            else
                moving = where(still), moving_rows = rows.branch(still.opened).rows;
        }
    }
    if (const bool shows_now = std::exchange(opened, false); other_picked || (elsewhere && (other || shows_now))) { // the app picked another one
        const t_one one = by_app ? rows.find(by_app) : t_one();
        chosen = one.row ? where(one) : t_where();
        elsewhere = by_app && !one.row;
        told = by_app;
        if (const bool here = core::has_keyboard(current.id); one.row && (other_picked || !here)) {
            current = chosen;
            if (other_picked || other)
                to_show = current.at, more_to_show = 0;
            if (here)
                send_keyboard(current.id);
        }
    }
    else if (chosen.id) // it may be somewhere else in memory
        told = rows.at(chosen.at).row;
}

void t_tree::settle() { // what opens or closes is there at once
    if (!moving.id)
        return;
    animations::snap(animations::key("open", moving.id), opens ? 1.f : 0.f);
    if (!opens) {
        rows.closed();
        for (t_where* const one : { &current, &chosen })
            if (one->at > moving.at)
                one->at -= moving_rows;
    }
    moving = {};
}

void t_tree::toggle(const t_one& which, bool on) {
    settle();
    const t_one one = rows.find(which.in, which.id, which.index); // others may have closed over it
    if (!one.row || !rows.can_open(one) || rows.is_open(one) == on)
        return;
    const int before = one.opened >= 0 ? rows.branch(one.opened).rows : 0;
    const auto closes = [&](const t_where& in_it) { return !on && in_it.at > one.at && in_it.at <= one.at + before; };
    if (closes(current)) {
        if (core::has_keyboard(current.id))
            send_keyboard(one.id);
        current = where(one);
    }
    if (closes(chosen)) // what's picked always shows
        go_to(one);
    rows.open(one, on);
    opened |= on;
    const t_one now = rows.find(one.in, one.id, one.index);
    const int in_it = now.opened >= 0 ? rows.branch(now.opened).rows : 0;
    for (t_where* const it : { &current, &chosen })
        if (on && it->at > one.at)
            it->at += in_it;
    if (in_it > 0) {
        moving = where(now);
        moving_rows = in_it;
        opens = on;
        animations::snap(animations::key("open", one.id), on ? 0.f : 1.f);
    }
    ui::animate();
}

void t_tree::show(int at, int more) { // with as much around it as core has around what the keyboard goes to, so that one stays there. more: rows under it, when there's room for them as well
    core::t_surface* const surface = core::find(body_id);
    if (!surface || at < 0)
        return;
    const double height = surface->size.y, room = larger(whole(row_height * 0.5f), whole(style::general::spacing.y + 4.f * style::scale)), top = (double)at * row_height, bottom = top + (double)(more + 1) * row_height;
    const double most = larger((double)rows.count() * row_height - height, 0.0), before = surface->scroll_target;
    const double to = clamp(smaller(larger(before, bottom + room - height), top - room), 0.0, most);
    if (to == before)
        return;
    surface->scroll_target = to;
    surface->scroll_eased = clamp(surface->scroll_eased, to - height, to + height); // not through all of it
    ui::animate();
}

void t_tree::move() { // further open, or closed
    if (moving.id) {
        const t_id key = animations::key("open", moving.id);
        amount = core::trial ? animations::get(key) : animations::set(key, opens ? 1.f : 0.f, style::themes::active.fold.speed);
        if (amount == (opens ? 1.f : 0.f) && !core::trial) {
            if (opens)
                to_show = moving.at, more_to_show = moving_rows;
            settle();
        }
    }
    const core::t_surface* const surface = core::find(body_id);
    const double all = moving.id ? (double)moving_rows * row_height : 0.0;
    shown = (float)whole((float)smaller(all, surface ? (double)surface->size.y : all) * amount); // a long one would be open at once
    hidden = all - shown;
}

void t_tree::take_keys() {
    if (core::trial || rows.count() == 0 || !input::focused())
        return;
    if (stop.id != current.id && core::has_keyboard(stop.id)) // tab went to the first one that shows
        if (const t_one one = rows.find(stop.in, stop.id, stop.index); one.row)
            current = where(one);
    if (core::has_keyboard(current.id))
        arrow = 0;
    const t_id at = arrow ? arrow : current.id;
    if (!core::has_keyboard(at))
        return;
    const auto pressed = [at](int key) { return core::focus_key(at, key, false); };
    const core::t_surface* const surface = core::find(body_id);
    const int page = larger(surface ? (int)(surface->size.y / row_height) - 1 : 1, 1);
    int by = 0;
    bool any = false;
    for (const auto& [key, rows] : { std::pair(keys::up, -1), std::pair(keys::down, 1), std::pair(keys::page_up, -page), std::pair(keys::page_down, page), std::pair(keys::home, -INT_MAX / 2), std::pair(keys::end, INT_MAX / 2) })
        if (pressed(key))
            by = rows, any = true;
    const bool right = pressed(keys::right), left = pressed(keys::left), space = pressed(keys::space) && input::key_pressed(keys::space, false), enter = pressed(keys::enter) && input::key_pressed(keys::enter, false);
    if (!any && !right && !left && !space && !enter)
        return;
    if (std::exchange(arrow, 0))
        send_keyboard(current.id);
    if (!opens)
        settle(); // what's in the one that closes isn't there anymore for the keys
    const t_one one = rows.at(current.at);
    if (!one.row)
        return;
    int to = (int)clamp((int64_t)one.at + by, (int64_t)0, (int64_t)rows.count() - 1);
    if (right && !rows.is_open(one))
        toggle(one, true);
    else if (right && one.opened >= 0)
        to = one.at + 1;
    if (left && rows.is_open(one))
        toggle(one, false);
    else if (left && one.branch > 0)
        to = rows.branch(one.branch).at;
    if (space || enter)
        go_to(one);
    if (enter) {
        done.opened = one.row;
        toggle(one, !rows.is_open(one));
    }
    if (to != one.at) {
        go_to(rows.at(to));
        send_keyboard(current.id);
        show(to);
    }
}

void t_tree::take_clicks() {
    if (now.clicked >= 0) {
        const t_one one = rows.at(now.clicked);
        held = now.clicked;
        if (now.on_arrow) { // that picks nothing
            clicks = 0;
            arrow = one.id;
            if (!current.id)
                current = where(one);
            toggle(one, !rows.is_open(one));
        }
        else {
            clicks = input::mouse_clicks(input::left) > 1 && now.clicked == current.at ? clicks + 1 : 1;
            go_to(one);
        }
    }
    else if (now.let_go_of >= 0) {
        const t_one one = rows.at(now.let_go_of);
        if (clicks == 2)
            done.opened = one.row;
        if (clicks > 0 && (clicks == 2) == picks) // the second click of a double one doesn't close what the first one opened
            toggle(one, !rows.is_open(one));
    }
    if (now.clicked_right >= 0) // the menu is about it
        go_to(rows.at(now.clicked_right));
    if (now.typed_in >= 0)
        current = where(rows.at(now.typed_in));
    if (now.reached >= 0) {
        if (const t_one one = rows.at(now.reached); chosen.id)
            go_to(one);
        else
            current = where(one);
    }
    if (now.asked >= 0) {
        const t_one one = rows.at(now.asked);
        go_to(one);
        if (!picks)
            toggle(one, !rows.is_open(one));
    }
    if (now.to_open >= 0)
        toggle(rows.at(now.to_open), true);
    if (now.to_close >= 0)
        toggle(rows.at(now.to_close), false);
    if (now.clicked >= 0 || now.clicked_right >= 0 || now.asked >= 0)
        ui::animate(); // some of them were drawn before that
}

// how it looks

void t_tree::text(const t_rect& rect, bool over) { // value's, there's as much room for it
    const style::t_look::t_table& look = style::themes::active.table;
    const std::string_view all = value.shown.substr(0, value.shown.find('\n'));
    const float middle = rect.center().y, before = value.icon ? whole(line * 1.4f) : 0.f;
    const std::string_view fits = render::text::fitting(all, rect.width() - before);
    const t_rgba color = value.colored ? value.color : look.text;
    if (value.icon)
        render::icon(core::drawlist(), value.icon, t_vec2(rect.min.x + line * 0.5f, middle), line, color);
    if (fits.size() < all.size() && over)
        cut = { std::string(all), rect, core::surface() };
    render::text::draw(core::drawlist(), whole(t_vec2(rect.min.x + before, middle - line * 0.5f)), color, fits.data(), fits.data() + fits.size());
}

void t_tree::widgets_in(const t_one& one, const t_rect& rect, bool shows) {
    core::t_surface* const surface = core::surface();
    t_rect inside = rect;
    const auto fill = [&] {
        const core::t_cell_before before = core::begin_cell(inside, true);
        core::push_id((int)one.id);
        (*source->show)(one.row, &value);
        core::pop_id();
        return core::end_cell(before);
    };
    if (tallest <= 0.f) {
        core::begin_measure();
        tallest = fill().y;
        core::end_measure();
    }
    inside.min.y += whole((row_height - tallest) * 0.5f);
    const t_rect clip = surface->clip;
    if (!shows) { // the keyboard is in there
        surface->clip = t_rect();
        surface->drawlist.push_clip(t_vec2(), t_vec2(), true);
    }
    const float height = fill().y;
    if (!shows) {
        surface->drawlist.pop_clip();
        surface->clip = clip;
    }
    if (height > tallest && !core::trial) {
        tallest = height;
        ui::animate();
    }
}

void t_tree::row(const t_one& one, const t_rect& rect, bool shows) {
    const style::t_look::t_table& look = style::themes::active.table;
    const bool has_any = rows.can_open(one), open = has_any && rows.is_open(one), is_picked = chosen.id && one.at == chosen.at, stops = one.at == stop.at;
    const float step = whole(line * 1.1f), left = rect.min.x + side + step * (float)one.depth, x = left + whole(line * 1.2f); // where the arrow and what it shows are
    const style::scoped passed(core::passed_over, !stops); // widgets in the other ones too
    const bool visible = core::add(rect, one.id) && shows, over = visible && core::hoverable(rect, 0);
    const core::t_last itself = core::last;
    const bool is_text = source->show->kind != t_table_value::nothing;
    if (is_text) {
        (*source->show)(one.row, &value);
        if (value.kind == t_table_value::number || value.kind == t_table_value::flag) {
            char number[32];
            snprintf(number, sizeof(number), "%.10g", value.type >= t_table_value::single_precision && value.kind == t_table_value::number ? value.fraction : (double)value.integer);
            value.own = number;
            value.shown = value.own;
        }
    }
    if (accessibility::active) {
        static std::string said;
        said = is_text ? value.shown : std::string_view();
        accessibility::item(e_role::tree_row, is_text ? "" : nullptr, { .state = (is_picked ? accessibility::state_picked : 0u) | (has_any ? accessibility::state_opens : 0u) | (open ? accessibility::state_open : 0u),
            .position = one.index + 1, .count = rows.branch(one.branch).count, .depth = one.depth + 1 });
        accessibility::name(said.c_str());
        if (bool on; accessibility::given_open(one.id, &on))
            (on ? now.to_open : now.to_close) = one.at;
    }
    if (visible) {
        const core::t_surface* const surface = core::surface();
        const bool rests = surface->scroll_target == surface->scroll_eased; // rows that go by under the mouse don't light up
        render_row_animated(one.id, rect, is_picked ? look.row_picked : look.row.get(over && rests, core::active() == one.id), over && rests);
        const float thickness = larger(rounded(style::scale), 1.f);
        for (int i = 0; i < one.depth; i++) { // one for each that it's in
            const float at = whole(rect.min.x + side + step * (float)i + line * 0.5f);
            core::drawlist()->fill_rect(t_vec2(at, rect.min.y), t_vec2(at + thickness, rect.max.y), look.line);
        }
        if (has_any)
            render::open_arrow(core::drawlist(), t_vec2(left + line * 0.5f, rect.center().y), line * 0.28f, style::themes::active.fold.arrow, one.id == moving.id ? amount : open ? 1.f : 0.f);
    }
    const t_rect inside(x, rect.min.y, larger(rect.max.x - side, x + line), rect.max.y);
    if (!is_text) {
        accessibility::begin_last();
        const int from = core::item_count();
        widgets_in(one, inside, visible);
        for (int i = from; i < core::item_count() && !core::trial; i++)
            if (core::has_keyboard(core::item_at(i)))
                now.typed_in = one.at, widget = core::item_at(i), widget_at = i - from;
        if (widget_next >= 0 && stops && shows && core::item_count() > from && !core::trial) // the same one as in the row that it comes from
            send_keyboard(core::item_at(smaller(from + std::exchange(widget_next, -1), core::item_count() - 1)));
        accessibility::end();
    }
    else if (visible)
        text(inside, over);

    const bool pressed = core::button(rect, one.id);
    if (core::activated(one.id) && over) // the app may have two that it can't tell apart
        now.clicked = one.at, now.on_arrow = has_any && input::mouse_pos().x >= left - side && input::mouse_pos().x < x;
    else if (pressed)
        (core::pressed_by_keyboard() ? now.asked : now.let_go_of) = one.at;
    if (over && input::mouse_clicked(input::right))
        now.clicked_right = one.at;
    if (one.id != current.id && one.id != arrow && !now.sent && now.clicked != one.at && core::has_keyboard(one.id))
        now.reached = one.at;
    if (source->after) {
        core::last = itself;
        core::push_id((int)one.id);
        (*source->after)(one.row, &value);
        core::pop_id();
    }
}

void t_tree::body(const t_rect& rect) {
    const int count = rows.count();
    if (!core::trial) {
        if (to_show >= 0)
            show(std::exchange(to_show, -1), more_to_show);
        else if (moving.id && opens)
            show(moving.at, moving_rows);
    }
    core::t_surface* const surface = core::begin_surface(body_id, core::t_surface::scroll_area, rect.min, rect.size(), t_vec2(), (double)count * row_height - hidden);
    const double top = (double)surface->pos.y - surface->scroll;
    const int inside = moving.id ? moving.at + 1 : count, after = moving.id ? inside + moving_rows : count; // what's in the one that moves is between them
    const auto row_at = [&](float y) {
        const double at = (y - top) / row_height;
        return clamp(at < inside + shown / row_height ? at : at + hidden / row_height, 0.0, (double)count);
    };
    on_screen.from = (int)row_at(surface->clip.min.y);
    on_screen.to = surface->clip.height() > 0.f ? (int)ceil(row_at(surface->clip.max.y)) : on_screen.from;
    cut_off = { inside + (int)ceilf(shown / row_height), after };
    const t_one stops = rows.at(current.id ? current.at : on_screen.from);
    if (stop.id != stops.id && core::has_keyboard(stop.id))
        left = stop;
    stop = stops.row ? where(stops) : t_where();

    const auto build = [&](int at, bool shows) {
        const t_one one = rows.at(at);
        const float y = (float)(top + (double)at * row_height - (at >= after ? hidden : 0.0)), end = (float)(top + (double)inside * row_height) + shown;
        const bool is_cut = shows && at >= inside && at < after && y + row_height > end;
        if (!one.row)
            return;
        const t_rect clip = surface->clip;
        if (is_cut) {
            surface->clip.max.y = smaller(clip.max.y, end);
            surface->drawlist.push_clip(t_vec2(rect.min.x, y), t_vec2(rect.max.x, end), true);
        }
        row(one, t_rect(rect.min.x, y, rect.max.x - style::scrollbar::width, y + row_height), shows);
        if (is_cut) {
            surface->drawlist.pop_clip();
            surface->clip = clip;
        }
    };
    // some are there although they don't show: the one with the keyboard, and the one that's held, or it would let go. and a reader
    // gets lost when the one that the keyboard just came from is gone
    if (!input::mouse_down(input::left))
        held = -1;
    const bool keeps_left = accessibility::active && left.id && rows.at(left.at).id == left.id;
    int hidden_ones[] = { stop.at, held < count ? held : -1, keeps_left ? left.at : -1 };
    std::sort(std::begin(hidden_ones), std::end(hidden_ones));
    const auto build_hidden = [&](int from, int to) {
        for (int i = 0; i < (int)std::size(hidden_ones); i++)
            if (hidden_ones[i] >= from && hidden_ones[i] < to && (i == 0 || hidden_ones[i] != hidden_ones[i - 1]))
                build(hidden_ones[i], false);
    };
    build_hidden(0, on_screen.from);
    for (int at = on_screen.from; at < on_screen.to; at++) {
        if (at == cut_off.from && at < cut_off.to) {
            build_hidden(cut_off.from, cut_off.to);
            at = cut_off.to;
        }
        if (at < on_screen.to)
            build(at, true);
    }
    build_hidden(on_screen.to, INT_MAX);
    const t_one top_one = rows.at(on_screen.from);
    first = top_one.row ? where(top_one) : t_where();

    if (count == 0 && source->empty) {
        const t_rect place(rect.min, t_vec2(rect.max.x, rect.min.y + smaller(rect.height(), row_height * 5.f)));
        core::add(place, 0);
        accessibility::item(e_role::text, source->empty);
        render::text::draw_aligned(core::drawlist(), place.min, place.max, t_vec2(0.5f, 0.5f), style::themes::active.table.faint, source->empty);
    }
    else if (chosen.id && now.clicked < 0 && now.clicked_right < 0 && (input::mouse_clicked(input::left) || input::mouse_clicked(input::right)) && core::hoverable(surface->rect(), 0)
        && input::mouse_pos().y >= top + (double)count * row_height - hidden && !core::trial) { // under the last one, that's none
        chosen = {}, told = nullptr;
        done.changed = true;
    }
    if (now.typed_in >= 0 && !core::typing())
        for (const int key : { keys::up, keys::down }) {
            const int next = now.typed_in + (key == keys::up ? -1 : 1);
            if (next < 0 || next >= count || core::key_taken(key) || !core::focus_key(widget, key, false))
                continue;
            now.typed_in = next;
            widget_next = widget_at;
            show(next);
        }
    core::end_surface();
}

t_tree_done t_tree::build(const char* label, const t_tree_source& from, void* by_app, bool can_pick) {
    const std::optional<t_remembered> before = core::trial ? std::optional(static_cast<const t_remembered&>(*this)) : std::nullopt; // nobody sees this frame, so nothing is remembered of it
    seen = ui::time;
    source = &from, picks = can_pick;
    done = {}, now = {};
    const t_id id = core::id(label);
    body_id = hash("##rows", id);
    line = core::font_size(), side = whole(style::frame::size_padding.x * 0.6f);
    row_height = row_height_of(from);
    follow_rows(by_app);
    take_keys();
    move();

    const t_vec2 pos = whole(core::cursor());
    const t_rect all(pos, pos + t_vec2(whole(core::room().x), height_of(from, row_height, (double)rows.count() * row_height - hidden)));
    core::layout(all);
    accessibility::begin(id, e_role::tree, label, { .count = rows.count() });
    accessibility::extent(all);
    body(all);
    accessibility::end();
    if (!cut.text.empty()) { // all of a text that there's no room for, where the mouse is on it
        core::last = { hash("##cut", body_id), cut.rect, cut.surface, false };
        tooltip(cut.text.c_str());
        cut.text.clear();
    }
    if (!core::trial)
        take_clicks();

    done.count = rows.count();
    done.picked = core::trial || elsewhere ? by_app : chosen.id ? told : nullptr;
    // what comes after it, a menu::context() or a tooltip(), is about the row that the keyboard is on, and for the mouse all of them
    core::t_surface* const surface = core::find(body_id);
    t_rect about = surface->rect();
    if (core::has_keyboard(current.id) && !input::mouse_clicked(input::right)) {
        about.min.y = (float)(surface->pos.y - surface->scroll + (double)current.at * row_height);
        about.max.y = about.min.y + row_height;
    }
    core::last = { current.id, about, surface, true };
    if (before) {
        static_cast<t_remembered&>(*this) = *before;
        done.changed = false, done.opened = nullptr;
    }
    return done;
}

t_tree_done mira::widgets::tree(const char* label, const t_tree_source& source, void* picked, bool picks) {
    if (core::measuring()) {
        const auto known = remembered.find(core::id(label));
        const float row_height = row_height_of(source);
        core::layout(t_vec2(whole(core::room().x), height_of(source, row_height, (double)(known != remembered.end() ? known->second.count() : source.count(source, nullptr)) * row_height)));
        return { .picked = picked };
    }
    core::once_a_second([] { core::forget_oldest(remembered, 100, [](const t_tree& tree) { return tree.seen; }); });
    return remembered[core::id(label)].build(label, source, picked, picks);
}

static const mira::ui::t_kept kept(remembered);
