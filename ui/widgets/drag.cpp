#include "../ui.h"
#include "../render/copied.h"
#include "../layout/glides.h"
#include <algorithm>

// what's dragged from one widget to another. where it can go is known from the frame before: the smallest of those that have the mouse
// over them gets it, whatever order they're added in. the picture and the line are drawn once the whole frame is there, so they're on top

using namespace mira;

namespace {
    struct t_way { // what's on it
        widgets::drag::t_kind kind = nullptr; // null when nothing is
        std::shared_ptr<const void> what;
        t_id from = 0, widget = 0;
        t_id glide = 0;        // layout::glides() that it's in
        t_rect rect;           // where that was last
        t_vec2 held;           // where on it the mouse has it
        t_vec2 at;             // the mouse, in the window. where it was let go once it was
        std::string label;
        render::t_copy picture;
        int begun = 0;         // which frame
        bool late = false;     // it was let go right away, where it can go is only known in the next frame
        bool let_go = false;   // takes() has it in this frame
        t_id text_box = 0;     // it was selected there
    };
    struct t_press { t_id from = 0; t_vec2 at, held; float size = 0.f; int frame = -1; };
    struct t_place { t_id id = 0, widget = 0; t_rect rect; widgets::e_takes where = widgets::takes_on_it; }; // in the window
    struct t_line { bool on = false, beside = false; t_rect rect; }; // in the window
    struct t_picture { core::t_last before; bool described = false, passed_over = false; }; // what end_picture() puts back
}
static t_way way;
static t_press press;
static std::vector<t_place> places; // for what's on its way, of this frame up to now
static t_id over = 0;               // the one that has it, from the last one's
static t_line line;                 // between two
static t_place on_it;               // the one it's over, not between two
static double fading = 0.0;         // up to then something may still be fading out
static bool here = false;           // the last drags() is of what's on its way
static int nameless[2] = {};        // how many drags() and takes() of widgets without an id there were in this frame
static t_picture put_back;

static t_id drags_id(t_id value) { // of drags(), by its widget and what it stands for
    const t_id id = core::last.id;
    const int nth = id ? 0 : nameless[0]++;
    return hash_of(value ? value : (t_id)nth, id ? hash("##drags", id) : core::id("##drags"));
}

static float size_of(const t_rect& rect) { return larger(rect.width(), 0.f) * larger(rect.height(), 0.f); }

static t_id under(t_vec2 mouse) { // of the places, the smallest
    const t_place *found = nullptr, *same = nullptr; // same: about the same widget, one is for on it and one for next to it
    for (const t_place& place : places) {
        if (!place.rect.contains(mouse))
            continue;
        if (found && place.widget && place.widget == found->widget) {
            same = found->where == place.where ? nullptr : found; // or an app's takes<std::string>() after a text box, that one is before the box
            found = &place;
        }
        else if (!found || size_of(place.rect) < size_of(found->rect)) {
            found = &place;
            same = nullptr;
        }
    }
    if (!found)
        return 0;
    if (same) { // a quarter at each end is for next to it
        const t_place& next = found->where == widgets::takes_on_it ? *same : *found, &on = &next == found ? *same : *found;
        const bool beside = next.where == widgets::takes_beside;
        const float at = beside ? (mouse.x - on.rect.min.x) / larger(on.rect.width(), 1.f) : (mouse.y - on.rect.min.y) / larger(on.rect.height(), 1.f);
        return at < 0.25f || at > 0.75f ? next.id : on.id;
    }
    return found->id;
}

static bool let_go(int frame, bool only_moved) { // what was dragged goes on from there in the next one, when it can. false when it can't
    if (layout::let_go.frame != frame && way.glide && !way.picture.empty() && way.at.x != -FLT_MAX)
        layout::let_go = { .id = way.glide, .pos = widgets::drag::place(), .frame = frame, .only_moved = only_moved };
    return layout::let_go.frame == frame;
}

