#include "ui_web.h"
#include "page.h"
#include "../system/given.h"
#include <emscripten.h>

// files from the user and for them. a page only gets those that are picked, dropped or pasted, and only what's in them: picked ones are copied
// into the app's memory, where a path leads to them like to any file. see $miraui_files in page.js, which calls what's here

using namespace mira;

#define CALLED extern "C" EMSCRIPTEN_KEEPALIVE

static std::vector<std::string> lines_of(const char* text) { // also empty ones
    std::vector<std::string> out;
    for (std::string_view left = text; !left.empty(); ) {
        const size_t end = smaller(left.find('\n'), left.size());
        out.emplace_back(left.substr(0, end));
        left.remove_prefix(smaller(end + 1, left.size()));
    }
    return out;
}

// picked ones

void mira::platform::pick_files(const std::shared_ptr<dialog::t_pick>& pick) {
    const dialog::t_file_options& options = pick->options;
    bool everything = options.kinds.empty();
    std::string endings;
    for (const dialog::t_file_kind& kind : options.kinds) {
        everything |= kind.endings.empty();
        dialog::each_ending(kind.endings, [&endings](std::string_view ending) { endings.append(endings.empty() ? "." : ",.").append(ending); });
    }
    const std::string name = dialog::with_ending(given::only_name(options.name), options.kinds.empty() ? "" : options.kinds.front().endings);
    pick->shows = true;
    miraui_pick_files(new std::shared_ptr(pick), pick->what, options.several, everything ? "" : endings.c_str(), name.c_str());
}

CALLED void miraui_picked(std::shared_ptr<dialog::t_pick>* pick, const char* paths) { // a line each, none when nothing was
    dialog::answer(**pick, lines_of(paths));
    delete pick;
}

// dropped and pasted ones. javascript puts what's in them where miraui_room_for() says, and calls miraui_has_them() after the last one

using t_handle = std::shared_ptr<given::t_contents>;
static t_handle pasted;

static t_handle* read_later(const t_handle& contents, size_t files) {
    contents->files.resize(files);
    return new t_handle(contents);
}

CALLED unsigned char* miraui_room_for(t_handle* contents, int file, int size) {
    std::vector<unsigned char>& bytes = (*contents)->files[file];
    bytes.resize(size);
    return bytes.data();
}

CALLED void miraui_has_them(t_handle* contents) {
    (*contents)->there = true;
    delete contents;
    ui::wake();
}

CALLED bool miraui_dragged(ui::t_state* window, float x, float y, const char* names) { // true when it can be dropped there. a name is empty when the browser doesn't say what it is yet
    const ui::meanwhile in(window);
    return given::drag(t_vec2(x, y), { .names = lines_of(names) });
}

CALLED void miraui_drag_ends(ui::t_state* window) {
    const ui::meanwhile in(window);
    given::drag_ends();
}

CALLED t_handle* miraui_dropped(ui::t_state* window, float x, float y, const char* names) { // null when nobody takes them
    const ui::meanwhile in(window);
    const given::t_offer offer = { .names = lines_of(names) };
    const t_handle contents = std::make_shared<given::t_contents>();
    given::drag(t_vec2(x, y), offer); // only now it's known what they're called
    return given::drop(contents) ? read_later(contents, offer.names.size()) : nullptr;
}

CALLED t_handle* miraui_pasted_files(const char* names, bool text) { // before miraui_pasted()
    given::offscreen = { .names = lines_of(names), .text = text };
    pasted = std::make_shared<given::t_contents>();
    return given::offscreen.names.empty() ? nullptr : read_later(pasted, given::offscreen.names.size());
}

void mira::given::take_drops() {
    if (platform::on_screen())
        miraui_take_drops(mira_web::current_window());
}

given::t_offer mira::given::in_clipboard() { return offscreen; }
t_handle mira::given::copied(const t_offer&) { return platform::on_screen() && pasted ? pasted : just(offscreen_file); }
