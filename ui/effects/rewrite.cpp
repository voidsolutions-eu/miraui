#include "source.h"
#include <algorithm>
#include <filesystem>

// other code for a shader while the app runs: from its file when that was saved (reload.cpp), or from the app itself

using namespace mira;
using namespace mira::effects;

// what each shader's code said, by t_shader::index and t_shader::reloaded. the first one is what the program was built with. all of
// them stay, there may still be fills and names from them. most changes leave the parameters alone, then it's the same one again
static std::vector<std::vector<std::shared_ptr<const t_source>>> versions;

namespace {
    struct t_code {
        const void* built = nullptr; // into the program
        size_t size = 0;
        std::vector<char> now;       // what t_shader::code points to, empty while that's the one above
    };
    struct t_before { // what one had until it got something else
        const t_shader* shader;
        std::shared_ptr<const t_source> source; // none for one with its own main()
        std::vector<char> code;
        bool from_app;                          // what it got, from rewrite()
    };
}
static std::vector<t_code> codes;     // by t_shader::index
static std::vector<t_before> history; // of the last changes, the newest is the last one
static double changed = 0.0;          // when that was
static bool from_app = false;         // the change that's being made

const t_source& mira::effects::built(const t_shader& shader) {
    versions.resize(all().size());
    auto& of = versions[shader.index];
    if (of.empty()) {
        const auto source = std::make_shared<t_source>();
        source->parameters.assign(shader.parameters.begin(), shader.parameters.end());
        source->uses = shader.uses;
        source->usual = shader.make();
        of.push_back(source);
    }
    return *of[0];
}

static void write_parameters(const t_fill& fill, float* out) { // t_fill::write of one that was changed
    const t_source& source = *versions[fill.shader->index][fill.version];
    for (size_t i = 0; i < source.parameters.size(); i++) {
        const t_parameter& parameter = source.parameters[i];
        const void* const from = fill.look + parameter.at;
        float* const to = out + source.constants[i];
        if (source.constants[i] < 0)
            continue;
        if (parameter.type == parameter_color) {
            t_tint tint;
            memcpy(&tint, from, sizeof(tint));
            put(to, tint);
        }
        else if (parameter.type == parameter_bool)
            put(to, *(const unsigned char*)from != 0);
        else {
            memcpy(to, from, parameter.size());
            if (parameter.type == parameter_pixels)
                put(to, to_pixels(*to * style::scale));
        }
    }
}

static const t_fill& convert(const t_fill& fill) { // effects::converted
    const t_source& was = *versions[fill.shader->index][fill.version], & now = *versions[fill.shader->index][fill.shader->reloaded];
    t_fill made = now.usual;
    for (const t_parameter& parameter : now.parameters)
        for (const t_parameter& other : was.parameters)
            if (other.type == parameter.type && !strcmp(other.name, parameter.name) && !other.same(fill.look + other.at, was.usual.look + other.at)) // the app wants another one than the default, whatever that is by now
                memcpy(made.look + parameter.at, fill.look + other.at, parameter.size());
    look_changed(made);
    made.version = fill.shader->reloaded;
    made.file = fill.file, made.line = fill.line, made.known = fill.known;
    static t_fill out;
    return out = made;
}

static bool same_parameters(const t_source& a, const t_source& b) {
    return a.uses == b.uses && a.constants == b.constants && a.usual.floats == b.usual.floats && std::equal(a.parameters.begin(), a.parameters.end(), b.parameters.begin(), b.parameters.end(), [&](const t_parameter& one, const t_parameter& other) {
        return one.type == other.type && one.at == other.at && !strcmp(one.name, other.name) && !strcmp(one.comment, other.comment) && one.same(a.usual.look + one.at, b.usual.look + one.at);
    });
}

static void take(const t_shader& shader, std::shared_ptr<const t_source> source, std::vector<char> code) { // it has that from now on
    t_code& own = codes[shader.index];
    own.now = std::move(code);
    shader.code = own.now.empty() ? own.built : own.now.data(); // for a new graphics device
    shader.size = own.now.empty() ? own.size : own.now.size();
    changed = ui::time;
    if (!source) {
        shader.reloaded++;
        return;
    }
    auto& of = versions[shader.index];
    of.push_back(same_parameters(*source, *of.back()) ? of.back() : std::move(source));
    converted = convert;
    shader.uses = of.back()->uses;
    shader.parameters = of.back()->parameters;
    shader.reloaded = (int)of.size() - 1;
}

static std::string file_of(const t_shader& shader) { return shader.reload ? shader.reload->files[0] : std::string(shader.name) + ".hlsl"; }

static void go_back() { // effects::device_lost
    // nothing but the graphics card's driver stops a shader that never ends, by taking the device away after some seconds. made again it
    // would happen again, so the one that was changed just before that goes back to what it had
    if (history.empty() || fabs(ui::time - changed) > 15.0)
        return;
    t_before last = std::move(history.back());
    history.pop_back();
    const t_shader& shader = *last.shader;
    take(shader, std::move(last.source), std::move(last.code));
    const t_mistake mistake = { &shader, file_of(shader), 0, "the graphics card didn't get done with it. it has the code from before that again" };
#ifdef MIRAUI_SHADER_RELOAD
    if (!last.from_app)
        return tell(mistake);
#endif
    std::erase_if(mistakes, [&](const t_mistake& other) { return other.shader == &shader; });
    mistakes.push_back(mistake);
}

