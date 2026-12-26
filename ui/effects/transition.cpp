#include "../ui.h"

// ui::transition(). the window as it was is kept, what's built from then on is the new look. the shader is drawn over all of it,
// at the end of every frame, until its progress is there

using namespace celosia;

static effects::t_fill shader;
static t_rect area;            // in the window, empty for all of it
static t_vec2 size;            // the window's when it began, the old picture only fits that
static float progress = 0.f;
static float seconds = 0.f;
static bool shown = false;     // a frame had it already
static int begun = 0;          // so many so far, a shader with a memory begins with an empty one each time

static const effects::t_parameter* find_progress(const effects::t_shader& shader) {
    for (const effects::t_parameter& parameter : shader.parameters)
        if (parameter.type == effects::parameter_float && std::string_view(parameter.name) == "progress")
            return &parameter;
    return nullptr;
}

static bool draw() { // false once it's over
    if (progress >= 1.f || accessibility::less_motion || ui::display_size.x != size.x || ui::display_size.y != size.y)
        return false;
    effects::t_fill now = effects::up_to_date(shader); // its file may have changed since the last frame
    const effects::t_parameter* const at = find_progress(*now.shader);
    if (!at)
        return false;
    memcpy(now.look + at->at, &progress, sizeof(progress));
    if (area.width() <= 0.f || area.height() <= 0.f) // what a shader adds stays in the window's corners
        return effects::draw(core::drawlist(), t_vec2(0.f, 0.f), size, now, { .rounding = style::window::rounding() });
    const t_rect where = core::from_window(area);
    return effects::draw(core::drawlist(), where.min, where.max, now);
}

static void go_on() {
    if (std::exchange(shown, true)) // the first frame has all of the old picture, whatever it takes to build
        progress += smaller(animations::delta_time, 0.05f) / seconds; // one that takes long doesn't skip much of it
    core::push_id(begun);
    const bool goes_on = draw();
    core::pop_id();
    if (goes_on) {
        const style::scoped who(core::costs::because, "a transition");
        ui::animate();
        return;
    }
    core::last_of_all = nullptr;
    shader = {};
    platform::free_kept_frame();
}

void celosia::ui::transition(const effects::t_fill& with, float takes, const t_rect& where) {
    if (core::trial || !with || takes <= 0.f || accessibility::less_motion)
        return;
    if (!find_progress(*with.shader)) {
        debug::log("the shader \"" + std::string(with.shader->name) + "\" has no parameter(float, progress, 0.0), ui::transition() needs it");
        return;
    }
    if (!platform::keep_frame()) // there's nothing to begin with
        return;
    ::shader = with;
    ::size = display_size;
    ::area = core::in_window(where);
    ::seconds = takes;
    ::progress = 0.f;
    ::shown = false;
    ::begun++;
    core::last_of_all = go_on;
    animations::at_once = 2; // the rest of this frame, if there's one, and all of the next
    animate();
}

static const ui::t_kept kept(core::last_of_all, shader, area, size, progress, seconds, shown, begun);
