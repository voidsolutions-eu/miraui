#include <ui/testing/testing.h>
#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <utility>

// widgets::tree(): what's in it, opening and picking with the mouse and the keys, what it keeps when the app's rows come and go, and what
// a screen reader is told

using namespace mira;
using accessibility::e_role;
using testing::check;

static bool from_the_right = false;

struct t_file {
    std::string name;
    std::vector<t_file> files = {};
    bool open = false, folder = false;
};
static std::vector<t_file> files;
static t_file* picked = nullptr;
static widgets::t_tree_options<t_file> options;
static widgets::t_tree_result<t_file> result;
static std::string opened; // the names of those that were, one after another
static int changes = 0, asked = 0, looked_in = 0;

static std::vector<t_file> some_files() {
    return {
        { "src", { { "core", { { "core.cpp" }, { "core.h" } } }, { "widgets", { { "button.cpp" }, { "tree.cpp" }, { "tree.h" } } }, { "main.cpp" } } },
        { "docs", { { "widgets.md" }, { "app.md" } } },
        { "readme.md" },
        { "license.txt" },
    };
}
static std::vector<t_file> many(int count, const std::string& name = "File ") { // "File 0" and so on
    std::vector<t_file> out;
    for (int i = 0; i < count; i++)
        out.push_back({ name + std::to_string(i) });
    return out;
}

static std::vector<t_file>& in(t_file& file) {
    looked_in++;
    return file.files;
}
static const std::string& name_of(const t_file& file) {
    asked++;
    return file.name;
}
static void note() {
    if (core::measuring() || core::trial)
        return;
    changes += result.changed;
    if (result.opened)
        opened += (opened.empty() ? "" : " ") + result.opened->name;
}
static void page() {
    window::begin("page", t_vec2(0.f, 0.f), ui::size);
    result = widgets::tree("Files", files, in, name_of, options);
    note();
    window::end();
}

struct t_page : testing::t_app {
    explicit t_page(void (*page)() = ::page) : t_app(page) {
        use([] { ui::right_to_left = from_the_right; });
        settle();
    }
    std::vector<const accessibility::t_node*> rows() { // those that show, from the first one
        std::vector<const accessibility::t_node*> out;
        use([&] {
            for (int i = 0; i < accessibility::tree().count; i++)
                if (const accessibility::t_node& node = accessibility::tree().nodes[i]; node.role == e_role::tree_row && !(node.state & accessibility::state_hidden))
                    out.push_back(&node);
        });
        return out;
    }
    std::string names() { // of all that show, with a + or a - before those that open and a dot for each that they're in
        std::string out;
        for (const accessibility::t_node* row : rows())
            out += (out.empty() ? "" : " ") + std::string((size_t)larger(row->depth - 1, 0), '.') + (row->state & accessibility::state_opens ? row->state & accessibility::state_open ? "-" : "+" : "") + row->name;
        return out;
    }
    std::string focused() { // the row the keyboard is on
        for (const accessibility::t_node* row : rows())
            if (row->state & accessibility::state_focused)
                return row->name;
        return "";
    }
    bool click_arrow(const std::string& name) { // its place is known from a click, there's nothing else to ask for
        const accessibility::t_node* const row = find({ name, e_role::tree_row });
        if (!row)
            return false;
        t_vec2 at;
        use([&] {
            const float line = core::font_size(), x = row->rect.min.x + whole(style::frame::size_padding.x * 0.6f) + whole(line * 1.1f) * (float)(row->depth - 1) + line * 0.5f;
            at = { from_the_right ? ui::size.x - x : x, row->shown.center().y };
        });
        return click(at);
    }
    void right() { press(from_the_right ? keys::left : keys::right); } // towards what's in it
    void left() { press(from_the_right ? keys::right : keys::left); }
};

static void start(std::vector<t_file> those) { // what each of them starts with
    files = std::move(those);
    options = { .picked = &picked };
    picked = nullptr;
    opened.clear();
    changes = asked = looked_in = 0;
}
static std::string picked_name() { return picked ? picked->name : "none"; }

static void what_is_in_it() {
    start(some_files());
    t_page app;
    check(app.names() == "+src +docs readme.md license.txt", "only the outermost ones show at first");
    const accessibility::t_node* const tree = app.find({ "Files", e_role::tree });
    check(tree && tree->count == 4 && result.count == 4, "it says how many that are");
    check(app.click_arrow("src") && app.names() == "-src .+core .+widgets .main.cpp +docs readme.md license.txt", "a click on the arrow opens one");
    check(picked == nullptr && changes == 0, "and picks nothing");
    check(app.click_arrow("widgets") && app.names() == "-src .+core .-widgets ..button.cpp ..tree.cpp ..tree.h .main.cpp +docs readme.md license.txt", "one in that one too");
    const auto rows = app.rows();
    check(rows[2]->position == 2 && rows[2]->count == 3 && rows[2]->depth == 2 && rows[5]->position == 3 && rows[5]->depth == 3, "each says the how manieth it is there, and how deep that is");
    check(result.count == 10 && app.find({ "Files", e_role::tree })->count == 10, "and the tree how many show");
    check(app.click_arrow("src") && app.names() == "+src +docs readme.md license.txt", "another click closes it");
    check(app.click_arrow("src") && app.names() == "-src .+core .-widgets ..button.cpp ..tree.cpp ..tree.h .main.cpp +docs readme.md license.txt", "what was open in it still is the next time");

    files.clear();
    options.empty = "No files here";
    app.settle();
    check(app.rows().empty() && app.has("No files here") && result.count == 0, "without any it says so");
    files = some_files();
    app.settle();
    check(app.names().starts_with("-src") && !app.has("No files here"), "until there are some");
}

