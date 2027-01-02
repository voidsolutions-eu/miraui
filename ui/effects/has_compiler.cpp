#include "compiler.h"
#include "source.h"

// in an app with miraui_add_shader_compiler()
static const bool there = (mira::effects::compiler = [](const mira::effects::t_source& source, const std::string& code, std::vector<char>* out, std::string* printed) {
    return mira::effects::compile_shader(source.main, source.files[0], code, out, printed);
}, true);
