#include "../ui.h"
#include "../render/copied.h"
#include "glides.h"
#include <algorithm>

// glides(): what has another place than in the last frame is drawn where it was, and goes to the new one like on a spring that doesn't
// swing. everything but the drawing and the mouse has it where it ends up from the start: the room it takes, how far its surface scrolls,
// where the keyboard goes. a place is counted from where what's around it begins: a flow, a grid, a list or another one that glides

using namespace celosia;
using layout::let_go;

namespace {
    struct t_known { // one of them, in a frame
        t_id id = 0, group = 0;
        float x = 0.f;       // its place in the group
        double y = 0.0;
        t_vec2 at;           // and in the ui
        double cut = 0.0;    // of the surface then
        t_vec2 size;
        t_vec2 left, speed;  // how far it still has to go, and how fast that changes
        t_vec2 past;         // it goes to the edge of what shows when its place isn't in there, how far that's from it
        double moved = -1.0; // when it got another place last
        float scale = 0.f;   // style::scale, 0 when its place wasn't known
        float shows = 1.f;   // it's new and fades in
        bool found = false;  // the next frame has it too

        t_vec2 by() const { return floored(left + past + t_vec2(0.5f, 0.5f)); } // from its place to where it's drawn
    };
    struct t_seen { // a group
        t_id id = 0;
        t_rect view;
        bool glides = false; // something in it does
        t_id on_top = 0;     // the one that gets the mouse, 0 when there's none or they aren't over each other
        bool looked = false; // for that one
    };
}
static std::vector<t_known> all, last;  // of this frame so far, and of the last one
static std::vector<t_seen> groups, last_groups;
static std::vector<int> by_id;          // where in the last one's, a hash table. only made when they aren't in the order they were
static bool indexed = false;
static int frame = -2, next = 0;        // next: after the one that was found last

static void next_frame() {
    if (frame == core::frame())
        return;
    std::swap(all, last);
    std::swap(groups, last_groups);
    if (frame != core::frame() - 1) { // there were none in it
        last.clear();
        last_groups.clear();
    }
    all.clear();
    groups.clear();
    frame = core::frame();
    next = 0;
    indexed = false;
}

static size_t slot_of(t_id id) { return id * 2654435769u >> 5 & (by_id.size() - 1); }

static void index() {
    size_t size = 16;
    while (size < last.size() * 2)
        size *= 2;
    by_id.assign(size, -1);
    for (int i = 0; i < (int)last.size(); i++) {
        size_t slot = slot_of(last[i].id);
        while (by_id[slot] >= 0)
            slot = (slot + 1) & (size - 1);
        by_id[slot] = i;
    }
    indexed = true;
}

static t_known* find(t_id id) { // null when it wasn't there in the last frame
    if (next < (int)last.size() && last[next].id == id)
        return &last[next++];
    if (!indexed)
        index();
    for (size_t slot = slot_of(id); by_id[slot] >= 0; slot = (slot + 1) & (by_id.size() - 1))
        if (last[by_id[slot]].id == id) {
            next = by_id[slot] + 1;
            return &last[by_id[slot]];
        }
    return nullptr;
}

static const t_seen* seen_before(core::t_surface::t_group& group) { // in the last frame, null when it wasn't there
    if (group.seen < 0) { // the first one in it
        group.seen = (int)groups.size();
        groups.push_back({ group.id, group.view });
    }
    const auto same = [&](const t_seen& seen) { return seen.id == group.id; };
    const auto before = group.seen < (int)last_groups.size() && same(last_groups[group.seen]) ? last_groups.begin() + group.seen : std::find_if(last_groups.begin(), last_groups.end(), same);
    return before != last_groups.end() ? &*before : nullptr;
}

// on their way they're drawn over each other, the mouse is on the one that's on top. that's how they were seen in the last frame
static bool is_covered(core::t_surface::t_group& group, t_id id) {
    const t_seen* const before = seen_before(group);
    t_seen& seen = groups[group.seen];
    if (!seen.looked && before && before->glides)
        for (const t_known& one : last)
            if (one.group == group.id && t_rect(one.at + one.by(), one.at + one.by() + one.size).contains(input::mouse_pos()))
                seen.on_top = one.id;
    seen.looked = true;
    return seen.on_top != 0 && seen.on_top != id;
}

static void step(t_known& one) {
    const float dt = smaller(animations::delta_time, 0.05f), pull = style::themes::active.glide.speed + animations::base_speed;
    const float rest = expf(-pull * dt);
    const t_vec2 by = one.speed + one.left * pull;
    one.left = (one.left + by * dt) * rest;
    one.speed = (one.speed - by * (pull * dt)) * rest;
    if (fabsf(one.left.x) < 0.5f && fabsf(one.left.y) < 0.5f && fabsf(one.speed.x) < pull && fabsf(one.speed.y) < pull) // it wouldn't move by a pixel anymore
        one.left = one.speed = t_vec2();
}

