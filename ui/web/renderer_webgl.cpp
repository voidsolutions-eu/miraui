#include "ui_web.h"
#include "page.h"
#include "shaders/cover_glsl.h"
#include "shaders/drawing_glsl.h"
#include "shaders/drawing_mask_glsl.h"
#include "shaders/place_glsl.h"

using namespace mira_web;

// what draws the frames' draw lists. all windows share it, and nothing else draws with the context: what's set stays until it's something
// else's turn

static t_program drawing, drawing_mask; // the second one is for textures that only have an alpha
static GLuint vertices = 0, indices = 0; // buffers, written anew for every frame
static GLuint lists = 0, nothing = 0;    // where vertices come from: the first one's, or nowhere for cover.hlsl, which makes up its own
static GLuint placing = 0;               // place.hlsl's, see t_placing
static t_vec2 placed_for;                // the size of the frame that's in there

struct t_placing {
    t_vec2 scale, offset;
};

GLuint mira_web::renderer::compile(GLenum kind, const void* code, size_t size) { // whether it worked only shows in t_program::use(), asking would wait for it
    const GLuint shader = glCreateShader(kind);
    const GLchar* const text = (const GLchar*)code;
    const GLint length = (GLint)size;
    glShaderSource(shader, 1, &text, &length);
    glCompileShader(shader);
    return shader;
}

bool mira_web::t_program::start(GLuint place, const void* code, size_t size) {
    destroy();
    id = glCreateProgram();
    if (!id) // the context is gone
        return false;
    pixels = renderer::compile(GL_FRAGMENT_SHADER, code, size);
    glAttachShader(id, place);
    glAttachShader(id, pixels);
    glLinkProgram(id);
    return true;
}

static std::string wrong_with(GLuint shader, GLuint program) {
    GLchar text[2000] = {};
    glGetShaderInfoLog(shader, sizeof(text), nullptr, text);
    if (!text[0])
        glGetProgramInfoLog(program, sizeof(text), nullptr, text);
    return text;
}

bool mira_web::t_program::use(std::string* printed) {
    if (broken || !id)
        return false;
    if (ready) {
        glUseProgram(id);
        return true;
    }
    GLint linked = GL_FALSE;
    glGetProgramiv(id, GL_LINK_STATUS, &linked);
    if (!linked) {
        broken = true;
        if (printed)
            *printed = wrong_with(pixels, id);
        else if (!miraui_context_lost())
            std::cerr << "[webgl] a shader can't be used: " << wrong_with(pixels, id) << std::endl;
        return false;
    }
    ready = true;
    glDeleteShader(pixels);
    pixels = 0;
    glUseProgram(id);
    const struct { const char* name; GLuint at; } blocks[] = { { "effect_block", renderer::effect_block }, { "batch", renderer::batch_block }, { "placing", renderer::placing_block } };
    for (const auto& block : blocks)
        if (const GLuint index = glGetUniformBlockIndex(id, block.name); index != GL_INVALID_INDEX)
            glUniformBlockBinding(id, index, block.at);
    const char* const units[] = { "unit0", "unit1", "unit2" }; // cmake/shader_for_web.cmake calls them that
    for (int i = 0; i < count(units); i++)
        glUniform1i(glGetUniformLocation(id, units[i]), i);
    return true;
}

void mira_web::t_program::destroy() {
    glDeleteShader(pixels);
    glDeleteProgram(id);
    *this = {};
}

bool mira_web::renderer::create() {
    place = compile(GL_VERTEX_SHADER, place_glsl, sizeof(place_glsl));
    cover = compile(GL_VERTEX_SHADER, cover_glsl, sizeof(cover_glsl));
    drawing.start(place, drawing_glsl, sizeof(drawing_glsl));
    drawing_mask.start(place, drawing_mask_glsl, sizeof(drawing_mask_glsl));

    glGenVertexArrays(1, &nothing);
    glGenVertexArrays(1, &lists);
    glGenBuffers(1, &vertices);
    glGenBuffers(1, &indices);
    glBindVertexArray(lists);
    glBindBuffer(GL_ARRAY_BUFFER, vertices);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indices);
    for (const GLuint part : { 0, 1, 2 }) // place.hlsl's pos, uv and col
        glEnableVertexAttribArray(part);

    glGenBuffers(1, &placing);
    glBindBuffer(GL_UNIFORM_BUFFER, placing);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(t_placing), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, placing_block, placing);
    placed_for = {};

    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); // leaves pre-multiplied colors, which the page shows the canvas with
    return drawing.use() && drawing_mask.use();
}

void mira_web::renderer::destroy() {
    drawing.destroy();
    drawing_mask.destroy();
    glDeleteShader(place);
    glDeleteShader(cover);
    glDeleteVertexArrays(1, &lists);
    glDeleteVertexArrays(1, &nothing);
    for (GLuint* const buffer : { &vertices, &indices, &placing }) {
        glDeleteBuffers(1, buffer);
        *buffer = 0;
    }
    place = cover = lists = nothing = 0;
}

void mira_web::renderer::blend(bool on) { on ? glEnable(GL_BLEND) : glDisable(GL_BLEND); }

static GLuint in_units[1 + mira::effects::max_textures]; // the textures that shaders read

void mira_web::renderer::use_texture(int unit, GLuint name) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, name);
    in_units[unit] = name;
}