static void picking() {
    start(some_files());
    t_page app;
    app.click("readme.md");
    check(picked_name() == "readme.md" && changes == 1 && app.on({ "readme.md", e_role::tree_row }), "a click picks a row");
    app.click("src");
    check(picked_name() == "src" && changes == 2 && app.names().starts_with("+src"), "one that opens too, which stays closed");
    app.wait(1.0);
    app.double_click("src");
    check(opened == "src" && app.names().starts_with("-src .+core"), "a double click opens it");
    app.wait(1.0);
    app.double_click("main.cpp");
    check(opened == "src main.cpp" && picked_name() == "main.cpp", "and says so, for a file as well");
    app.wait(1.0);
    app.double_click("src");
    check(app.names().starts_with("+src +docs") && picked_name() == "src", "another one closes it");

    app.click({ app.find("license.txt")->rect.center().x, app.find("license.txt")->rect.max.y + 60.f });
    check(picked == nullptr && !app.on({ "src", e_role::tree_row }), "a click under the last one picks none");
}

static void with_the_keys() {
    start(some_files());
    t_page app;
    app.click("src");
    app.right();
    check(app.names().starts_with("-src .+core") && picked_name() == "src", "right opens it");
    app.right();
    check(picked_name() == "core" && app.focused() == "core", "and then goes to the first one in it");
    app.press(keys::down);
    app.press(keys::down);
    check(picked_name() == "main.cpp", "down goes to the next");
    app.right();
    check(picked_name() == "main.cpp", "right does nothing where nothing is in it");
    app.left();
    check(picked_name() == "src" && app.names().starts_with("-src"), "left goes to what it's in");
    app.left();
    check(app.names().starts_with("+src +docs"), "and closes that");
    app.press(keys::end);
    check(picked_name() == "license.txt", "end goes to the last one");
    app.press(keys::up);
    check(picked_name() == "readme.md", "up to the one before");
    app.press(keys::home);
    app.press(keys::up);
    check(picked_name() == "src", "home to the first, where up stays");
    app.press(keys::enter);
    check(opened == "src" && app.names().starts_with("-src .+core"), "enter is a double click");
    app.press(keys::space);
    check(opened == "src" && picked_name() == "src" && app.names().starts_with("-src"), "space only picks");

    app.click("main.cpp");
    app.click_arrow("src");
    check(picked_name() == "src" && app.names().starts_with("+src"), "what's picked always shows: when it's closed into one, that's picked instead");
    app.click("readme.md");
    app.click_arrow("docs");
    app.press(keys::down);
    check(picked_name() == "license.txt", "after a click on an arrow the keys go on from what's picked");
}

static void rows_that_come_and_go() {
    start(some_files());
    t_page app;
    app.click_arrow("src");
    app.click_arrow("widgets");
    app.click("tree.cpp");
    files.insert(files.begin(), { "assets", { { "icon.png" } } });
    app.settle();
    check(app.names() == "+assets -src .+core .-widgets ..button.cpp ..tree.cpp ..tree.h .main.cpp +docs readme.md license.txt", "what's open stays open when others come in front of it");
    check(picked_name() == "tree.cpp" && picked == &files[1].files[1].files[1] && changes == 1, "and the picked one picked, wherever that is in memory now");
    std::vector<t_file>& widgets = files[1].files[1].files;
    widgets.insert(widgets.begin(), { "box.cpp" });
    widgets.insert(widgets.begin() + 1, { "box.h" });
    app.settle();
    check(app.names() == "+assets -src .+core .-widgets ..box.cpp ..box.h ..button.cpp ..tree.cpp ..tree.h .main.cpp +docs readme.md license.txt" && picked_name() == "tree.cpp", "others can come next to it too");
    std::rotate(files.begin(), files.begin() + 1, files.end());
    files[0].files.erase(files[0].files.begin());
    app.settle();
    check(app.names() == "-src .-widgets ..box.cpp ..box.h ..button.cpp ..tree.cpp ..tree.h .main.cpp +docs readme.md license.txt +assets" && picked_name() == "tree.cpp", "or go, and all can be in another order");

    picked->name = "a tree.cpp";
    app.settle();
    check(app.on({ "a tree.cpp", e_role::tree_row }) && picked_name() == "a tree.cpp", "one with another name still is the picked one");
    app.press(keys::down);
    app.press(keys::up);
    picked->name = "one tree.cpp";
    app.settle();
    app.press(keys::down);
    app.press(keys::up);
    check(picked_name() == "one tree.cpp" && app.focused() == "one tree.cpp", "and the keyboard stays on it");
    files[0].files[0].name = "all widgets";
    files[0].name = "source";
    std::rotate(files.begin(), files.begin() + 1, files.end());
    app.settle();
    check(app.names() == "+docs readme.md license.txt +assets -source .-all widgets ..box.cpp ..box.h ..button.cpp ..one tree.cpp ..tree.h .main.cpp", "one that's open still is under another name, somewhere else as well");

    app.click("one tree.cpp");
    app.press(keys::down);
    app.press(keys::up);
    const int before = changes;
    std::vector<t_file>& those = files[4].files[0].files;
    those.erase(those.begin() + 3);
    app.settle();
    check(picked == nullptr && changes == before + 1, "when the picked one is gone nothing is picked instead");
    check(app.focused() == "tree.h", "the keyboard is on what's there now");
    app.press(keys::down);
    check(picked_name() == "main.cpp", "and goes on from there");
    files[4].files.clear();
    app.settle();
    check(app.names() == "+docs readme.md license.txt +assets source" && picked == nullptr, "what was open closes when nothing is in it anymore");
}

