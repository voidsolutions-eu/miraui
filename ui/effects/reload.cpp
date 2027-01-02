#include "source.h"

// compiles a shader again when its file was saved and swaps it in, so it can be worked on with the window open. debug
// builds only (MIRAUI_SHADER_RELOAD in CMakeLists.txt), with the compiler and the command the build used

#ifdef MIRAUI_SHADER_RELOAD
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#endif

using t_file_time = std::filesystem::file_time_type;

struct t_watched {
    std::vector<std::string> files; // the shader's own first, then what it includes
    t_file_time compiled, seen;     // when they were last saved, as of the version that's drawn and the last look
};
static std::vector<t_watched> watched; // by t_shader::index

static t_file_time last_saved(const std::vector<std::string>& files) {
    t_file_time latest = (t_file_time::min)(); // in brackets, windows.h has a min macro
    for (const std::string& file : files) {
        std::error_code missing; // an editor may be replacing it right now
        const t_file_time saved = std::filesystem::last_write_time(file, missing);
        if (!missing)
            latest = larger(latest, saved);
    }
    return latest;
}

static bool run(std::string command, std::string* printed) { // what the compiler prints, errors too
#ifdef _WIN32
    command = "\"" + command + " 2>&1\""; // cmd takes the outer quotes off
#else
    command += " 2>&1";
#endif
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe)
        return false;
    char part[512];
    while (fgets(part, sizeof(part), pipe))
        *printed += part;
    return pclose(pipe) == 0;
}

static std::string name_of(const std::string& path) { return path.substr(path.find_last_of("/\\") + 1); }

void mira::effects::tell(t_mistake mistake) { // in the app's first window, also when another one is being built
    std::ifstream file(mistake.file);
    std::string line;
    int last = 0;
    while (std::getline(file, line))
        last++;
    mistake.first = larger((mistake.line > 0 ? mistake.line : last) - 3, 1);
    file.clear();
    file.seekg(0);
    for (int i = 1; i < mistake.first + 7 && std::getline(file, line); i++)
        if (i >= mistake.first)
            mistake.code += line + "\n";
    std::erase_if(effects::mistakes, [&](const effects::t_mistake& other) { return other.shader == mistake.shader; });
    effects::mistakes.push_back(mistake);

    std::string text = name_of(mistake.file);
    if (mistake.line > 0)
        text += ", line " + std::to_string(mistake.line);
    text += "\n" + mistake.text;
    const ui::meanwhile there(nullptr);
    widgets::toast(text.c_str(), widgets::toast_error, FLT_MAX, mistake.shader->name);
}

static void tell_works(const mira::effects::t_shader& shader, const std::string& picture) { // again, or not yet without a new picture
    using namespace mira;
    const bool again = std::erase_if(effects::mistakes, [&](const effects::t_mistake& other) { return other.shader == &shader; }) > 0;
    const std::string name = name_of(shader.reload->files[0]);
    const ui::meanwhile there(nullptr);
    if (!picture.empty())
        widgets::toast((name + " doesn't show without a picture\nC++ can give it its \"" + picture + "\" after the next build, and the tools (F12) now").c_str(), widgets::toast_warning, 10.f, shader.name);
    else if (again)
        widgets::toast((name + " works again").c_str(), widgets::toast_success, 2.f, shader.name);
}

static bool compile(const mira::effects::t_shader& shader) {
    using namespace mira::effects;
    const std::string output = shader.reload->output;
    std::vector<std::string>& files = watched[shader.index].files;
    t_mistake mistake = { &shader, files[0] };
    const auto source = shader.make ? std::make_shared<t_source>() : nullptr;
    if (shader.make) { // it may have other parameters by now
        const bool right = read_source(files[0], built(shader), source.get(), &mistake);
        files = source->files;
        watched[shader.index].compiled = watched[shader.index].seen = last_saved(files); // a file it didn't include before may be newer
        if (!right) {
            std::cerr << "[shaders] " << mistake.file << ", line " << mistake.line << ": " << mistake.text << std::endl;
            tell(mistake);
            return false;
        }
    }
    {
        std::ofstream code(output + ".hlsl", std::ios::binary);
        if (shader.make)
            code << source->main;
        else
            code << std::ifstream(files[0], std::ios::binary).rdbuf();
        if (!code)
            return false;
    }
    std::string command = shader.reload->command, printed;
    for (size_t at; (at = command.find("@output@")) != std::string::npos;)
        command.replace(at, 8, output);
    if (!run(command, &printed)) {
        std::cerr << "[shaders] " << shader.name << " doesn't compile, the last version that did stays:\n" << printed << std::flush;
        std::vector<std::string> known = files;
        const std::string copy = output + ".hlsl";
        if (!shader.make)
            known.push_back(copy);
        find_mistake(printed, known, mistake);
        if (mistake.file == copy)
            mistake.file = files[0];
        tell(mistake);
        return false;
    }
    std::ifstream file(output, std::ios::binary);
    const std::vector<char> code((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    std::string picture; // one it didn't have before
    if (source)
        for (const t_parameter& parameter : source->parameters)
            if (parameter.type == parameter_image && std::none_of(shader.parameters.begin(), shader.parameters.end(), [&](const t_parameter& other) { return other.type == parameter_image && !strcmp(other.name, parameter.name); }))
                picture = parameter.name;
    if (!replace(shader, source, code, &mistake.text)) {
        tell(mistake);
        return false;
    }
    tell_works(shader, picture);
    return true;
}

void mira::effects::reload_changed() {
    static std::chrono::steady_clock::time_point looked;
    const auto now = std::chrono::steady_clock::now();
    if (watched.empty()) { // the first frame, what's compiled in is up to date
        for (const t_shader* shader : all()) {
            t_watched& w = watched.emplace_back();
            if (shader->reload)
                w.files.assign(shader->reload->files, shader->reload->files + shader->reload->count);
            w.compiled = w.seen = last_saved(w.files);
        }
        looked = now;
    }
    if (now - looked < std::chrono::milliseconds(200))
        return;
    looked = now;
    for (const t_shader* shader : all()) {
        if (!shader->reload)
            continue;
        t_watched& w = watched[shader->index];
        const t_file_time saved = last_saved(w.files);
        const bool settled = saved == w.seen; // the editor is done writing
        w.seen = saved;
        if (saved == w.compiled || !settled)
            continue;
        w.compiled = saved;
        if (compile(*shader)) {
            std::cerr << "[shaders] reloaded " << shader->name << std::endl;
            windows::each([] { ui::redraw(); windows::happened(); });
        }
    }
}
#else
void mira::effects::reload_changed() {}
#endif