// in this frame, it's drawn left + past from its place. x and y are that in the group, at is that in the ui
static t_known now(t_id id, core::t_surface* s, float x, double y, t_vec2 at) {
    t_known one;
    t_known* const before = find(id);
    const bool known = before && !before->found && before->scale == style::scale;
    const t_seen* const seen = seen_before(s->group);
    const bool in_view = seen && seen->view.contains(t_vec2(x, (float)(y + s->cut)) + t_vec2(1.f, 1.f)); // its place was
    if (known)
        one = *before;
    if (before)
        before->found = true;

    const auto rests = [&one] { one.left = one.speed = one.past = t_vec2(); };
    if (accessibility::less_motion || animations::at_once > 0 || style::themes::active.glide.speed <= 0.f) {
        rests();
        one.shows = 1.f;
    }
    else {
        bool moved = !known;
        t_vec2 from; // where it's drawn, from its place
        if (known) {
            const bool same_group = one.group == s->group.id;
            const t_vec2 cut(0.f, same_group ? (float)(one.cut - s->cut) : 0.f); // known a frame later than it should have been
            t_vec2 by = same_group ? t_vec2(one.x - x, (float)(one.y - y)) : one.at - at;
            const t_vec2 all = by + cut;
            moved = fabsf(all.x) >= 0.5f || fabsf(all.y) >= 0.5f;
            if (moved) { // a little in each frame is something else that moves it, by its size or because that opens. it would only lag behind
                const bool little = fabsf(all.x) < one.size.x * 0.5f && fabsf(all.y) < one.size.y * 0.5f;
                if (little && ui::time - one.moved < 0.1)
                    by = t_vec2();
                else
                    one.left += cut;
                one.moved = ui::time;
            }
            step(one);
            from = one.left + one.past + by;
            one.shows = animations::functions::calc_smooth(one.shows, 1.f, style::themes::active.glide.fade);
        }
        else if (in_view && !before) // it's new among others, and wasn't scrolled there
            one.shows = 0.f;
        if (let_go.id == id && let_go.frame == frame - 1 && (moved || !let_go.only_moved)) {
            from = let_go.pos - at;
            one.speed = t_vec2();
            one.shows = 1.f;
            moved = true;
        }

        const auto shows = [&](t_vec2 pos) { return t_rect(pos, pos + larger(one.size, t_vec2(1.f, 1.f))).overlaps(s->clip); };
        const auto at_edge = [&](t_vec2 pos) { return clamp(pos, s->clip.min - one.size, s->clip.max); };
        const bool goes_in = shows(at);
        if (!goes_in && !shows(at + from)) // nobody sees it
            rests();
        else {
            if (goes_in && moved) // from far away it comes from there
                from = at_edge(at + from) - at;
            one.past = goes_in ? t_vec2() : at_edge(at) - at;
            one.left = from - one.past;
        }
        if (one.left.x != 0.f || one.left.y != 0.f || one.speed.x != 0.f || one.speed.y != 0.f || one.shows < 1.f) {
            const style::scoped who(core::costs::because, "gliding to another place");
            ui::animate();
        }
    }
    one.id = id;
    one.group = s->group.id;
    one.x = x, one.y = y, one.at = at, one.cut = s->cut;
    one.scale = s->group.unsure ? 0.f : style::scale;
    one.found = false;
    return one;
}

void layout::t_glide::move(t_vec2 by) {
    surface->glide += by;
    surface->cursor += by;
    surface->cursor_line_end += by;
    surface->work.move(by);
    surface->cell.move(by);
}

static t_rect view_of(const core::t_surface* s, t_vec2 from) { return t_rect(s->clip.min - from, s->clip.max - from); }

layout::t_glide::t_glide(t_id id) {
    if (core::measuring())
        return;
    core::there_once(id);
    surface = core::surface();
    const float x = surface->cursor.x - surface->glide.x - surface->pos.x;
    const double top = core::content_top(surface), y = (double)(surface->cursor.y - surface->glide.y) - top;
    if (surface->group.id == 0) // right in the surface
        surface->group = { .id = surface->id, .view = view_of(surface, t_vec2(surface->pos.x, (float)(top - surface->cut))) };
    if (!core::trial) {
        next_frame();
        const t_known one = now(id, surface, x - surface->group.x, y - surface->group.y, surface->cursor);
        by = one.by();
        shows = one.shows;
        which = (int)all.size();
        all.push_back(one);
        groups[surface->group.seen].glides |= by.x != 0.f || by.y != 0.f;
    }
    covered = surface->covered;
    if (!core::trial)
        surface->covered |= is_covered(surface->group, id);
    group = surface->group;
    cut = surface->cut;
    content_max = surface->cursor_max;
    vertices = surface->drawlist.vertices.size();
    areas = (int)surface->children.size();
    move(by);
    begins = surface->cursor_max = surface->cursor;
    surface->group = { .id = id, .x = x, .y = y, .view = view_of(surface, begins), .glides = true };
    surface->cut = 0.0; // it has made up for that
}

layout::t_glide::~t_glide() {
    if (!surface)
        return;
    if (which >= 0)
        all[which].size = larger(surface->cursor_max - begins, t_vec2(0.f, 0.f));
    if (shows < 1.f)
        render::fade(surface, vertices, areas, shows);
    move(t_vec2() - by);
    surface->cursor_max = larger(content_max, surface->cursor_max - by);
    surface->group = group;
    surface->cut = cut;
    surface->covered = covered;
}

static void fill_one(t_id id, const layout::t_cell& fill) {
    const layout::t_glide glide(id);
    core::surface()->id_stack.push_back(id);
    fill();
    core::pop_id();
}

void celosia::layout::glide_cell(const char* label, const t_cell& fill, const t_glide_options& options) { fill_one(core::lasting_id(label, options.anywhere), fill); }
void celosia::layout::glide_cell(int number, const t_cell& fill, const t_glide_options& options) { fill_one(core::lasting_id(number, options.anywhere), fill); }

static const ui::t_kept kept(all, last, groups, last_groups, by_id, indexed, frame, next, let_go);