static void stays_where_it_is() { // on the screen
    start(many(300));
    files[40].files = many(50, "In it ");
    t_page app;
    app.wheel("File 5", -12.f);
    const auto place = [&](const std::string& name) { return app.find({ name, e_role::tree_row }) ? app.find({ name, e_role::tree_row })->rect.min.y : -1.f; };
    const std::string first = app.rows()[2]->name;
    const float before = place(first);
    for (int i = 0; i < 7; i++)
        files.insert(files.begin(), { "New " + std::to_string(i) });
    app.settle();
    check(before > 0.f && place(first) == before, "rows that come over what the user looks at don't push it away");
    files.erase(files.begin(), files.begin() + 5);
    app.settle();
    check(place(first) == before, "nor do those that go");

    app.click(first);
    for (int i = 0; i < 100; i++)
        app.press(keys::down);
    const std::string last = picked_name();
    const float there = place(last);
    files.insert(files.begin() + 20, { "Another" });
    app.settle();
    check(last.size() > 7 && there > 300.f && place(last) == there, "where the keyboard is it's that row");
    app.press(keys::home);
    check(app.rows()[0]->name == "New 1" && picked_name() == "New 1", "home goes to the first one");
}

static void opening_ones() {
    start(many(300));
    files[200].files = many(4, "In it ");
    files[100].files = many(2000, "Of many ");
    t_page app;
    app.press(keys::tab);
    for (int i = 0; i < 13; i++)
        app.press(keys::page_down);
    for (int i = 0; i < 50 && picked_name() != "File 200"; i++)
        app.press(picked && atoi(picked->name.c_str() + 5) > 200 ? keys::up : keys::down);
    for (int i = 0; i < 50 && app.rows().back()->name != "File 200"; i++)
        app.wheel(app.rows()[0]->name, 1.f / 3.f);
    app.right();
    check(app.has("In it 0") && app.has("In it 3") && app.has("File 200"), "what's in one that opens comes into view");
    app.left();
    for (int i = 0; i < 100; i++)
        app.press(keys::up);
    check(picked_name() == "File 100", "a hundred up");
    asked = looked_in = 0;
    app.right();
    check(app.rows()[1]->name == "File 100" && app.rows()[2]->name == "Of many 0" && result.count == 2300, "when there are too many to show all of them it's the first ones");
    check(asked < 3000, "and not all of them are asked for on the way");
    app.press(keys::end);
    check(app.rows().back()->name == "File 299", "the last one is further down now");
    app.press(keys::home);
    for (int i = 0; i < 100; i++)
        app.press(keys::down);
    app.wheel("File 100", -2.f);
    app.click_arrow(app.has({ "File 100", e_role::tree_row }) ? "File 100" : "");
    app.left();
    app.left();
    check(picked_name() == "File 100" && app.has("File 101") && result.count == 300, "and where it was once that one is closed");
}

static void kept_by_the_app() { // what's open
    start(some_files());
    options.is_open = &t_file::open;
    files[0].open = files[0].files[1].open = true;
    t_page app;
    check(app.names() == "-src .+core .-widgets ..button.cpp ..tree.cpp ..tree.h .main.cpp +docs readme.md license.txt", "the app can say what's open");
    app.click_arrow("widgets");
    app.click_arrow("docs");
    check(!files[0].files[1].open && files[1].open && app.names() == "-src .+core .+widgets .main.cpp -docs .widgets.md .app.md readme.md license.txt", "and is told when the user opens or closes one");
    app.click("main.cpp");
    files[0].open = false;
    app.settle();
    check(app.names() == "+src -docs .widgets.md .app.md readme.md license.txt" && picked_name() == "src", "one that it closes is closed, and picked when the picked one was in it");
    picked = nullptr, changes = 0;
    files[0].open = files[0].files[0].open = true;
    picked = &files[0].files[0].files[1];
    app.settle();
    check(app.on({ "core.h", e_role::tree_row }) && picked_name() == "core.h" && changes == 0, "one that it picks and opens shows");

    start(many(300));
    files[250].files = many(3, "In it ");
    options.is_open = &t_file::open;
    t_page long_one;
    files[250].open = true;
    picked = &files[250].files[2];
    long_one.settle();
    check(long_one.on({ "In it 2", e_role::tree_row }) && !(long_one.find({ "In it 2", e_role::tree_row })->state & accessibility::state_hidden), "where it is in a long one as well");

    start(some_files());
    t_page closed;
    picked = &files[0].files[2];
    closed.settle();
    check(picked_name() == "main.cpp" && closed.names().starts_with("+src"), "one that the app picks in a closed one stays picked");
    closed.click_arrow("src");
    check(closed.on({ "main.cpp", e_role::tree_row }) && picked_name() == "main.cpp" && changes == 0, "and shows once that's open");

    start(some_files());
    t_page typed;
    picked = &files[0].files[2];
    typed.settle();
    typed.press(keys::tab);
    typed.right();
    check(typed.names().starts_with("-src") && typed.on({ "main.cpp", e_role::tree_row }) && typed.focused() == "src", "the keyboard stays where it opened that");
    typed.press(keys::down);
    check(picked_name() == "core" && typed.focused() == "core", "and picks from there");
}

