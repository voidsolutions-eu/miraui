#include "../ui.h"
#include "../four.h"

// far from zero, like at the end of a long list, a step can be less than what a float can tell apart. it has to arrive anyway,
// a window with something that never does would never rest
static float step_by(float current_value, float by, float goal_value) {
    const float next = current_value + by;
    return next == current_value && by != 0.f ? nextafterf(current_value, goal_value) : next;
}

static constexpr float close_enough = 0.001f; // a thousandth is below a pixel and below a step of an 8 bit color

float celosia::animations::functions::calc_linear(float current_value, const float goal_value, float speed) {
    speed += animations::base_speed;

    if (speed < 0)
        speed = 0;

    if (current_value == goal_value || accessibility::less_motion || at_once > 0) return goal_value;
    ui::animate();

    if (current_value > goal_value) {
        current_value = step_by(current_value, -speed * delta_time, goal_value);
        if (current_value <= goal_value)
            return goal_value;
    }
    else if (current_value < goal_value)
    {
        current_value = step_by(current_value, speed * delta_time, goal_value);
        if (current_value >= goal_value)
            return goal_value;
    }

    return current_value;
}

float celosia::animations::functions::calc_smooth(float current_value, const float goal_value, float speed) {
    speed += base_speed;

    if (speed < 0)
        speed = 0;

    if (fabsf(goal_value - current_value) < close_enough || accessibility::less_motion || at_once > 0) // close enough to stop, from further away it would show as a jump
        return goal_value;
    ui::animate();

    // the same share of the way each second, whatever the frame rate
    return step_by(current_value, (goal_value - current_value) * (1.f - expf(-speed * delta_time)), goal_value);
}

void celosia::animations::new_frame() {
    // the frame time measured on the cpu jitters a few ms around the display's refresh interval (13 to 21 ms at 60 Hz),
    // while the frames are shown evenly. stepping by it moves animations unevenly from frame to frame, an average steps evenly.
    // a frame that is much longer or shorter (a hitch, or the frame rate changing) is taken as it is so animations don't lag behind
    const float dt = ui::delta_time;
    if (delta_time <= 0.f || dt > delta_time * 1.5f || dt < delta_time / 1.5f)
        delta_time = dt;
    else
        delta_time += (dt - delta_time) * 0.1f;
    at_once = larger(at_once - 1, 0);
}

t_id celosia::animations::key(std::string_view name, t_id seed) {
    return hash_bytes(name.data(), name.size(), seed);
}

float celosia::animations::get(t_id id) {
    const t_value* const there = values.find(id);
    return there ? there->value.x : 0.f;
}

void celosia::animations::snap(t_id id, float value) {
    values.add(id).first = { t_vec4(value, 0.f, 0.f, 0.f), ui::time };
}

static t_vec4& use(t_id id, const t_vec4& goal) { // id's value, marked as used this frame. a new one starts at goal, so items don't fade in when they appear
    celosia::animations::t_value* one = celosia::animations::values.find(id);
    if (!one) {
        one = &celosia::animations::values.add(id).first;
        one->value = goal;
    }
    one->last_used = celosia::ui::time;
    return one->value;
}

static float step(float current_value, const float goal_value, float speed, celosia::animations::e_method method) {
    if (method == celosia::animations::e_method::linear)
        return celosia::animations::functions::calc_linear(current_value, goal_value, speed);
    return celosia::animations::functions::calc_smooth(current_value, goal_value, speed);
}

float celosia::animations::set(t_id id, const float goal_value, float speed, e_method method) {
    t_vec4& v = use(id, t_vec4(goal_value, 0.f, 0.f, 0.f));
    v.x = step(v.x, goal_value, speed, method);
    return v.x;
}

t_vec2 celosia::animations::set(t_id id, const t_vec2 goal_value, float speed, e_method method) {
    t_vec4& v = use(id, t_vec4(goal_value.x, goal_value.y, 0.f, 0.f));
    v.x = step(v.x, goal_value.x, speed, method);
    v.y = step(v.y, goal_value.y, speed, method);
    return t_vec2(v.x, v.y);
}

t_vec4 celosia::animations::set(t_id id, const t_vec4 goal_value, float speed, e_method method) {
    t_vec4& v = use(id, goal_value);
    if (method == e_method::smooth && closer_than(close_enough, v, goal_value)) { // nearly all of them are where they go
        v = goal_value;
        return goal_value; // not v, the processor would wait for what has just been written there
    }
    v.x = step(v.x, goal_value.x, speed, method);
    v.y = step(v.y, goal_value.y, speed, method);
    v.z = step(v.z, goal_value.z, speed, method);
    v.w = step(v.w, goal_value.w, speed, method);
    return v;
}