bool mira::effects::replace(const t_shader& shader, std::shared_ptr<t_source> source, std::vector<char> code, std::string* refused) {
    const int uses = shader.uses;
    if (source)
        shader.uses = source->uses; // the renderer goes by it
    if (shader.uses & uses_memory)
        remember();
    std::string printed;
    if (code.empty() || !platform::replace_shader(shader, code.data(), code.size(), &printed)) {
        shader.uses = uses;
        *refused = "the graphics card's driver doesn't take it" + (printed.empty() ? "" : ": " + printed.substr(0, printed.find('\n')));
        return false;
    }
    if (source) {
        shader.uses = uses; // of what it's built with, when that's asked for the first time
        built(shader);
        source->usual.write = write_parameters;
        look_changed(source->usual);
        source->main.clear();
    }
    codes.resize(all().size());
    t_code& own = codes[shader.index];
    if (own.now.empty())
        own.built = shader.code, own.size = shader.size;
    if (history.size() == 16)
        history.erase(history.begin());
    history.push_back({ &shader, source ? versions[shader.index].back() : nullptr, std::move(own.now), from_app });
    take(shader, std::move(source), std::move(code));
    device_lost = go_back;
    return true;
}

// "ERROR: /shaders/aurora.hlsl:12: 'foo' : unknown variable" or "C:\shaders\aurora.hlsl(12,14-16): error X3004: undeclared
// identifier 'foo'". false when the line is something else
static bool read_mistake(std::string_view line, std::string_view* path, int* number, std::string_view* text) {
    size_t at = line.npos, words = line.npos; // the number, and what's after it
    if (line.starts_with("ERROR: ")) {
        line.remove_prefix(7);
        for (size_t colon = line.find(':'); colon != line.npos && at == line.npos; colon = line.find(':', colon + 1)) // there may be one in the path too
            if (const size_t end = line.find_first_not_of("0123456789", colon + 1); end > colon + 1 && end != line.npos && line[end] == ':')
                at = colon + 1, words = end + 1;
    }
    else if (const size_t error = line.find("): error X"); error != line.npos) {
        at = line.rfind('(', error) + 1;
        words = line.find(':', error + 10) + 1;
    }
    if (at == line.npos || at == 0 || words == 0)
        return false;
    *path = line.substr(0, at - 1);
    *number = atoi(line.data() + at);
    *text = line.substr(words);
    while (!text->empty() && text->front() <= ' ') text->remove_prefix(1);
    while (!text->empty() && text->back() <= ' ') text->remove_suffix(1);
    return true;
}

static const std::string* own_file(const std::vector<std::string>& files, std::string_view path) { // which of them that is, null when it's none
    const std::filesystem::path there = std::filesystem::path(path).lexically_normal();
    for (const bool all : { true, false }) // the compiler may write the path in another way
        for (const std::string& file : files)
            if (const std::filesystem::path own = std::filesystem::path(file).lexically_normal(); all ? own == there : own.filename() == there.filename())
                return &file;
    return nullptr;
}

void mira::effects::find_mistake(const std::string& printed, const std::vector<std::string>& files, t_mistake& out) {
    for (std::string_view left = printed; !left.empty();) {
        const std::string_view line = left.substr(0, left.find('\n'));
        left.remove_prefix(smaller(line.size() + 1, left.size()));
        std::string_view path, text;
        int number = 0;
        if (!read_mistake(line, &path, &number, &text))
            continue;
        if (const std::string* const file = own_file(files, path)) {
            out.file = *file;
            out.line = number;
            out.text = text;
            break;
        }
        if (out.text.empty()) // in what's put after the shader
            out.text = std::string(text) + " (after its end, something in it may not be closed)";
    }
    if (out.text.empty()) // the compiler isn't there, for example
        out.text = printed.substr(0, printed.find('\n'));
}

// from the app

namespace {
    struct t_waiting { // for the end of the frame, what was drawn in it goes by the last one
        const t_shader* shader;
        std::shared_ptr<t_source> source;
        std::vector<char> code;
    };
}
static std::vector<t_waiting> waiting;

static void take_waiting() {
    from_app = true;
    for (t_waiting& one : std::exchange(waiting, {}))
        if (std::string refused; !replace(*one.shader, std::move(one.source), std::move(one.code), &refused))
            mistakes.push_back({ one.shader, file_of(*one.shader), 0, refused });
    from_app = false;
    windows::each([] { ui::redraw(); windows::happened(); });
}

bool mira::effects::rewrite(const t_shader& shader, std::string_view code, t_mistake* mistake) {
    t_mistake own;
    t_mistake& wrong = mistake ? *mistake : own;
    const std::string file = file_of(shader); // what it includes is looked for there
    wrong = { &shader, file };
    std::erase_if(mistakes, [&](const t_mistake& other) { return other.shader == &shader; }); // that was about what it had before
    if (!shader.make || !compiler) {
        wrong.text = shader.make ? "there's no compiler in the app, miraui_add_shader_compiler() brings one" : "it has its own main()";
        return false;
    }
    const std::string text(code);
    const auto source = std::make_shared<t_source>();
    if (!read_source(file, built(shader), source.get(), &wrong, &text))
        return false;
    std::vector<char> made;
    std::string printed;
    if (!compiler(*source, text, &made, &printed)) {
        find_mistake(printed, source->files, wrong);
        return false;
    }
    std::erase_if(waiting, [&](const t_waiting& other) { return other.shader == &shader; });
    if (waiting.empty())
        ui::call(take_waiting);
    waiting.push_back({ &shader, source, std::move(made) });
    return true;
}