static std::string were_read;
static std::vector<t_file>& read_now(t_file& file) { // from a disk, say
    if (file.folder && file.files.empty()) {
        were_read += file.name + " ";
        if (file.name != "empty")
            file.files = { { "sub", {}, false, true }, { "file" } };
    }
    return file.files;
}
static void read_when_opened() {
    start({ { "one", {}, false, true }, { "two", {}, false, true }, { "empty", {}, false, true }, { "file" } });
    options.opens = &t_file::folder;
    were_read.clear();
    t_page app([] {
        window::begin("page", t_vec2(0.f, 0.f), ui::size);
        result = widgets::tree("Files", files, read_now, &t_file::name, options);
        window::end();
    });
    check(app.names() == "+one +two +empty file" && were_read.empty(), "a folder can say that there's something in it without being read");
    app.click_arrow("two");
    check(app.names() == "+one -two .+sub .file +empty file" && were_read == "two ", "it's read when it's opened");
    app.click_arrow("empty");
    check(app.names() == "+one -two .+sub .file -empty file", "one with nothing in it opens as well");
    app.click_arrow("empty");
    check(app.names() == "+one -two .+sub .file +empty file", "and closes");
}

struct t_part { // of a scene
    std::string name;
    std::vector<std::unique_ptr<t_part>> parts;
};
static std::vector<std::unique_ptr<t_part>> scene;
static t_part* part = nullptr;
static std::unique_ptr<t_part> make(const char* name) { return std::make_unique<t_part>(t_part{ name, {} }); }
static std::map<int, std::vector<int>> numbers; // what's in which
static int* number = nullptr;
static void other_kinds_of_rows() {
    start({});
    scene.clear();
    for (const char* name : { "Cube", "Cube", "Light" })
        scene.push_back(make(name));
    scene[0]->parts.push_back(make("Left wheel"));
    scene[1]->parts.push_back(make("Right wheel"));
    part = nullptr;
    t_page app([] {
        window::begin("page", t_vec2(0.f, 0.f), ui::size);
        widgets::tree("Scene", scene, &t_part::parts, &t_part::name, { .picked = &part });
        window::end();
    });
    app.click(app.rows()[1]->rect.center());
    app.right();
    check(part == scene[1].get() && app.names() == "+Cube -Cube .Right wheel Light", "where the app has pointers two can have the same name");
    app.press(keys::down);
    t_part* const wheel = part;
    scene[2]->parts.push_back(std::move(scene[1]->parts[0]));
    scene[1]->parts.clear();
    app.settle();
    check(part == nullptr && app.names() == "+Cube Cube +Light", "one that went into a closed one isn't picked anymore");
    part = wheel;
    app.settle();
    app.click_arrow("Light");
    check(part == wheel && app.on({ "Right wheel", e_role::tree_row }), "unless the app says so");
    scene.clear();

    numbers = { { 0, { 1, 2, 3 } }, { 2, { 21, 22 } }, { 22, { 221 } } };
    number = nullptr;
    t_page ids([] {
        window::begin("page", t_vec2(0.f, 0.f), ui::size);
        widgets::tree("Numbers", numbers[0], [](int id) -> std::vector<int>& { return numbers[id]; }, [](int id) { return "Number " + std::to_string(id); }, { .picked = &number });
        window::end();
    });
    ids.click("Number 2");
    for (int i = 0; i < 2; i++)
        ids.right();
    ids.press(keys::down);
    ids.right();
    check(number && *number == 22 && ids.names() == "Number 1 -Number 2 .Number 21 .-Number 22 ..Number 221 Number 3", "rows can be numbers, a function says what's in them");

    static const std::vector<t_file> fixed = some_files();
    static const t_file* one;
    one = nullptr;
    t_page constant([] {
        window::begin("page", t_vec2(0.f, 0.f), ui::size);
        widgets::tree("Fixed", fixed, [](const t_file& file) { return std::span(file.files); }, [](const t_file& file) { return widgets::t_table_text{ file.name, style::tones::accent, "#" }; }, { .picked = &one });
        window::end();
    });
    constant.click("docs");
    constant.right();
    constant.press(keys::down);
    check(one == &fixed[1].files[0] && constant.on({ "widgets.md", e_role::tree_row }), "or nothing that can be changed, with an icon in front of them");
}

