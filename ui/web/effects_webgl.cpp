#include "ui_web.h"
#include "page.h"
#include "shaders/clear_glsl.h"
#include "shaders/halve_glsl.h"
#include "shaders/soften_glsl.h"
#include <algorithm>

using namespace mira_web;

// webgl side of mira::effects: every effect is a program with its pixel shader that the draw list callback switches to, everything else
// stays as the renderer set it (except for those reading the backdrop, which don't blend). the constants of all of a frame's effects go into
// one buffer before it's drawn, each effect binds the part that has its own

static std::vector<t_program> programs; // by t_shader::index, made while the app starts
static std::vector<t_program> step_programs; // the same over all of a picture, for those with a memory. only these are made
static t_program halve, soften, nothing;
static GLuint constant_buffer = 0, batch_buffer = 0;
static GLint alignment = 256;                 // of an effect's constants in the buffer
static std::vector<float> uploaded;           // this frame's
static std::vector<GLintptr> offsets;         // where each effect's are in it, then each step's

// of the window that's being worked with
static t_picture backdrop;           // copy of the frame the blur reads from, its smaller levels are blurred. see core::drawing::passes()
static t_picture half;               // what the blur draws into, a texture can't be read and drawn into at once. it goes into a level then
static void* backdrop_native = nullptr;
static bool backdrop_wanted = false; // by an effect, an app without glass doesn't pay for it
static t_picture before;             // see platform::keep_frame()
static void* before_native = nullptr;

static void destroy_backdrop() {
    backdrop.destroy();
    half.destroy();
    backdrop_native = nullptr;
    mira::core::changes::lost.clear(); // everything that was in it
}

void mira_web::effect_renderer::destroy_window() {
    destroy_backdrop();
    mira::platform::free_kept_frame();
}

bool mira_web::effect_renderer::create() {
    const std::vector<const mira::effects::t_shader*>& all = mira::effects::all();
    programs.resize(all.size());
    step_programs.resize(all.size());
    for (size_t i = 0; i < all.size(); i++) {
        programs[i].start(renderer::place, all[i]->code, all[i]->size);
        if (all[i]->uses & mira::effects::uses_memory)
            step_programs[i].start(renderer::cover, all[i]->code, all[i]->size);
    }
    halve.start(renderer::cover, halve_glsl, sizeof(halve_glsl));
    soften.start(renderer::cover, soften_glsl, sizeof(soften_glsl));
    nothing.start(renderer::cover, clear_glsl, sizeof(clear_glsl));

    glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &alignment);
    glGenBuffers(1, &constant_buffer);
    glGenBuffers(1, &batch_buffer);
    glBindBuffer(GL_UNIFORM_BUFFER, batch_buffer);
    glBufferData(GL_UNIFORM_BUFFER, mira::effects::max_batched * sizeof(mira::effects::t_batched), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, renderer::batch_block, batch_buffer);
    return nothing.use();
}

void mira_web::effect_renderer::destroy() {
    for (std::vector<t_program>* const all : { &programs, &step_programs }) {
        for (t_program& program : *all)
            program.destroy();
        all->clear();
    }
    for (t_program* const program : { &halve, &soften, &nothing })
        program->destroy();
    glDeleteBuffers(1, &constant_buffer);
    glDeleteBuffers(1, &batch_buffer);
    constant_buffer = batch_buffer = 0;
    if (memories)
        memories->destroy();
}

void mira_web::effect_renderer::update_backdrop() { // without it the blur draws a plain panel, see backdrop_texture()
    const t_picture& canvas = webgl::canvas;
    if (!canvas.target || !backdrop_wanted || (backdrop.target && backdrop.width == canvas.width && backdrop.height == canvas.height))
        return;
    destroy_backdrop();
    const int levels = mira::effects::backdrop_levels(canvas.width, canvas.height);
    if (!backdrop.create(GL_RGBA8, canvas.width, canvas.height, levels) || (levels > 1 && !half.create(GL_RGBA8, larger(canvas.width / 2, 1), larger(canvas.height / 2, 1))))
        return destroy_backdrop();
    backdrop_native = textures::native(backdrop.texture);
}

void mira_web::effect_renderer::upload_constants() {
    using namespace mira::effects;
    if (!batch.empty()) {
        glBindBuffer(GL_UNIFORM_BUFFER, batch_buffer);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, (GLsizeiptr)(batch.size() * sizeof(batch[0])), batch.data());
    }
    if (commands.empty())
        return;
    const size_t part = larger((size_t)alignment, (size_t)16) / sizeof(float);
    uploaded.clear();
    offsets.clear();
    const auto add = [part](int first, int floats) {
        const size_t at = uploaded.size();
        offsets.push_back((GLintptr)(at * sizeof(float)));
        uploaded.resize(at + (floats + part - 1) / part * part);
        memcpy(&uploaded[at], &constants[first], floats * sizeof(float));
    };
    for (const t_command& command : commands)
        add(command.first, command.floats);
    for (const t_step& step : steps)
        add(step.first, commands[step.command].floats);
    glBindBuffer(GL_UNIFORM_BUFFER, constant_buffer);
    glBufferData(GL_UNIFORM_BUFFER, (GLsizeiptr)(uploaded.size() * sizeof(float)), uploaded.data(), GL_STREAM_DRAW);
}

static void bind_constants(size_t at, int floats) { // of an effect, or of a step behind those
    const GLsizeiptr size = (floats + 3) / 4 * 4 * (GLsizeiptr)sizeof(float); // a block's size is that of whole float4s
    glBindBufferRange(GL_UNIFORM_BUFFER, renderer::effect_block, constant_buffer, offsets[at], size);
}

