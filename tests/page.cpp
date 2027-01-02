#include <ui/ui.h>
#include <shaders/plain.h>

#include <emscripten.h>
#include <fstream>
#include <map>

// an app in a real page, for what only happens there: page.js opens it in a browser, uses the mouse, the keyboard, a finger, the clipboard and
// files, and asks here what came of that

using namespace mira;

static std::map<std::string, std::string> facts;

extern "C" {
    EMSCRIPTEN_KEEPALIVE const char* fact(const char* what) { return facts[what].c_str(); }
    EMSCRIPTEN_KEEPALIVE void tell(const char* what, const char* value) { facts[what] = value; }
}

static std::string numbers(std::initializer_list<float> all) { // "[1, 2]"
    std::string text;
    for (const float number : all)
        text += (text.empty() ? "[" : ", ") + std::to_string((int)roundf(number));
    return text + "]";
}

static std::string place() { // the window's in the page, in the display's pixels
    const t_rect rect = platform::window_rect();
    return numbers({ rect.min.x, rect.min.y, rect.width(), rect.height() });
}

static void at(const std::string& name, const t_rect& rect = core::last.rect) { // the last widget's
    const t_vec2 from = platform::window_rect().min + rect.min;
    facts["at " + name] = numbers({ from.x, from.y, rect.width(), rect.height() });
}

static std::string names_of(const std::vector<widgets::t_file>& files) {
    std::string names;
    for (const widgets::t_file& file : files)
        names += (names.empty() ? "" : ", ") + file.name + " " + std::to_string(file.contents.size());
    return names;
}

static std::string read(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), {});
}

static std::string kept; // until the next visit

static void draw_other() {
    static int clicks = 0;
    static std::string text;
    window::begin();
    render::groupbox::begin("Other", nullptr, render::groupbox::fullscreen);
    if (widgets::button("Press there"))
        clicks++;
    at("Press there");
    widgets::text_box("Text there", &text);
    at("Text there");
    if (widgets::button("Close it"))
        platform::close();
    at("Close it");
    render::groupbox::end();
    window::end();
    facts["clicks there"] = std::to_string(clicks);
    facts["text there"] = text;
    facts["window there"] = place();
    facts["keyboard there"] = input::focused() ? "yes" : "no";
}

static void draw_things() {
    static int clicks = 0, from_menu = 0;
    static float volume = 50.f;
    static std::string text;
    render::groupbox::begin("Things");
    if (widgets::button("Press")) {
        clicks++;
        accessibility::announce("It was pressed");
    }
    at("Press");
    if (menu::context()) {
        if (menu::item("From a menu"))
            from_menu++;
        at("From a menu");
        menu::end();
    }
    widgets::slider_float("Volume", &volume, 0.f, 100.f, "%.0f");
    at("Volume");
    widgets::text_box("Text", &text);
    at("Text");
    facts["types into it"] = core::has_keyboard(core::last.id) ? "yes" : "no";
    widgets::text_box("Kept", &kept);
    at("Kept");
    if (widgets::button("A link"))
        platform::open_link(facts["address"] + "/elsewhere");
    at("A link");
    if (widgets::button("Another window"))
        windows::open("Another", t_vec2(300.f, 260.f), draw_other, { .resizable = true, .apart = true });
    at("Another window");
    if (widgets::button("Full screen"))
        platform::window_state() == platform::window_fullscreen ? platform::restore() : platform::fullscreen();
    at("Full screen");
    if (widgets::button("Close"))
        platform::close();
    at("Close");
    render::groupbox::end();
    facts["clicks"] = std::to_string(clicks);
    facts["from the menu"] = std::to_string(from_menu);
    facts["volume"] = std::to_string((int)volume);
    facts["text"] = text;
    facts["selected"] = widgets::selected_text();
    facts["composing"] = input::composition();
    facts["kept"] = kept;
}

static void draw_files() {
    static std::string saved_as;
    render::groupbox::begin("Files");
    if (widgets::button("Open"))
        dialog::open_file("picture", { .kinds = { { "Pictures", "png jpg" } }, .several = true });
    at("Open");
    for (const std::string& path : dialog::picked("picture"))
        facts["picked"] += path.substr(path.rfind('/') + 1) + " " + std::to_string(read(path).size()) + " ";
    if (widgets::button("Save"))
        dialog::save_file("words", { .kinds = { { "Texts", "txt" } }, .name = "words.txt" });
    at("Save");
    for (const std::string& path : dialog::picked("words"))
        saved_as = path;
    if (!saved_as.empty() && facts["written"] != facts["to write"]) {
        facts["written"] = facts["to write"];
        std::ofstream(saved_as, std::ios::binary) << facts["written"];
    }
    facts["saves as"] = saved_as;
    widgets::text("Files go here");
    widgets::button("Files");
    at("Files");
    if (const std::vector<widgets::t_file> files = widgets::takes_files({ .anywhere = true }); !files.empty())
        facts["came"] = names_of(files);
    render::groupbox::end();
}

static void draw_lines() {
    render::groupbox::begin("Lines");
    at("Lines", core::surface()->inner);
    facts["scrolled"] = std::to_string((int)core::surface()->scroll);
    for (int i = 0; i < 100; i++)
        widgets::text(("Line " + std::to_string(i)).c_str());
    render::groupbox::end();
}

static void change_shader() {
    if (facts["compiled"] == facts["shader"])
        return;
    effects::t_mistake mistake;
    facts["what the compiler says"] = effects::rewrite(shaders::plain::shader, facts["shader"], &mistake) ? "it's fine" : mistake.text;
    facts["compiled"] = facts["shader"];
}

static void draw() {
    static int frames = 0;
    window::begin();
    layout::row({ layout::grow(), layout::grow(), layout::fixed(150.f) }, draw_things, draw_files, draw_lines);
    window::end();
    change_shader();
    platform::stay_open(facts["unsaved"] == "yes");
    facts["window"] = place();
    facts["mouse"] = numbers({ platform::cursor_pos().x, platform::cursor_pos().y });
    facts["state"] = std::to_string((int)platform::window_state());
    facts["scale"] = std::to_string((int)(style::scale * 100.f));
    facts["less motion"] = accessibility::less_motion ? "yes" : "no";
    facts["keyboard"] = input::focused() ? "yes" : "no";
    facts["frames"] = std::to_string(++frames);
}

int main() {
    variables::title = { "mira", "Page" };
    variables::keep("kept", &kept);
    ui::size = t_vec2(640.f, 460.f);
    platform::resizable = true;
    platform::min_size = t_vec2(500.f, 320.f);
    style::titlebar::buttons = true;
    return ui::run("The page's checks", draw);
}