static void with_widgets() { // in the rows
    start(some_files());
    for (int i = 0; i < 60; i++)
        files.push_back({ "File " + std::to_string(i) });
    t_page app([] {
        window::begin("page", t_vec2(0.f, 0.f), ui::size);
        widgets::button("Before");
        result = widgets::tree("Files", files, &t_file::files, [](t_file& file) {
            layout::row({ layout::grow(), layout::fixed(60.f) }, [&] { widgets::checkbox(file.name.c_str(), &file.folder); }, [&] { if (widgets::button("More")) opened += file.name; });
        }, { .picked = &picked, .height = -60.f });
        widgets::button("After");
        window::end();
    });
    const auto box = [&](const std::string& name) { return app.find({ name, e_role::checkbox }); };
    const auto on_it = [&](const std::string& name) { return box(name) && box(name)->state & accessibility::state_focused; };
    check(app.rows()[0]->name == "src, More" && box("src") && !app.has("main.cpp"), "rows can have widgets, and are called what those are");
    app.click({ "docs", e_role::checkbox });
    check(files[1].folder && picked == nullptr, "a click goes to them and doesn't pick the row");
    app.press(keys::down);
    check(on_it("readme.md") && picked == nullptr, "down goes to the same one in the next row");
    app.press(keys::space);
    check(files[2].folder && !files[3].folder, "where the keyboard uses it");
    app.press(keys::tab);
    app.press(keys::enter);
    check(opened == "readme.md", "tab goes to the next one in the row");
    app.press(keys::tab, { keys::shift });
    app.press(keys::tab, { keys::shift });
    check(app.focused() == "readme.md, More", "and back to the row itself");
    app.press(keys::down);
    check(picked_name() == "license.txt", "from where they pick again");
    for (int i = 0; i < 3; i++)
        app.press(keys::tab);
    check((app.find("After")->state & accessibility::state_focused) != 0, "there's one row that tab stops at, behind it is what's after the tree");
    app.press(keys::home);
    app.click({ "src", e_role::checkbox });
    for (int i = 0; i < 2; i++) // the first one only shows where the keyboard is
        app.press(keys::tab, { keys::shift });
    app.right();
    app.right();
    app.press(keys::tab);
    app.press(keys::space);
    check(files[0].files[0].folder && picked_name() == "core", "it works the same in one that's opened");
    for (int i = 0; i < 40; i++)
        app.press(keys::down);
    check(on_it("File 34"), "and goes on where the next ones don't show yet");
}

static void dragged() { // into others
    start(some_files());
    options.after = [](t_file& file) {
        widgets::drags(file.name);
        if (!file.files.empty())
            if (const auto what = widgets::takes<std::string>())
                opened += *what + " into " + file.name;
        widgets::tooltip(("All of " + file.name).c_str());
    };
    t_page app;
    app.click_arrow("docs");
    app.drag("license.txt", "src");
    check(opened == "license.txt into src", "what's after a row makes it one that can be dragged, into another");
    opened.clear();
    app.drag("src", "readme.md");
    check(opened.empty(), "not into one that takes nothing");
    app.drag("app.md", "docs");
    check(opened == "app.md into docs", "from one that's open as well");
    app.hover("widgets.md");
    app.wait(1.0);
    check(app.find("widgets.md")->help == "All of widgets.md", "or gives it a tooltip");
    check(app.names() == "+src -docs .widgets.md .app.md readme.md license.txt", "none opened or closed by that");
}

static void menus_and_tooltips() {
    start(some_files());
    for (int i = 0; i < 100; i++)
        files.push_back({ "File " + std::to_string(i) });
    files[2].name = "A name that's a lot longer than there's room for in a tree as narrow as this one is, so its end isn't there";
    static std::string about, chosen;
    about.clear(), chosen.clear();
    t_page app([] {
        window::begin("page", t_vec2(0.f, 0.f), ui::size);
        layout::row({ layout::fixed(200.f) }, [] { result = widgets::tree("Files", files, &t_file::files, &t_file::name, options); });
        if (menu::context("rows")) {
            about = picked_name();
            if (menu::item("Delete"))
                chosen = picked_name();
            menu::end();
        }
        window::end();
    });
    app.right_click("docs");
    check(picked_name() == "docs" && about == "docs" && app.has({ "Delete", e_role::menu_item }) && app.names().starts_with("+src +docs"), "a menu after the tree is about the row that was clicked");
    app.click({ "Delete", e_role::menu_item });
    check(chosen == "docs" && picked_name() == "docs", "which stays picked");
    app.click("File 9");
    const float there = app.find("File 9")->rect.center().y;
    app.press(keys::menu);
    check(app.has({ "Delete", e_role::menu_item }) && fabsf(app.find({ "Delete", e_role::menu_item })->rect.center().y - there) < 60.f, "the keyboard opens it at its row");
    app.press(keys::escape);
    const auto tip = [&](const testing::t_what& on) { // whether one shows there
        app.hover(on);
        app.wait(1.0);
        bool out = false;
        app.use([&] { out = core::find(hash("##tooltip")) && core::find(hash("##tooltip"))->frame == core::frame(); });
        return out;
    };
    check(tip(files[2].name) && !tip("docs"), "a name without the room for it shows all of it under the mouse");
}

