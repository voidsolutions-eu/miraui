#include "ui_web.h"
#include "page.h"
#include <unordered_set>

// webgl side of effects::t_memory: two textures with four 16 bit floats for each pixel. a step that's asked if it changed anything begins
// with what was there, and then it's known whether any pixel was drawn

using namespace mira_web;

namespace {
    struct t_pictures {
        t_picture both[2];
        void* natives[2] = {}; // the renderer's handles of them
        int newest = 0;
        GLuint drawn = 0;      // the question, once it was asked
        int changed = 1;       // its answer without a page, nobody waits for it there
        void destroy();
    };
}
static std::unordered_set<t_pictures*>& all = *new std::unordered_set<t_pictures*>; // the last windows are closed after the device, they ask in here

void t_pictures::destroy() {
    for (t_picture& picture : both)
        picture.destroy();
    glDeleteQueries(1, &drawn);
    drawn = 0;
}

static void forget(void* pictures) {
    t_pictures* const p = (t_pictures*)pictures;
    if (all.erase(p) == 0) // it went along with the device
        return;
    p->destroy();
    delete p;
}

static void destroy() {
    for (t_pictures* const p : all) {
        p->destroy();
        delete p;
    }
    all.clear();
}

static bool fit(t_pictures& p, int which, int width, int height) {
    t_picture& picture = p.both[which];
    if (picture.target && picture.width == width && picture.height == height)
        return true;
    if (!picture.create(GL_RGBA16F, width, height))
        return false;
    p.natives[which] = textures::native(picture.texture);
    return true;
}

bool mira::platform::fit_memory(effects::t_memory& memory, int width, int height) {
    if (!miraui_draws_into_floats())
        return false;
    if (!memory.pictures) {
        t_pictures* const made = new t_pictures;
        all.insert(made);
        memory.pictures = { made, forget };
    }
    t_pictures& p = *(t_pictures*)memory.pictures.get();
    if (!p.both[p.newest].target) { // the first step finds nothing there
        if (!fit(p, p.newest, width, height))
            return false;
        renderer::draw_into(p.both[p.newest]);
        glDisable(GL_SCISSOR_TEST);
        const GLfloat nothing[4] = {};
        glClearBufferfv(GL_COLOR, 0, nothing);
    }
    memory.newest = p.natives[p.newest];
    return fit(p, 1 - p.newest, width, height);
}

int mira::platform::memory_changes(effects::t_memory& memory) {
    const t_pictures* const p = (const t_pictures*)memory.pictures.get();
    if (!p || !p->drawn)
        return 1;
    if (!on_screen())
        return p->changed;
    GLuint there = GL_FALSE, any = GL_TRUE;
    glGetQueryObjectuiv(p->drawn, GL_QUERY_RESULT_AVAILABLE, &there);
    if (!there)
        return -1;
    glGetQueryObjectuiv(p->drawn, GL_QUERY_RESULT, &any);
    return any != GL_FALSE;
}

static std::vector<float> read(const t_picture& picture) {
    std::vector<float> out((size_t)picture.width * picture.height * 4);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, picture.target);
    glReadPixels(0, 0, picture.width, picture.height, GL_RGBA, GL_FLOAT, out.data());
    return out;
}

static void draw(const mira::effects::t_step& step) {
    using namespace mira::effects;
    t_pictures& p = *(t_pictures*)step.memory->pictures.get();
    const t_picture& newest = p.both[p.newest], & next = p.both[1 - p.newest];
    renderer::draw_into(next);
    if (step.asks) { // it only draws what's different
        if (!p.drawn)
            glGenQueries(1, &p.drawn);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, newest.target);
        glDisable(GL_SCISSOR_TEST);
        glBlitFramebuffer(0, 0, next.width, next.height, 0, 0, next.width, next.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glEnable(GL_SCISSOR_TEST);
        glBeginQuery(GL_ANY_SAMPLES_PASSED, p.drawn);
    }
    for (int i = 0; i < max_textures; i++)
        if (const t_texture texture = commands[step.command].textures[i])
            renderer::use_texture(1 + i, textures::name(*(const void* const*)texture));
    glScissor(0, 0, step.width, step.height);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    if (step.asks)
        glEndQuery(GL_ANY_SAMPLES_PASSED);
    if (step.asks && !mira::platform::on_screen()) // a browser only answers once the program goes back to it, and a test doesn't
        p.changed = read(newest) != read(next);
    p.newest = 1 - p.newest;
    step.memory->newest = p.natives[p.newest];
}

void mira::platform::start_memories() {
    static constexpr effect_renderer::t_memories functions = { ::draw, ::destroy };
    effect_renderer::memories = &functions;
}
