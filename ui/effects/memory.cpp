#include "memory.h"
#include <algorithm>

using namespace celosia;
using namespace celosia::effects;

// of the ui being worked with
static std::unordered_map<t_id, t_memory> list;
static int frame = 1; // one that wasn't drawn yet has 0. an app's first shader with a memory may come up in the middle of a frame

static constexpr int most_steps = 4;     // in a frame. one that took longer isn't made up for
static constexpr int quiet_steps = 15;   // that were given the same, it can have come to rest
static constexpr double kept_for = 10.0; // seconds after it was drawn the last time
static constexpr float most_pixels = 4096.f; // of a picture on each side, every device can do that

static bool on_window(t_vec2 mouse) { return mouse.x > -9.5f; } // see t_inputs

static void new_frame() {
    std::erase_if(list, [](const auto& entry) { return entry.second.frame != frame && ui::time - entry.second.used > kept_for; });
    frame++;
    effects::steps.clear();
}

static t_id place_of(t_vec2 min, t_vec2 max) { // the widget's that's drawn with it, or it's told apart by what's around it
    const core::t_last& widget = core::last;
    const bool its = widget.id && widget.surface == core::surface() && widget.rect.contains((min + max) * 0.5f);
    return its ? widget.id : core::lasting_id("##memory");
}

static t_memory* find(const t_shader& shader, t_vec2 min, t_vec2 max) {
    static t_memory none;
    if (core::measuring()) // it's drawn after that
        return &none;
    t_id id = hash_of(shader.index, place_of(min, max));
    while (!id || list[id].frame == frame) // once more in the same place
        id = hash_of(1, id);
    t_memory& m = list[id];
    if (m.device != platform::devices_restored || m.version != shader.reloaded) { // what it had is gone, or was meant for something else
        m = {};
        m.device = platform::devices_restored;
        m.version = shader.reloaded;
    }
    m.id = id;
    m.frame = frame;
    m.used = ui::time;
    return &m;
}

static bool again(t_command& command) {
    const auto it = list.find(command.memory);
    if (it == list.end() || it->second.device != platform::devices_restored || it->second.version != command.shader->reloaded)
        return false;
    it->second.frame = frame;
    it->second.used = ui::time;
    command.textures[memory_slot(*command.shader)] = &it->second;
    return true;
}

static void wake(t_memory& m) { // something is another one than for the last step
    if (std::exchange(m.still, false))
        m.time = effects::time - m.length; // it goes on from here
    m.quiet = 0;
    m.asks_at = quiet_steps;
    m.outdated = m.asked;
}

static t_inputs inputs_of(const t_command& command) {
    t_inputs in;
    memcpy((void*)&in, &constants[command.first], sizeof(in));
    return in;
}

static bool given_the_same(t_memory& m, const t_command& command, const t_inputs& in) {
    static std::vector<float> now;
    t_inputs own = in; // but for what makes no difference to a step
    own.rect = t_vec4();
    own.mouse = t_vec2();
    own.time = own.alpha = 0.f;
    struct t_seen { t_texture texture; uint64_t version; } seen[max_textures];
    for (int i = 0; i < max_textures; i++)
        seen[i] = { command.textures[i], platform::texture_version(command.textures[i]) };
    now.assign(constants.begin() + command.first, constants.begin() + command.first + command.floats);
    memcpy(now.data(), &own, sizeof(own));
    now.resize(command.floats + sizeof(seen) / (sizeof(float)));
    memcpy(&now[command.floats], seen, sizeof(seen));
    if (now.size() == m.given.size() && !memcmp(now.data(), m.given.data(), now.size() * sizeof(float)))
        return true;
    std::swap(m.given, now);
    return false;
}

static void go_on(const t_memory& m, const t_shader& shader) { // the window does, until the next one's due
    if (!goes_by() || m.still)
        return;
    if (m.length <= platform::frame_time() * 1.5 * time_speed)
        effects::go_on(shader);
    else
        effects::go_on(shader, larger(m.time + (m.due + 0.01) * m.length - effects::time, 0.0));
}

static void ask(t_memory& m, t_command& command, const t_fill& fill, t_inputs& in) {
    if (core::trial || core::measuring())
        return;
    m.length = fill.fps > 0.f ? 1.0 / fill.fps : 0.0;
    m.outside = ceilf(larger(to_pixels(fill.outside * style::scale), 0.f));
    m.grid = larger(to_pixels(fill.grid * style::scale), 1.f);
    const bool changed = !given_the_same(m, command, in), follows = (fill.shader->uses & uses_mouse) && in.mouse != m.mouse;
    if (m.asked)
        if (const int changes = platform::memory_changes(m); changes >= 0) {
            m.still = !changes && !m.outdated;
            m.asked = m.outdated = false;
        }
    if (changed || follows)
        wake(m);

    const bool hidden = m.due > 0; // it didn't get to take those
    int steps = 0;
    if (m.fresh) {
        steps = 1;
        m.time = effects::time - m.length;
    }
    else if (!goes_by())
        steps = changed ? 1 : 0;
    else if (!m.still) {
        const double behind = m.length > 0.0 ? (effects::time - m.time) / m.length : 1.0;
        if (behind >= most_steps + 1)
            m.time = effects::time - most_steps * m.length;
        steps = behind < 0.01 ? 0 : clamp((int)behind, 1, most_steps); // it can be ahead by a part of one, so that a frame that's a little early or late has one like the others
    }
    m.due = command.steps = larger(steps, hidden ? 1 : 0);

    // what's drawn is as of the newest step
    if (fill.shader->uses & uses_time)
        in.time = shader_time(m.due == 0 ? m.time : m.length > 0.0 ? m.time + m.due * m.length : effects::time);
    if (m.due == 0)
        in.mouse = m.mouse;
    if (!hidden)
        go_on(m, *fill.shader);
}