static void ends_it() {
    way = {};
    over = 0;
    line = {};
    fading = ui::time + 1.0;
    ui::animate(); // what was over its place may look different now
}

static void frame_begins() {
    nameless[0] = nameless[1] = 0;
    here = false;
    if (core::trial)
        return;
    if (!input::mouse_down(input::left) && !input::mouse_released(input::left)) // one that's over right away begins once it's let go
        press = {};
    if (!way.kind)
        return;
    const bool late = way.late, released = late || input::mouse_released(input::left);
    if (input::take(keys::escape) || input::mouse_clicked(input::right) || (!released && !input::mouse_down(input::left))) {
        let_go(core::frame() - 1, false);
        ends_it();
    }
    else {
        if (!late)
            way.at = input::mouse_in_window();
        over = under(way.at);
        way.late = released && way.begun == core::frame() - 1;
        way.let_go = released && !way.late;
        if (way.late)
            ui::animate();
        if (!released)
            core::scroll_at_edge();
    }
    places.clear();
    line.on = false;
    on_it.widget = 0; // it says so again when it's there still
}

static void draw_label(t_vec2 mouse) { // like a tooltip that goes along
    const style::t_look::t_tooltip& look = style::themes::active.tooltip;
    const t_vec2 padding = whole(style::frame::size_padding * 0.8f), away = whole(t_vec2(14.f, 14.f) * style::scale);
    const std::string_view text = render::text::fitting(way.label.c_str(), smaller(look.width * style::scale, ui::display_size.x - padding.x * 4.f));
    const t_vec2 size = whole(render::text::size(text.data(), text.data() + text.size()) + padding * 2.f + t_vec2(0.99f, 0.99f));
    const t_vec2 pos = clamp(whole(mouse) + away, t_vec2(0.f, 0.f), larger(ui::display_size - size, t_vec2(0.f, 0.f)));
    const core::t_surface* const surface = popup::begin_floating(hash("##dragged"), pos, size, padding, false);
    render::text::draw(core::drawlist(), surface->pos + padding, look.text, text.data(), text.data() + text.size());
    core::end_surface();
}

namespace {
    struct t_shown { // the picture, next to the mouse
        t_rect inside, rect; // rect: with the frame
        bool cut, framed;
        explicit t_shown(t_vec2 mouse) {
            const t_vec2 all = way.picture.size(), size = whole(smaller(all, t_vec2(360.f, 240.f) * style::scale)), last = larger(size - t_vec2(1.f, 1.f), t_vec2(0.f, 0.f));
            cut = size.x < whole(all.x) || size.y < whole(all.y);
            framed = cut || way.picture.ground() == 0.f;
            inside.min = floored(mouse - clamp(way.held - way.picture.begins(), t_vec2(0.f, 0.f), last) + t_vec2(0.5f, 0.5f));
            inside.max = inside.min + size;
            rect = inside;
            if (way.picture.ground() == 0.f)
                rect.expand(whole(t_vec2(8.f, 4.f) * style::scale));
        }
        bool hides(t_rect what) const { // more than half of it
            const float all = size_of(what);
            what.clip(rect);
            return size_of(what) > all * 0.5f;
        }
    };
}