void mira_web::renderer::draw_into(const t_picture& picture) {
    for (int i = 0; i < count(in_units); i++)
        if (in_units[i] == picture.texture) // a browser draws nothing while the shader could read it as well
            use_texture(i, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, picture.target);
    glViewport(0, 0, picture.width, picture.height);
}

void mira_web::renderer::cover_begins() {
    glBindVertexArray(nothing);
    glEnable(GL_SCISSOR_TEST);
    blend(false);
}

void mira_web::renderer::vertices_begin() {
    draw_into(webgl::canvas);
    glBindVertexArray(lists);
}

static void begin() { // all there is to set, an app's own drawing may have changed any of it
    renderer::vertices_begin();
    glBindBuffer(GL_ARRAY_BUFFER, vertices);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_SCISSOR_TEST);
    renderer::blend(true);
    drawing.use();
}

static void begin_at(size_t vertex) { // where a draw's first vertex is. webgl can't add that to the indices
    const auto part = [vertex](size_t offset) { return (const void*)(vertex * sizeof(t_vertex) + offset); };
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(t_vertex), part(offsetof(t_vertex, pos)));
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(t_vertex), part(offsetof(t_vertex, uv)));
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(t_vertex), part(offsetof(t_vertex, color)));
}

static void write(GLenum kind, size_t size, const std::vector<t_drawlist*>& all, const auto& part) { // one of each list's buffers, behind each other
    glBufferData(kind, (GLsizeiptr)size, nullptr, GL_STREAM_DRAW); // another piece of memory, the last frame may not be drawn yet
    GLintptr at = 0;
    for (const t_drawlist* list : all) {
        const auto& from = part(*list);
        const GLsizeiptr bytes = (GLsizeiptr)(from.size() * sizeof(*from.data()));
        if (bytes > 0)
            glBufferSubData(kind, at, bytes, from.data());
        at += bytes;
    }
}

bool mira_web::renderer::draw(const t_draw_data& data) {
    if (data.size.x <= 0.f || data.size.y <= 0.f)
        return true;
    if (data.size.x != placed_for.x || data.size.y != placed_for.y) {
        placed_for = data.size;
        const t_placing to = { t_vec2(2.f / data.size.x, 2.f / data.size.y), t_vec2(-1.f, -1.f) };
        glBindBuffer(GL_UNIFORM_BUFFER, placing);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(to), &to);
    }
    glBindVertexArray(lists); // it has the one for the indices
    glBindBuffer(GL_ARRAY_BUFFER, vertices);
    write(GL_ARRAY_BUFFER, data.vertices * sizeof(t_vertex), data.lists, [](const t_drawlist& list) -> const auto& { return list.vertices; });
    write(GL_ELEMENT_ARRAY_BUFFER, data.indices * sizeof(t_index), data.lists, [](const t_drawlist& list) -> const auto& { return list.indices; });

    begin();
    bool effects_only = true; // since then
    bool ours = true, mask = false; // the shader is the renderer's, and which of the two
    const void* bound = nullptr;    // most steps have the texture of the one before
    size_t vertex = SIZE_MAX;       // and begin at the same one
    for (const mira::core::drawing::t_step& step : mira::core::drawing::steps) {
        if (step.callback) {
            if (step.callback->callback != reset_drawing) {
                step.callback->callback(step.list, step.callback);
                effects_only &= step.callback->callback == mira::platform::draw_effect;
                ours = false;
            }
            else {
                effects_only ? blend(true), (void)drawing.use() : begin(); // they only change these two
                effects_only = ours = true;
                mask = false;
            }
            bound = nullptr;
            vertex = SIZE_MAX;
            continue;
        }
        const void* const native = step.texture ? *(const void* const*)step.texture : nullptr; // that's what a t_texture is here, see platform::make_texture()
        if (native != bound || !native)
            use_texture(0, textures::name(native));
        if (ours && native && native != bound && textures::is_mask(native) != mask) {
            mask = !mask;
            (mask ? drawing_mask : drawing).use();
        }
        bound = native;
        if (vertex != step.vertex)
            begin_at(vertex = step.vertex);
        glScissor(step.x, step.y, step.w, step.h);
        glDrawElements(GL_TRIANGLES, (GLsizei)step.count, sizeof(t_index) == 2 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT, (const void*)(step.first * sizeof(t_index)));
    }
    return true;
}

// images' textures

void* mira::platform::make_texture(const unsigned char* pixels, int width, int height, int bytes) {
    if (!textures::fits(width, height))
        return nullptr;
    GLuint name = 0;
    textures::make(&name);
    const GLenum format = bytes == 1 ? GL_ALPHA : GL_RGBA;
    glTexImage2D(GL_TEXTURE_2D, 0, (GLint)format, width, height, 0, format, GL_UNSIGNED_BYTE, pixels);
    return textures::native(name, bytes == 1);
}

bool mira::platform::change_texture(void* native, const unsigned char* pixels, int image_width, int x, int y, int width, int height) {
    const bool mask = textures::is_mask(native);
    renderer::use_texture(0, textures::name(native));
    glPixelStorei(GL_UNPACK_ROW_LENGTH, image_width);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, width, height, mask ? GL_ALPHA : GL_RGBA, GL_UNSIGNED_BYTE, pixels + ((size_t)y * image_width + x) * (mask ? 1 : 4));
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    return true;
}

void mira::platform::free_texture(void* native) {
    const GLuint name = textures::name(native);
    glDeleteTextures(1, &name);
}