// from uv to where that is in the newest picture. it's from when the shape had another size sometimes: what was there stays where it is
static t_step_inputs placed(const t_memory& m, const t_inputs& in, int width, int height) {
    const t_vec2 size = larger(in.size, t_vec2(1.f, 1.f)), outside(m.outside, m.outside), margin(m.margin, m.margin);
    const t_vec2 units = size / in.scale, before = m.area - margin * 2.f;
    t_step_inputs out = {};
    out.first = t_vec2(0.f, 0.f) - outside / size;
    out.texel = (size + outside * 2.f) / size / t_vec2((float)width, (float)height);
    out.fit = units / m.area;
    out.shift = margin / m.area;
    if (in.right_to_left > 0.5f) // that begins at the right
        out.shift.x += (before.x - units.x) / m.area.x;
    return out;
}

static void take(t_memory& m, int index, int count) { // that many steps
    const t_command command = commands[index]; // there will be more constants, so they move
    t_inputs in = inputs_of(command);
    const t_vec2 all_of_it = larger(in.size, t_vec2(1.f, 1.f)) + t_vec2(m.outside, m.outside) * 2.f; // in pixels
    const int width = (int)clamp(ceilf(all_of_it.x / m.grid - 0.01f), 1.f, most_pixels), height = (int)clamp(ceilf(all_of_it.y / m.grid - 0.01f), 1.f, most_pixels);
    const bool same_size = !m.fresh && m.width == width && m.height == height;
    if (!same_size) // the other picture still has the old size, it's its turn in the next frame
        count = 1;
    if (!platform::fit_memory(m, width, height))
        return;
    if (m.fresh) {
        m.area = all_of_it / in.scale;
        m.margin = m.outside / in.scale;
    }

    t_vec2 from = in.mouse;
    if (!m.fresh && on_window(m.mouse) && on_window(in.mouse)) {
        const t_vec2 size = larger(in.size, t_vec2(1.f, 1.f)) / in.scale, before = m.area - t_vec2(m.margin, m.margin) * 2.f;
        from = (m.mouse * before + t_vec2(in.right_to_left > 0.5f ? size.x - before.x : 0.f, 0.f)) / size;
    }
    const t_vec2 to = in.mouse;
    for (int i = 0; i < count; i++) {
        t_step_inputs own = placed(m, in, width, height);
        const bool asks = i == count - 1 && same_size && !m.asked && m.quiet >= m.asks_at && !(command.shader->uses & uses_time);
        own.remembers = asks ? 2.f : 1.f;
        own.mouse_was = m.mouse_was = lerp(from, to, (float)i / (float)count);
        in.mouse = m.mouse = lerp(from, to, (float)(i + 1) / (float)count);
        m.time = m.length > 0.0 ? smaller(m.time + m.length, effects::time + m.length) : effects::time;
        if (command.shader->uses & uses_time)
            in.time = shader_time(m.time);

        const size_t first = constants.size();
        constants.resize(first + command.floats);
        memcpy(&constants[first], &constants[command.first], command.floats * sizeof(float));
        memcpy(&constants[first], &in, sizeof(in));
        memcpy(&constants[first + command.floats - sizeof(own) / sizeof(float)], &own, sizeof(own));
        effects::steps.push_back({ &m, index, (int)first, width, height, asks });

        m.area = all_of_it / in.scale;
        m.margin = m.outside / in.scale;
        m.quiet++;
        if (asks) {
            m.asked = true;
            m.asks_at = m.quiet + quiet_steps;
        }
    }
    m.width = width;
    m.height = height;
    m.fresh = false;
    m.due = 0;
}

static void plan(std::vector<e_shows>& shows) {
    effects::steps.clear();
    for (int i = 0; i < (int)commands.size(); i++) {
        const auto it = commands[i].memory && shows[i] ? list.find(commands[i].memory) : list.end();
        if (it == list.end())
            continue;
        t_memory& m = it->second;
        int count = commands[i].steps > 0 ? m.due : 0; // the same one can be drawn twice, it has taken them then
        const bool rests = m.still || !goes_by();
        if (shows[i] == shows_new || (shows[i] == shows_maybe_new && rests)) {
            if (rests)
                count = larger(count, 1);
            wake(m);
        }
        if (count > 0) {
            take(m, i, count);
            go_on(m, *commands[i].shader); // it may have been hidden up to now
        }
        if (m.fresh) { // there's no room for it
            shows[i] = shows_not;
            continue;
        }
        t_inputs in = inputs_of(commands[i]);
        t_step_inputs own = placed(m, in, m.width, m.height);
        own.mouse_was = m.mouse_was;
        in.mouse = m.mouse;
        if (commands[i].shader->uses & uses_time)
            in.time = shader_time(m.time);
        float* const to = &constants[commands[i].first];
        memcpy(to, &in, sizeof(in));
        memcpy(to + commands[i].floats - sizeof(own) / sizeof(float), &own, sizeof(own));
    }
}

int celosia::effects::memory_slot(const t_shader& shader) { return (shader.uses & uses_backdrop ? 1 : 0) + (shader.uses & uses_before ? 1 : 0); }

void celosia::effects::remember() {
    static constexpr t_memories functions = { ::new_frame, ::find, ::ask, ::again, ::plan };
    if (!std::exchange(memories, &functions))
        platform::start_memories();
}

static const ui::t_kept kept(list, frame);