static void draw_picture(const t_shown& picture) {
    const t_rect& rect = picture.rect;
    core::t_surface* const surface = core::begin_surface(hash("##dragged"), core::t_surface::popup, t_vec2(0.f, 0.f), ui::display_size, t_vec2());
    surface->shown = true;
    t_drawlist* const list = core::drawlist();
    const style::t_look::t_popup& look = style::themes::active.popup;
    const float rounding = (float)style::general::rounding;
    const auto draw = [&](const t_rect& part, float alpha) {
        if (part.width() <= 0.f || part.height() <= 0.f)
            return;
        list->push_clip(part.min, part.max);
        const int from = list->vertices.size();
        if (way.picture.ground() < 0.9f) // it would be hard to read over others
            effects::blur(list, rect.min, rect.max, look.tint, rounding, style::window::glass_blur);
        if (picture.cut)
            list->push_clip(picture.inside.min, picture.inside.max, true);
        way.picture.draw(list, picture.inside.min);
        if (picture.cut)
            list->pop_clip();
        if (picture.framed)
            list->rect(rect.min, rect.max, look.border, rounding, larger(1.f, rounded(look.border_size * style::scale)));
        render::fade(list, from, alpha);
        list->pop_clip();
    };

    // a small place that it would hide is in front of it
    t_rect place = core::from_window(on_it.rect);
    const float in_front = animations::set(animations::key("dragged_hides"), on_it.widget && over == on_it.id && picture.hides(place) ? 1.f : 0.f, style::themes::active.drop.speed);
    constexpr float far_away = 100000.f;
    if (!on_it.widget || in_front == 0.f)
        draw(t_rect(-far_away, -far_away, far_away, far_away), 1.f);
    else {
        place = t_rect(floored(place.min), floored(place.max + t_vec2(0.99f, 0.99f)));
        draw(t_rect(-far_away, -far_away, far_away, place.min.y), 1.f);
        draw(t_rect(-far_away, place.min.y, place.min.x, place.max.y), 1.f);
        draw(t_rect(place.max.x, place.min.y, far_away, place.max.y), 1.f);
        draw(t_rect(-far_away, place.max.y, far_away, far_away), 1.f);
        if (in_front < 1.f)
            draw(place, 1.f - in_front);
    }
    core::end_surface();
    if (on_it.widget)
        render::drop_outline(on_it.id, core::from_window(on_it.rect));
}

static void frame_ends() {
    const t_vec2 mouse = input::mouse_pos();
    const t_rect between = core::from_window(line.rect);
    const bool goes_on = way.let_go && let_go(core::frame(), over != 0); // back to where it was, when nothing took it
    const bool shows = way.kind && (!way.let_go || goes_on) && mouse.x != -FLT_MAX;
    if (line.on || ui::time < fading)
        render::drop_line(hash("##drop_line"), between, line.beside, line.on);
    bool hidden = false;
    if (shows && !way.label.empty())
        draw_label(mouse);
    else if (shows && !way.picture.empty()) {
        const t_shown picture(mouse);
        draw_picture(picture);
        const t_vec2 half(line.beside ? 0.5f : 0.f, line.beside ? 0.f : 0.5f);
        hidden = line.on && picture.hides(t_rect(between.min - half, between.max + half));
    }
    if (line.on || ui::time < fading) // one that it would hide is in front of it too
        render::drop_line(hash("##drop_line_in_front"), between, line.beside, hidden);
    if (way.let_go)
        ends_it();
}

bool mira::widgets::drag::far_enough(t_vec2 pressed_at) {
    const float far_away = 4.f * style::scale;
    return length_squared(input::mouse_pos() - pressed_at) > far_away * far_away;
}

bool mira::widgets::drag::starts(t_kind kind, t_id value) {
    begins = frame_begins;
    ends = frame_ends;
    here = false;
    if (core::measuring())
        return false;
    const core::t_last& last = core::last;
    const t_id id = drags_id(value);
    if (way.kind) {
        here = way.from == id && way.kind == kind;
        if (here && !core::trial) {
            way.rect = core::in_window(last.rect);
            t_rect rect = way.rect;
            rect.clip(core::clip_in_window(last.surface));
            places.push_back({ 0, 0, rect }); // let go on itself it stays where it is, whatever it's in doesn't get it
        }
        return false;
    }
    if (core::disabled || core::trial)
        return false;
    const t_vec2 mouse = input::mouse_pos();
    if (input::mouse_clicked(input::left) && core::only_pressed() && core::over_last(true) && (press.frame != core::frame() || size_of(last.rect) < press.size)) {
        // where on it, from where it begins in the ui
        const bool turned = t_drawlist::frame.turned;
        press = { id, mouse, t_vec2(turned ? last.rect.max.x - mouse.x : mouse.x - last.rect.min.x, mouse.y - last.rect.min.y), size_of(last.rect), core::frame() };
    }
    if (press.from != id || !far_enough(press.at))
        return false;
    if (input::mouse_down(input::left))
        core::let_go();
    way = {};
    way.at = input::mouse_in_window();
    way.late = !input::mouse_down(input::left);
    way.kind = kind;
    way.from = id;
    way.widget = last.id;
    way.glide = last.surface && last.surface->group.glides ? last.surface->group.id : 0;
    way.rect = core::in_window(last.rect);
    way.held = press.held;
    way.begun = core::frame();
    press = {};
    if (way.late)
        ui::animate();
    return here = true;
}

