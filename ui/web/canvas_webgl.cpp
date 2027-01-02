#include "ui_web.h"
#include "page.h"
#include <GLES2/gl2ext.h>
#include <utility>

using namespace mira_web;

static GLint largest = 2048; // a texture can be

// a frame is only drawn where it's different from the last one, which the canvas still has. a page forgets what it shows with every new
// frame, so that one gets all of the canvas

bool mira_web::webgl::create_device(bool on_page) {
    context = miraui_create_context(on_page);
    if (!context)
        return false;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &largest);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    if (const GLubyte* const name = glGetString(GL_RENDERER))
        mira::platform::gpu_name = (const char*)name;
    return true;
}

void mira_web::webgl::destroy_device() {
    miraui_destroy_context();
    context = nullptr;
}

bool mira_web::textures::fits(int width, int height) { return width > 0 && height > 0 && width <= largest && height <= largest; }

void mira_web::textures::make(GLuint* name, bool levels) {
    glGenTextures(1, name);
    renderer::use_texture(0, *name);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, levels ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

bool mira_web::t_picture::create(GLenum format, int w, int h, int levels) {
    destroy();
    if (!textures::fits(w, h))
        return false;
    textures::make(&texture, levels > 1);
    glTexStorage2D(GL_TEXTURE_2D, levels, format, w, h);
    glGenFramebuffers(1, &target);
    glBindFramebuffer(GL_FRAMEBUFFER, target);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    width = w;
    height = h;
    return true;
}

void mira_web::t_picture::destroy() {
    glDeleteFramebuffers(1, &target);
    glDeleteTextures(1, &texture);
    *this = {};
}

bool mira_web::webgl::create_frames(t_vec2 size) {
    blank = true;
    return canvas.create(GL_RGBA8, (int)larger(size.x, 1.f), (int)larger(size.y, 1.f));
}

static GLuint timers[4]; // a frame's time on the gpu comes in a few frames later, so several are on their way at once
static bool running[4];
static int timer = 0;

void mira_web::webgl::begin_timer() {
    timer = (timer + 1) % count(timers);
    if (!timers[timer] && !miraui_has_timers())
        return;
    if (!timers[timer])
        glGenQueries(1, &timers[timer]);
    if (running[timer]) {
        GLuint there = GL_FALSE, nanoseconds = 0;
        glGetQueryObjectuiv(timers[timer], GL_QUERY_RESULT_AVAILABLE, &there);
        if (there)
            glGetQueryObjectuiv(timers[timer], GL_QUERY_RESULT, &nanoseconds);
        if (there)
            mira::platform::frame_stats.gpu_ms = nanoseconds * 1e-6f;
    }
    glBeginQuery(GL_TIME_ELAPSED_EXT, timers[timer]);
    running[timer] = true;
}

void mira_web::webgl::end_timer() {
    if (running[timer])
        glEndQuery(GL_TIME_ELAPSED_EXT);
}

void mira_web::webgl::destroy_frames() {
    glDeleteQueries(count(timers), timers);
    for (int i = 0; i < count(timers); i++) {
        timers[i] = 0;
        running[i] = false;
    }
    canvas.destroy();
}

void mira_web::webgl::begin_frame() {
    using namespace mira::core;
    changes::t_region changed = changes::to_draw();
    changed.whole |= std::exchange(blank, false);
    drawing::plan(draw_data(), changed);
    effect_renderer::upload_constants();
    if (!mira::effects::steps.empty())
        effect_renderer::draw_steps();

    if (!drawing::region.whole)
        return effect_renderer::clear(drawing::to_clear);
    renderer::draw_into(canvas);
    glDisable(GL_SCISSOR_TEST);
    const GLfloat nothing[4] = {};
    glClearBufferfv(GL_COLOR, 0, nothing);
}

static int image_width = 0, image_height = 0; // of what the page shows of the first window's canvas

static void fit_image(int width, int height) {
    miraui_fit_image(nullptr, width, height);
    image_width = width;
    image_height = height;
}

static void show_part(int x, int y) { // of the canvas, as much as fits, in the top left corner there
    const int width = mira::smaller(webgl::canvas.width - x, image_width), height = mira::smaller(webgl::canvas.height - y, image_height);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, webgl::canvas.target);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glBlitFramebuffer(x, y, x + width, y + height, 0, image_height, width, image_height - height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
}

void mira_web::webgl::show(mira::ui::t_state* window) {
    if (!window) {
        fit_image(canvas.width, canvas.height);
        return show_part(0, 0);
    }
    // webgl only draws into the one canvas. the others get a copy from there, before anyone sees it
    if (image_width <= 0 || image_height <= 0)
        fit_image(canvas.width, canvas.height);
    miraui_fit_image(window, canvas.width, canvas.height);
    for (int y = 0; y < canvas.height; y += image_height)
        for (int x = 0; x < canvas.width; x += image_width) {
            show_part(x, y);
            miraui_copy_image(window, x, y, mira::smaller(canvas.width - x, image_width), mira::smaller(canvas.height - y, image_height));
        }
    const mira::ui::meanwhile in(nullptr);
    if (!blank)
        show_part(0, 0);
}

std::vector<unsigned char> mira::platform::capture() {
    const t_picture& canvas = webgl::canvas;
    if (on_screen() || webgl::blank || !canvas.target)
        return {};
    std::vector<unsigned char> pixels((size_t)canvas.width * canvas.height * 4);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, canvas.target);
    glReadPixels(0, 0, canvas.width, canvas.height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    return pixels;
}

static const mira::ui::t_kept kept(mira::ui::of_window, webgl::canvas, webgl::blank, timers, running, timer);