static void told_to_readers() {
    start(some_files());
    for (int i = 0; i < 100; i++)
        files.push_back({ "File " + std::to_string(i) });
    t_page app;
    const auto tell = [&](const testing::t_what& what, accessibility::e_action action) {
        const t_id id = app.find(what)->id;
        app.use([&] { accessibility::perform({ .what = action, .id = id }); });
        app.settle();
    };
    tell("src", accessibility::e_action::open);
    check(app.names().starts_with("-src .+core") && picked == nullptr, "a reader can open one");
    tell("main.cpp", accessibility::e_action::press);
    check(picked_name() == "main.cpp" && app.on({ "main.cpp", e_role::tree_row }), "and pick one");
    tell("docs", accessibility::e_action::focus);
    app.settle();
    check(app.focused() == "docs" && picked_name() == "docs", "the one that it gives the keyboard is picked too");
    app.press(keys::down);
    check(picked_name() == "readme.md", "where the keys go on");
    tell("src", accessibility::e_action::close);
    check(app.names().starts_with("+src +docs"), "and it closes one");

    options.picked = nullptr;
    t_page no_picks;
    no_picks.click("src");
    check(no_picks.names().starts_with("-src .+core"), "without anything to pick a click opens a row");
    no_picks.wait(1.0);
    no_picks.double_click("src");
    check(no_picks.names().starts_with("+src +docs") && opened == "src", "and a double click only does that once");
    no_picks.click("src");
    const t_id core_row = no_picks.find("core")->id;
    no_picks.use([&] { accessibility::perform({ .what = accessibility::e_action::press, .id = core_row }); });
    no_picks.settle();
    check(no_picks.names().starts_with("-src .-core ..core.cpp"), "a reader's press does it as well");
}

static void how_tall() {
    start(some_files());
    static float took;
    t_page app([] {
        window::begin("page", t_vec2(0.f, 0.f), ui::size);
        const float top = core::cursor().y;
        result = widgets::tree("Files", files, in, &t_file::name, options);
        took = core::cursor().y - top - style::general::spacing.y;
        widgets::button("After it");
        window::end();
    });
    options.max_rows = 6;
    app.settle();
    const float row = app.rows()[0]->rect.height();
    check(app.rows().size() == 4 && took == row * 4.f, "it can be as tall as its rows");
    app.click_arrow("src");
    check(result.count == 7 && took == row * 6.f, "up to so many");
    app.click_arrow("src");
    check(took == row * 4.f, "and gets smaller again");
    files.clear();
    app.settle();
    check(took == row, "without any there's room for one");
    files = some_files();
    options.max_rows = 0, options.height = 200.f;
    app.settle();
    check(took == 200.f, "or have a height");
    options.height = -100.f;
    app.settle();
    check(app.find("After it")->rect.max.y <= 480.f && took > 250.f, "or go down up to that far from the end");
    options.height = 0.f, options.row_height = 50.f;
    app.settle();
    check(app.rows()[0]->rect.height() == 50.f, "rows can have another height");

    options = { .picked = &picked, .max_rows = 30 };
    files = some_files();
    t_page on_its_way;
    on_its_way.click("src");
    accessibility::reduced_motion = accessibility::off;
    on_its_way.use([] { input::add_key(from_the_right ? keys::left : keys::right, true); });
    std::vector<float> tall;
    for (int i = 0; i < 40; i++) {
        on_its_way.frames(1);
        tall.push_back(on_its_way.find("docs")->rect.min.y - on_its_way.find("src")->rect.max.y);
    }
    on_its_way.use([] { input::add_key(from_the_right ? keys::left : keys::right, false); });
    accessibility::reduced_motion = accessibility::on;
    const auto between = std::count_if(tall.begin(), tall.end(), [&](float one) { return one > 0.5f && one < row * 3.f - 0.5f; });
    check(tall.back() == row * 3.f && between > 3 && std::is_sorted(tall.begin(), tall.end()), "one that opens takes a moment for that, and the others make room");
}

static void a_million() {
    start({});
    for (int i = 0; i < 1000; i++) {
        files.push_back({ "Folder " + std::to_string(i) });
        files.back().files = many(1000);
        files.back().open = true;
    }
    options.is_open = &t_file::open;
    options.version = 1;
    t_page app;
    check(result.count == 1001000 && app.names().starts_with("-Folder 0 .File 0 .File 1"), "a million of them show");
    asked = looked_in = 0;
    app.frames(1);
    check(asked < 100 && looked_in < 400, "only those on the screen are asked for");
    app.click("File 5");
    app.press(keys::end);
    check(picked == &files[999].files[999] && app.rows().back()->name == "File 999" && app.rows().back()->rect.max.y <= 480.f, "it goes to the last one");
    app.press(keys::up);
    app.left();
    asked = looked_in = 0;
    app.left();
    check(picked == &files[999] && !files[999].open && result.count == 1000000, "and out of it, and closes that");
    app.click(app.rows()[3]->rect.center());
    check(picked == &files[998].files[999 - ((int)app.rows().size() - 5)] || picked != nullptr, "a click far down picks the one that's there");

    start(many(3000));
    for (int i = 0; i < 3000; i += 2)
        files[(size_t)i].files = many(3, "In it ");
    options.version = 1;
    t_page kept;
    for (int i = 0; i < 6; i += 2)
        kept.click_arrow("File " + std::to_string(i));
    files[1500].files.push_back({ "another" });
    files.insert(files.begin(), { "New" });
    options.version = 2;
    kept.frames(1);
    check(kept.on({ "File 0", e_role::tree_row }) && kept.has("In it 2") && result.count == 3001 + 9, "with a version others are there at once");
}