static void cover_parts(const mira::core::changes::t_region& parts) { // of what's drawn into. cover.hlsl is set
    for (int i = 0; i < parts.count; i++) {
        const t_rect& part = parts.rects[i];
        glScissor((GLint)part.min.x, (GLint)part.min.y, (GLsizei)part.width(), (GLsizei)part.height());
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
}

void mira_web::effect_renderer::clear(const mira::core::changes::t_region& parts) {
    renderer::draw_into(webgl::canvas);
    renderer::cover_begins();
    if (nothing.use())
        cover_parts(parts);
}

static void copy(const t_picture& from, int level, const mira::core::changes::t_region& parts) { // what's in there, into that level of the backdrop
    glBindFramebuffer(GL_READ_FRAMEBUFFER, from.target);
    renderer::use_texture(0, backdrop.texture);
    for (int i = 0; i < parts.count; i++) {
        const t_rect& part = parts.rects[i];
        const GLint x = (GLint)part.min.x, y = (GLint)part.min.y;
        glCopyTexSubImage2D(GL_TEXTURE_2D, level, x, y, x, y, (GLsizei)part.width(), (GLsizei)part.height());
    }
}

static void read_level(int from, int to) { // the one that's 0 for a shader, and the last one it can have
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, from);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, to);
}

static void blur_backdrop(const mira::core::drawing::t_copy& copied) { // after it, into the smaller levels
    mira::core::drawing::t_pass passes[4];
    const int count = half.target ? mira::core::drawing::passes(copied, backdrop.width, backdrop.height, passes) : 0;
    if (count == 0)
        return;
    renderer::cover_begins();
    bind_constants(copied.soften, mira::effects::commands[copied.soften].floats);
    for (int i = 0; i < count; i++) {
        const mira::core::drawing::t_pass& pass = passes[i];
        renderer::use_texture(0, backdrop.texture);
        read_level(pass.level - 1, pass.level - 1);
        renderer::draw_into(half);
        glViewport(0, 0, larger(backdrop.width >> pass.level, 1), larger(backdrop.height >> pass.level, 1));
        if ((pass.soften ? soften : halve).use())
            cover_parts(pass.parts);
        copy(half, pass.level, pass.parts);
    }
    read_level(0, 1000);
    renderer::vertices_begin();
}

void mira_web::effect_renderer::draw_steps(int command) {
    using namespace mira::effects;
    renderer::cover_begins();
    for (size_t i = 0; i < steps.size(); i++) {
        const t_command& effect = commands[steps[i].command];
        if ((command < 0 ? (effect.shader->uses & uses_backdrop) != 0 : steps[i].command != command) || !step_programs[effect.shader->index].use())
            continue;
        bind_constants(commands.size() + i, effect.floats);
        memories->draw(steps[i]);
    }
}

static void bind(const mira::effects::t_command& effect, int index) {
    if (effect.shader->uses & mira::effects::uses_backdrop) {
        if (effect.copy >= 0) {
            const mira::core::drawing::t_copy& copied = mira::core::drawing::copies[effect.copy];
            copy(webgl::canvas, 0, copied.parts); // what's been drawn so far, for the blur to read
            mira::platform::frame_stats.copied_pixels += (int)copied.parts.pixels();
            blur_backdrop(copied);
        }
        if (effect.memory && std::any_of(mira::effects::steps.begin(), mira::effects::steps.end(), [index](const mira::effects::t_step& step) { return step.command == index; })) {
            mira_web::effect_renderer::draw_steps(index);
            renderer::vertices_begin();
        }
        glEnable(GL_SCISSOR_TEST);
        renderer::blend(false); // the blur works out the final pixel itself, see blur.hlsl
    }
    for (int i = 0; i < mira::effects::max_textures; i++)
        if (effect.textures[i])
            renderer::use_texture(1 + i, textures::name(*(const void* const*)effect.textures[i]));
    bind_constants(index, effect.floats);
    if (!programs[effect.shader->index].use())
        glUseProgram(0); // it doesn't show
}

bool mira::platform::replace_shader(const effects::t_shader& shader, const void* code, size_t size, std::string* printed) {
    const size_t index = (size_t)shader.index;
    if (index >= programs.size())
        return false;
    t_program made;
    if (made.start(renderer::place, code, size) && !made.use(printed) && !miraui_context_lost()) { // webgl doesn't take everything that could be compiled
        made.destroy();
        return false;
    }
    programs[index].destroy();
    programs[index] = made;
    step_programs[index].destroy();
    if (shader.uses & effects::uses_memory)
        step_programs[index].start(renderer::cover, code, size);
    return true;
}

void mira::platform::draw_effect(const t_drawlist*, const t_draw* command) {
    const int index = (int)(intptr_t)command->data;
    bind(effects::commands[index], index);
}

t_texture mira::platform::backdrop_texture() {
    if (!backdrop_wanted) {
        backdrop_wanted = true;
        mira_web::effect_renderer::update_backdrop();
    }
    return backdrop_native ? &backdrop_native : nullptr;
}

void mira::platform::free_kept_frame() {
    before.destroy();
    before_native = nullptr;
}

bool mira::platform::keep_frame() {
    const t_picture& canvas = webgl::canvas;
    free_kept_frame();
    if (!canvas.target || webgl::blank || device_lost || !before.create(GL_RGBA8, canvas.width, canvas.height))
        return false;
    before_native = textures::native(before.texture);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, canvas.target); // it has the last frame until the next one is drawn
    renderer::use_texture(0, before.texture);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, canvas.width, canvas.height);
    return true;
}

t_texture mira::platform::kept_frame() { return before_native ? &before_native : nullptr; }

static const mira::ui::t_kept kept(mira::ui::of_window, backdrop, half, backdrop_native, backdrop_wanted, before, before_native);
