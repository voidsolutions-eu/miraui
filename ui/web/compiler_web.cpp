#include "../effects/compiler.h"
#include <cstdlib>

// for effects::rewrite(): the compiler is a program of its own, see shader_compiler.cpp. only in apps with miraui_add_shader_compiler()

extern "C" char* miraui_compile_shader(const char* main, const char* file, const char* code); // in page.js

bool mira::effects::compile_shader(const std::string& main, const std::string& file, const std::string& code, std::vector<char>* out, std::string* printed) {
    char* const said = miraui_compile_shader(main.c_str(), std::filesystem::path(file).filename().c_str(), code.c_str());
    const std::string_view text = said + 1;
    const bool works = said[0] == '1';
    if (works)
        out->assign(text.begin(), text.end());
    else
        *printed = text;
    free(said);
    return works;
}
