#include "../effects/compiler.h"
#include <emscripten.h>

// the program that compiles shaders for effects::rewrite(), next to an app with miraui_add_shader_compiler(). page.js calls it

extern "C" EMSCRIPTEN_KEEPALIVE const char* miraui_compile(const char* main, const char* file, const char* code) { // glsl with a 1 in front of it, or what's wrong with a 0. good until the next call
    static std::string out;
    std::vector<char> made;
    std::string printed;
    const bool works = mira::effects::compile_shader(main, file, code, &made, &printed);
    out = works ? "1" + std::string(made.begin(), made.end()) : "0" + printed;
    return out.c_str();
}