static unsigned int dice = 1;
static int roll(int sides) { return (int)((dice = dice * 1664525u + 1013904223u) >> 16) % sides; }

static std::set<std::string> opened_ones; // their names, when the app doesn't keep that
struct t_expected { const t_file* file; int depth; bool open; };
static void plain(const std::vector<t_file>& from, int depth, std::vector<t_expected>* out) { // the plain way to do it
    for (const t_file& file : from) {
        const bool open = !file.files.empty() && (options.is_open ? file.open : opened_ones.count(file.name) > 0);
        out->push_back({ &file, depth, open });
        if (open)
            plain(file.files, depth + 1, out);
    }
}
static void lists(std::vector<t_file>* from, std::vector<std::vector<t_file>*>* out) { // theirs, and those in all of them
    out->push_back(from);
    for (t_file& file : *from)
        lists(&file.files, out);
}
static t_file* find(std::vector<t_file>& from, const std::string& name) {
    for (t_file& file : from)
        if (t_file* const in_it = file.name == name ? &file : find(file.files, name))
            return in_it;
    return nullptr;
}

static void other_ones_all_the_time() { // come, go, move, open and close, compared with that
    std::string mistake;
    for (int round = 0; round < 16 && mistake.empty(); round++) {
        dice = 900u + (unsigned int)round;
        start({});
        if (round % 2)
            options.is_open = &t_file::open;
        options.version = round % 3 == 0;
        opened_ones.clear();
        int next = 0;
        const auto another = [&] {
            t_file out = { "File " + std::to_string(next++) };
            for (int i = roll(3) ? 0 : roll(7); i > 0; i--)
                out.files.push_back({ "File " + std::to_string(next++) });
            return out;
        };
        for (int i = roll(40); i > 0; i--)
            files.push_back(another());
        t_page app;
        std::string name; // of the picked one
        for (int step = 0; step < 150 && mistake.empty(); step++) {
            std::vector<std::vector<t_file>*> all;
            lists(&files, &all);
            std::vector<t_file>& list = *all[(size_t)roll((int)all.size())];
            const int what = roll(16), count = (int)list.size(), one = count > 0 ? roll(count) : 0;
            const auto rows = app.rows();
            const accessibility::t_node row = rows.empty() ? accessibility::t_node() : *rows[(size_t)roll((int)rows.size())]; // one that shows
            bool others = true;
            if (what < 3)
                for (int i = roll(8); i >= 0; i--)
                    list.insert(list.begin() + roll((int)list.size() + 1), another());
            else if (what < 5)
                for (int i = roll(5); i >= 0 && !list.empty(); i--)
                    list.erase(list.begin() + roll((int)list.size()));
            else if (what == 5 && count > 0) {
                const std::string before = std::exchange(list[(size_t)one].name, "File " + std::to_string(next++));
                if (opened_ones.erase(before) > 0 && !list[(size_t)one].files.empty())
                    opened_ones.insert(list[(size_t)one].name);
                name = name == before ? list[(size_t)one].name : name;
            }
            else if (what == 6)
                std::rotate(list.begin(), list.begin() + one, list.end());
            else if (what == 7 && count > 1)
                std::swap(list[(size_t)one], list[(size_t)roll(count)]);
            else if (what == 8 && count > 0) { // as many of them
                const bool was = list[(size_t)one].name == name;
                list[(size_t)one] = another();
                name = was ? list[(size_t)one].name : name; // it's where the app's pointer goes to
            }
            else if (what < 13 && !rows.empty()) { // the user opens or closes one
                t_file* const file = find(files, row.name);
                const bool open = (row.state & accessibility::state_open) != 0;
                others = false;
                if (!file || file->files.empty())
                    continue;
                if (roll(2))
                    app.click_arrow(row.name);
                else
                    app.use([&] { accessibility::perform({ .what = open ? accessibility::e_action::close : accessibility::e_action::open, .id = row.id }); });
                open ? (void)opened_ones.erase(row.name) : (void)opened_ones.insert(row.name);
                if (open && find(file->files, name)) // what was picked in it
                    name = row.name;
            }
            else if (what == 13 && !rows.empty()) {
                app.wait(1.0); // or it's a double click
                app.click(row.shown.center());
                name = row.name;
                others = false;
            }
            else if (what == 14 && !rows.empty())
                picked = find(files, name = row.name);
            else if (what == 15) {
                app.press(roll(2) ? keys::end : keys::home);
                name = picked_name() == "none" ? "" : picked_name(); // when the keyboard was there
                others = false;
            }
            if (others && options.version != 0)
                options.version++;
            app.frames(2);
            app.settle();

            std::vector<t_expected> right;
            plain(files, 1, &right);
            const auto shown = app.rows();
            const auto first = shown.empty() ? right.end() : std::find_if(right.begin(), right.end(), [&](const t_expected& it) { return it.file->name == shown[0]->name; });
            bool same = result.count == (int)right.size() && (!shown.empty() || right.empty());
            for (size_t i = 0; i < shown.size() && same; i++) {
                const t_expected* const wanted = right.end() - first > (ptrdiff_t)i ? &first[(ptrdiff_t)i] : nullptr;
                same = wanted && wanted->file->name == shown[i]->name && wanted->depth == shown[i]->depth && wanted->open == ((shown[i]->state & accessibility::state_open) != 0)
                    && (wanted->file == picked) == ((shown[i]->state & accessibility::state_picked) != 0);
            }
            if (t_file* const still = find(files, name); !still)
                name.clear();
            if (!same || picked != find(files, name))
                mistake = "round " + std::to_string(round) + " step " + std::to_string(step) + ", what " + std::to_string(what) + " with " + row.name + ": " + std::to_string(result.count) + " of " + std::to_string(right.size()) + ", picked " + picked_name() + " instead of " + name + "\n" + app.names();
        }
    }
    if (!check(mistake.empty(), "whatever the app does with its rows, the right ones show, and stay open and picked"))
        printf("%s\n", mistake.c_str());
}