void mira::widgets::drag::begin(std::shared_ptr<const void> what, const char* label) {
    way.what = std::move(what);
    way.label = label ? std::string(label, render::text::label_end(label)) : std::string();
}

void mira::widgets::drag::begin_text(std::string text, t_id box) {
    if (text.empty()) // it was typed over since the mouse is held
        return;
    begins = frame_begins;
    ends = frame_ends;
    core::let_go();
    way = {};
    way.at = input::mouse_in_window();
    way.kind = &kind_of<std::string>;
    way.from = hash("##drags", box);
    way.text_box = box;
    way.begun = core::frame();
    const size_t first = smaller(text.find_first_not_of("\r\n\t "), text.size()), last = smaller(text.find_first_of("\r\n", first), text.size());
    way.label = text.substr(first, last - first) + (text.find_first_not_of("\r\n\t ", last) == text.npos ? "" : "\xE2\x80\xA6"); // its first line
    way.what = std::make_shared<std::string>(std::move(text));
}

widgets::drag::t_text mira::widgets::drag::over_text(t_id box, const t_rect& frame) {
    if (way.kind != &kind_of<std::string> || !way.what || core::disabled || core::trial || core::measuring() || core::popup_level() != core::popup_count())
        return {};
    const t_id id = hash("##takes_text", box);
    t_rect rect = core::in_window(frame);
    rect.clip(core::clip_in_window(core::last.surface));
    if (rect.width() <= 0.f || rect.height() <= 0.f)
        return {};
    places.push_back({ id, box, rect });
    if (over != id)
        return {};
    return { true, way.let_go, input::key_down(keys::control), way.text_box };
}

bool mira::widgets::drag::begin_picture() {
    if (!here || core::trial)
        return false;
    put_back = { core::last, accessibility::active, core::passed_over };
    accessibility::active = false; // it's what's there already
    core::passed_over = true;
    const t_rect window = core::window_rect();
    const float width = core::last.rect.width();
    core::t_surface* const surface = core::begin_surface(hash("##drag_picture"), core::t_surface::popup, window.min, t_vec2(width, window.height()), t_vec2());
    surface->shown = false; // only its copy
    surface->item_width = width;
    return true;
}

void mira::widgets::drag::end_picture() {
    core::t_surface* const surface = core::surface();
    way.picture.take({ .rect = t_rect(surface->pos, larger(surface->cursor_max, surface->pos + t_vec2(1.f, 1.f))), .surface = surface });
    core::end_surface();
    core::last = put_back.before;
    accessibility::active = put_back.described;
    core::passed_over = put_back.passed_over;
}

bool mira::widgets::drag::on_its_way(bool shows) {
    if (!here)
        return false;
    const core::t_last& last = core::last;
    if (shows && way.label.empty() && !core::trial && (way.picture.empty() || core::clip_in_window(last.surface).contains(core::in_window(last.rect)))) // scrolled away it stays what it was
        way.picture.take(last);
    render::fade(last.surface, last.vertices, last.areas, style::themes::active.drop.faint);
    return true;
}