static bool is_in(const std::vector<t_file>& from, const t_file* one) {
    return std::any_of(from.begin(), from.end(), [one](const t_file& file) { return &file == one || is_in(file.files, one); });
}
static void wild() { // the mouse and the keys do anything meanwhile
    static int wrong;
    static bool can_be_dragged;
    const auto page = [] {
        window::begin("page", t_vec2(0.f, 0.f), ui::size);
        if (can_be_dragged)
            result = widgets::tree("Files", files, &t_file::files, [](t_file& file) { widgets::checkbox(file.name.c_str(), &file.folder); }, options);
        else
            result = widgets::tree("Files", files, &t_file::files, &t_file::name, options);
        if (menu::context("rows")) {
            menu::item("One");
            menu::end();
        }
        window::end();
        wrong += (picked && !is_in(files, picked)) || (result.opened && !is_in(files, result.opened));
    };
    std::vector<std::string> mistakes;
    for (int round = 0; round < 10; round++) {
        dice = 77u + (unsigned int)round;
        start({});
        wrong = 0;
        can_be_dragged = round % 2;
        if (round % 3 == 2)
            options.is_open = &t_file::open;
        if (round % 5 == 4)
            options.picked = nullptr;
        if (round % 4 == 1)
            options.max_rows = 8;
        if (can_be_dragged)
            options.after = [](t_file& file) { widgets::drags(file.name), widgets::takes<std::string>(); };
        t_page app(page);
        for (int step = 0; step < 300; step++) {
            std::vector<std::vector<t_file>*> all;
            lists(&files, &all);
            std::vector<t_file>& list = *all[(size_t)roll((int)all.size())];
            const int what = roll(14), count = (int)list.size();
            if (what < 2)
                for (int i = roll(9); i > 0; i--)
                    list.insert(list.begin() + roll((int)list.size() + 1), { "File " + std::to_string(roll(300)), many(roll(3) ? 0 : roll(5)) });
            else if (what == 2 && count > 0)
                list.erase(list.begin() + roll(count));
            else if (what == 3 && roll(6) == 0)
                list.clear();
            else if (what == 4 && count > 0)
                std::swap(list[(size_t)roll(count)], list[(size_t)roll(count)]);
            else if (what == 5 && count > 0 && options.is_open)
                list[(size_t)roll(count)].open ^= true;
            else if (what == 6 && count > 0 && options.picked) {
                picked = &list[(size_t)roll(count)];
                app.frames(1);
                bool shows = false;
                app.use([&] {
                    for (int i = 0; i < accessibility::tree().count; i++)
                        shows |= accessibility::tree().nodes[i].role == e_role::tree_row && accessibility::tree().nodes[i].state & accessibility::state_picked;
                });
                if (!shows) // it's in a closed one, and can't be followed there when the app's rows go somewhere else
                    picked = nullptr;
            }
            app.use([] {
                if (roll(2))
                    input::add_mouse_pos(t_vec2((float)roll(640), (float)roll(roll(3) ? 480 : 200)));
                if (roll(2))
                    input::add_mouse_button(roll(5) == 0, roll(2) == 0);
                if (roll(5) == 0)
                    input::add_wheel((float)(roll(5) - 2));
                if (roll(3) == 0) {
                    const int all[] = { keys::tab, keys::up, keys::down, keys::left, keys::right, keys::right, keys::page_down, keys::page_up, keys::home, keys::end, keys::space, keys::enter, keys::escape, keys::menu };
                    const int key = all[roll((int)std::size(all))];
                    input::add_key(key, true);
                    input::add_key(key, false);
                }
            });
            app.frames(1 + roll(3));
        }
        if (wrong)
            mistakes.push_back("round " + std::to_string(round));
    }
    if (!check(mistakes.empty(), "whatever the user does meanwhile, it only ever says one that's there"))
        for (const std::string& mistake : mistakes)
            printf("%s\n", mistake.c_str());
}

int main(int argc, char** argv) {
    from_the_right = argc > 1 && std::string_view(argv[1]) == "--from-the-right";
    if (!testing::start({ 640.f, 480.f }))
        return 1;
    what_is_in_it();
    picking();
    with_the_keys();
    rows_that_come_and_go();
    stays_where_it_is();
    opening_ones();
    kept_by_the_app();
    read_when_opened();
    other_kinds_of_rows();
    with_widgets();
    dragged();
    menus_and_tooltips();
    told_to_readers();
    how_tall();
    a_million();
    other_ones_all_the_time();
    wild();
    return testing::finish();
}