t_id mira::widgets::drag::from() { return way.kind ? way.from : 0; }
t_vec2 mira::widgets::drag::place() {
    const t_vec2 mouse = core::from_window(way.at);
    return floored(mouse - t_vec2(t_drawlist::frame.turned ? way.rect.width() - way.held.x : way.held.x, way.held.y) + t_vec2(0.5f, 0.5f));
}
const void* mira::widgets::drag::what(t_kind kind) { return way.kind == kind ? way.what.get() : nullptr; }

static t_rect room_inside(const core::t_surface* s) { // where things can be put in what's being filled
    const t_rect& all = s->hover_rect; // of the ui
    const t_draw_frame& frame = t_drawlist::frame;
    if (s->in_cell)
        return t_rect(s->cell.min.x, s->cell.min.y, s->cell.max.x, larger(s->cell.max.y, s->cursor_max.y));
    return frame.turned ? t_rect(frame.turned_about - all.max.x, all.min.y, frame.turned_about - all.min.x, all.max.y) : all;
}

widgets::t_landed mira::widgets::lands(drag::t_kind kind, e_takes where, const char* text) {
    if (core::measuring())
        return {};
    drag::begins = frame_begins;
    drag::ends = frame_ends;
    const bool inside = where == takes_inside, next_to = where == takes_between || where == takes_beside;
    core::t_last last = core::last;
    if (inside)
        last = { .rect = room_inside(core::surface()), .surface = core::surface() };
    const int nth = inside || last.id ? 0 : nameless[1]++;
    if (!last.surface || (!way.kind && ui::time >= fading))
        return {};
    const t_id id = hash_of((int)where, hash_of(kind, last.id ? hash("##takes", last.id) : hash_of(nth, core::id("##takes")))); // it can take several kinds

    t_rect rect = core::in_window(last.rect);
    const bool itself = !inside && ((last.id && last.id == way.widget) || rect == way.rect); // where it comes from
    const bool fits = way.kind == kind && way.what && !itself && !core::disabled && core::popup_level() == core::popup_count() && !core::trial;
    const bool has_it = fits && over == id;
    const t_vec2 mouse = way.at, middle = rect.center();
    const bool after = where == takes_beside ? (mouse.x > middle.x) != core::mirrored() : mouse.y > middle.y;
    const t_vec2 gap = where == takes_beside ? t_vec2(style::general::spacing.x * 0.5f, 0.f) : where == takes_between ? t_vec2(0.f, style::general::spacing.y * 0.5f) : t_vec2();
    t_rect all = rect;
    all.expand(gap); // there's nothing between two of them
    all.clip(core::clip_in_window(last.surface));

    if (next_to && has_it) { // the line, where it shows
        const t_rect clip = core::clip_in_window(last.surface);
        const float half = larger(1.f, style::themes::active.drop.border_size * style::scale);
        const bool beside = where == takes_beside, ends = beside ? after != core::mirrored() : after; // to the right of it or under it
        const t_vec2 from = beside ? t_vec2(ends ? rect.max.x + gap.x : rect.min.x - gap.x, rect.min.y) : t_vec2(rect.min.x, ends ? rect.max.y + gap.y : rect.min.y - gap.y);
        const t_vec2 to = beside ? t_vec2(from.x, rect.max.y) : t_vec2(rect.max.x, from.y);
        const t_vec2 low = clip.min + t_vec2(half, half), high = larger(low, clip.max - t_vec2(half, half));
        line = { true, beside, t_rect(clamp(from, low, high), clamp(to, low, high)) };
    }
    if (!next_to) {
        render::drop_place(id, core::from_window(all), text, fits && (text || has_it), has_it);
        if (has_it || on_it.id == id)
            on_it = { id, 1, all };
    }
    if (!fits || all.width() <= 0.f || all.height() <= 0.f)
        return {};
    places.push_back({ id, inside ? 0 : last.id ? last.id : hash_bytes(&rect, sizeof(rect)), all, where });
    return { has_it && way.let_go, after, input::key_down(keys::control) };
}

static const ui::t_kept kept(way, press, places, over, line, on_it, fading, here, nameless, put_back);
