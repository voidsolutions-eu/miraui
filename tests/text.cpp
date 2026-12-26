#include <ui/testing/testing.h>
#include <algorithm>
#include <cstring>

// what a text box has besides typing: the menu of a right click, the middle button that types what's selected on linux, and dragging what's
// selected. typing itself is in checks.cpp

using namespace mira;
using testing::check;
using accessibility::e_role;

static bool from_the_right = false;

struct t_page : testing::t_app {
    t_page(void (*page)()) : t_app(page) {
        use([] {
            ui::right_to_left = from_the_right;
            platform::set_clipboard("");
            platform::set_selected("");
        });
        settle();
    }
    std::string clipboard() {
        std::string out;
        use([&] { out = platform::clipboard(); });
        return out;
    }
    std::string selected() {
        std::string out;
        use([&] { out = platform::selected(); });
        return out;
    }
    void copies(const std::string& text) { use([&] { platform::set_clipboard(text); }); }
    bool typing() {
        bool out = false;
        use([&] { out = core::typing(); });
        return out;
    }
    t_vec2 middle_of(const testing::t_what& what) {
        const accessibility::t_node* const node = find(what);
        return node ? node->shown.center() : t_vec2(-1.f, -1.f);
    }
    t_vec2 before(const char* box, const std::string& text, int letter, int line = 0) { // where the cursor is then. text: its line, the box has no label
        const t_rect rect = find(box)->rect;
        t_vec2 at;
        use([&] { at = rect.min + style::frame::size_padding + t_vec2(render::text::size(text.data(), text.data() + letter).x, core::font_size() * (line + 0.5f)); });
        return at;
    }
    t_vec2 behind(const char* box) { // all of its text
        const t_rect rect = find(box)->rect;
        return t_vec2(rect.max.x - 4.f, rect.center().y);
    }
    void select(const char* box, int from, int to) { // with the keyboard
        click(box);
        press(keys::home, { keys::control });
        for (int i = 0; i < to; i++)
            i < from ? press(keys::right) : press(keys::right, { keys::shift });
    }
    void take(t_vec2 from, t_vec2 to) { // with the mouse, it's still held then
        use([&] { input::add_mouse_pos(from); });
        frames(2);
        use([] { input::add_mouse_button(input::left, true); });
        frames();
        for (float way : { 0.1f, 0.5f, 1.f, 1.f }) {
            use([&] { input::add_mouse_pos(lerp(from, to, way)); });
            frames();
        }
    }
    void let_go() {
        use([] { input::add_mouse_button(input::left, false); });
        settle();
    }
    bool selects(const char* box, int from, int to) { return find(box)->anchor == from && find(box)->cursor == to; }
    std::string menu() { // what's in the open one, "-" in front of what can't be picked
        std::string out, all = everything();
        for (size_t at = 0, end; at < all.size(); at = end + 1) {
            end = smaller(all.find('\n', at), all.size());
            const std::string line = all.substr(at, end - at);
            if (const size_t item = line.find("menu item \""); item != std::string::npos)
                out += (out.empty() ? "" : ", ") + std::string(line.find("disabled") != std::string::npos ? "-" : "") + line.substr(item + 11, line.find('"', item + 11) - item - 11);
        }
        return out;
    }
};

static std::string name, notes, secret, fixed;
static float number;
static bool own_menu, off;
static int stars;

static void boxes() {
    window::begin("page", t_vec2(0.f, 0.f), ui::size);
    const widgets::disabled all(off);
    widgets::text_box("Name", &name);
    widgets::text_area("Notes", &notes, 3);
    if (own_menu && menu::context()) {
        if (menu::item("Star"))
            stars++;
        menu::separator();
        widgets::text_items();
        menu::end();
    }
    widgets::text_box("Secret", &secret, { .password = true });
    widgets::text_box("Fixed", &fixed, { .read_only = true });
    widgets::number("Number", &number);
    if (widgets::button("Edit"))
        menu::open("edit");
    if (menu::begin("edit")) {
        widgets::text_items();
        menu::end();
    }
    window::end();
}

static void start(const std::string& with = "") {
    name = with;
    notes = secret = fixed = "";
    number = 0.f;
    own_menu = off = false;
    stars = 0;
}

static void menus() {
    start("one two");
    t_page app(boxes);
    app.right_click("Name");
    check(app.menu() == "-Undo, -Redo, -Cut, -Copy, Paste, -Delete, Select all" && !app.typing(), ("a right click on a text box opens a menu: " + app.menu()).c_str());
    app.press(keys::escape);
    check(app.menu().empty() && app.typing(), "escape closes it, and it's typed into then");
    app.type("!");
    check(name.size() == 8 && name.find('!') != std::string::npos, ("nothing was selected by it: " + name).c_str());

    app.copies("three");
    app.right_click("Name");
    app.click("Select all");
    check(app.menu().empty() && app.typing() && app.find("Name")->cursor == 8 && app.find("Name")->anchor == 0, "what's picked closes it, the keyboard is back in the text");
    app.right_click("Name");
    check(app.menu() == "Undo, -Redo, Cut, Copy, Paste, Delete, Select all" && app.find("Name")->anchor == 0, ("a right click on what's selected is about that: " + app.menu()).c_str());
    app.click("Copy");
    check(app.clipboard() == name && app.find("Name")->cursor != app.find("Name")->anchor, "copy, it's still selected");
    app.right_click("Name");
    app.click("Cut");
    check(name.empty() && app.clipboard().size() == 8, "cut");
    app.right_click("Name");
    app.click("Paste");
    app.type("?");
    check(name.size() == 9 && name.ends_with('?'), ("paste, typing goes on after it: " + name).c_str());
    app.right_click("Name");
    app.click("Undo");
    check(name.size() == 8, "undo takes back what was typed");
    app.right_click("Name");
    check(app.menu().starts_with("Undo, Redo, "), "it can be done again then");
    app.click("Redo");
    check(name.size() == 9, "redo");
    app.press("Ctrl+A");
    app.right_click("Name");
    app.click(testing::t_what("Delete"));
    check(name.empty() && app.clipboard().size() == 8, "delete, the clipboard stays as it is");
    app.right_click("Name");
    check(app.menu() == "Undo, -Redo, -Cut, -Copy, Paste, -Delete, -Select all", "there's nothing to select anymore");
    app.click(t_vec2(790.f, 590.f));
    check(app.menu().empty() && app.typing(), "a click somewhere else closes it, typing goes on");
    app.click(t_vec2(790.f, 590.f));
    check(!app.typing(), "the next one ends it");
}

static void with_the_keyboard() {
    start("one two three");
    t_page app(boxes);
    app.click("Name");
    app.press("Home");
    app.press(keys::right, { keys::control, keys::shift });
    app.press(keys::menu);
    const accessibility::t_node* const menu = app.find({ "", e_role::menu }), * const box = app.find("Name");
    check(menu && box && menu->rect.min.y >= box->rect.min.y && menu->rect.min.y <= box->rect.max.y + 8.f, "the menu key opens it at the cursor");
    check(menu && box && (from_the_right ? menu->rect.max.x < box->rect.max.x - 10.f || menu->rect.min.x >= box->rect.min.x : menu->rect.min.x > box->rect.min.x + 10.f && menu->rect.min.x < box->rect.center().x), "where that is in the text");
    app.press("Down");
    app.press("Enter");
    check(app.menu().empty() && !app.clipboard().empty() && app.typing(), "the arrows go through it and enter picks one");
    app.press(keys::f1 + 9, { keys::shift });
    check(!app.menu().empty(), "shift+f10 as well");
    const int cursor = app.find("Name")->cursor;
    app.press(keys::escape);
    check(app.menu().empty() && app.typing() && app.find("Name")->cursor == cursor, "after escape everything is where it was");
    app.type("x");
    check(name.starts_with("x"), ("what was selected still is, it's typed over: " + name).c_str());
}

static void kinds_of_boxes() {
    start();
    secret = "word", fixed = "as it is", notes = "first\nsecond";
    t_page app(boxes);
    app.press("Tab");
    app.press("Tab");
    app.press("Tab");
    app.press(keys::menu);
    check(app.menu() == "-Undo, -Redo, -Cut, -Copy, Paste, Delete, Select all", ("a password can't be copied: " + app.menu()).c_str());
    app.copies("other");
    app.click("Paste");
    check(secret == "other", "only pasted");
    app.press("Enter");
    app.press("Tab");
    app.press(keys::menu);
    check(app.menu() == "Copy, Select all", ("one that can't be changed only has what's possible: " + app.menu()).c_str());
    app.click("Copy");
    check(app.clipboard() == "as it is", "that can be copied");

    app.copies("12.5");
    app.click("Number");
    app.press("Ctrl+A");
    app.right_click("Number");
    app.click("Paste");
    check(app.value("Number") == "12.5" && app.typing() && number == 0.f, ("a number is typed into like a text: " + app.value("Number")).c_str());
    app.right_click("Number");
    app.click("Undo");
    check(app.value("Number") == "0", "and what was typed can be taken back");
    app.press("Ctrl+Y");
    app.press("Enter");
    check(number == 12.5f, "enter makes it the value");

    app.copies("a\nb");
    app.right_click("Notes");
    app.click("Paste");
    check(notes.size() == 15 && notes.find("a\nb") != std::string::npos, "in several lines");
    off = true;
    app.click(app.middle_of("Name"), input::right);
    check(app.menu().empty(), "one that's disabled has none");
}

static void of_the_app() {
    start();
    own_menu = true;
    notes = "text";
    t_page app(boxes);
    app.right_click("Notes");
    check(app.menu() == "Star, -Undo, -Redo, -Cut, -Copy, Paste, -Delete, Select all", ("the app's menu comes instead, with the same in it: " + app.menu()).c_str());
    app.click("Select all");
    check(app.typing() && app.find("Notes")->anchor == 0 && app.find("Notes")->cursor == 4, "that works there too");
    app.press(keys::menu);
    check(app.menu().starts_with("Star, -Undo, -Redo, Cut"), "also with the keyboard");
    app.press("Enter");
    check(stars == 1 && app.typing(), "and so do the app's own");
    app.right_click("Name");
    check(app.menu().starts_with("-Undo"), "the other boxes have theirs");
    app.press(keys::escape);

    app.click("Notes");
    app.press("Ctrl+A");
    app.click("Edit");
    check(app.menu() == "-Undo, -Redo, Cut, Copy, Paste, Delete, Select all", ("a menu of the window is about the box that was typed into: " + app.menu()).c_str());
    app.click("Cut");
    check(notes.empty() && app.clipboard() == "text" && app.typing(), "and goes back there");
}

static void with_dialogs() {
    static std::string inside;
    static bool answered;
    inside = "inside", answered = false;
    start("one two");
    t_page app([] {
        boxes();
        if (input::shortcut("Ctrl+S"))
            dialog::open("Save it?");
        if (dialog::begin("Save it?")) {
            widgets::text_box("As", &inside);
            if (widgets::button("Yes")) {
                answered = true;
                dialog::close();
            }
            dialog::end();
        }
    });
    app.click("Name");
    app.press("End");
    app.press(keys::left, { keys::control, keys::shift });
    const int cursor = app.find("Name")->cursor, anchor = app.find("Name")->anchor;
    app.press("Ctrl+S");
    check(app.has("Save it?") && cursor != anchor, "a dialog that's opened while something is typed");
    app.right_click("As");
    app.click("Select all");
    app.right_click("As");
    app.click("Cut");
    check(inside.empty() && app.clipboard() == "inside" && app.typing() && app.has("Save it?"), "a text box in it has its menu as well");
    app.click("Yes");
    check(answered && !app.has("Save it?") && app.typing(), "typing goes on where it was when it closes");
    check(app.find("Name")->cursor == cursor && app.find("Name")->anchor == anchor, "with the same selected");
    app.click("Number");
    app.press("Ctrl+A");
    app.type("7");
    app.press("Ctrl+S");
    check(number == 7.f && app.has("Save it?"), "a number is taken before that");
    app.press(keys::escape);
    app.type("8");
    app.press("Enter");
    check(number != 7.f && app.typing(), "and typed into again after it");

    app.right_click("Name");
    app.press(keys::escape);
    app.click(app.middle_of("Name"), input::right);
    app.click(app.middle_of("Notes"), input::right);
    if (app.menu().empty()) // the first click only closed the other one
        app.click(app.middle_of("Notes"), input::right);
    app.copies("there");
    app.click("Paste");
    check(notes == "there" && name == "one two", "a right click on another box is about that one");
}

static void in_a_table() {
    struct t_row { std::string number, name; };
    static std::vector<t_row> rows;
    static int picked;
    rows = { { "one", "first" }, { "two", "second" }, { "three", "third" } };
    picked = -1;
    start();
    t_page app([] {
        window::begin("page", t_vec2(0.f, 0.f), ui::size);
        widgets::table("Files", rows, {
            { "Number", &t_row::number, { .width = layout::fixed(200.f) } },
            { "Name", [](t_row& row) { widgets::text_box("##name", &row.name, { .width = 150.f }); }, { .width = layout::fixed(200.f) } } }, { .picked = &picked });
        if (menu::context("rows")) {
            menu::item("Open");
            menu::end();
        }
        window::end();
    });
    app.click(app.middle_of("two"), input::right);
    check(app.menu() == "Open" && picked == 1, ("a right click on a row opens the row's menu: " + app.menu()).c_str());
    app.press(keys::escape);
    const t_rect row = app.find("two")->shown, columns = app.find("Name")->shown;
    app.click(t_vec2(columns.center().x, row.center().y), input::right);
    check(app.menu().starts_with("-Undo, -Redo, "), ("one on a text box in it opens that one's: " + app.menu()).c_str());
    app.click("Select all");
    app.type("new");
    check(rows[1].name == "new", "and is about its text");
}

static void middle_button() {
    start("one two three");
    t_page app(boxes);
    app.double_click("Name");
    const std::string word = app.selected();
    check(!word.empty() && name.find(word) != std::string::npos && app.clipboard().empty(), ("a word that's selected with the mouse is there for the middle button: " + word).c_str());
    app.click(app.middle_of("Notes"), input::middle);
    check(notes == word && app.typing(), "which types it where it's clicked");
    app.type(".");
    check(notes == word + ".", "typing goes on there");
    app.press("Ctrl+Z");
    app.press("Ctrl+Z");
    check(notes.empty(), "it can be taken back");
    app.click("Name");
    app.press("Home");
    app.press(keys::right, { keys::shift });
    app.press(keys::right, { keys::shift });
    check(app.selected() == "on", "so is what's selected with the keys");
    app.click(t_vec2(790.f, 590.f));
    app.press("Tab");
    check(app.selected() == "on", "but not what tab selects");
    secret = "word";
    app.click("Secret");
    app.press("Ctrl+A");
    check(app.selected() == "on", "and never a password");
    fixed = "as it is";
    app.click(app.middle_of("Fixed"), input::middle);
    check(fixed == "as it is", "what can't be changed stays as it is");
    app.use([] { platform::set_selected(""); });
    app.press(keys::escape);
    app.click(app.middle_of("Name"), input::middle);
    check(!app.typing() && name == "one two three", "without anything selected it does nothing");
}

static void in_markdown() {
    static std::string opened;
    opened.clear();
    t_page app([] {
        window::begin("page", t_vec2(0.f, 0.f), ui::size);
        opened += widgets::markdown("##text", "Some words and [a link](https://example.com/page) in them.\n\nMore of them.", { .opens_links = false });
        window::end();
    });
    app.right_click(testing::t_what("a link", e_role::link));
    check(app.menu() == "Copy the link, -Copy, Select all" && opened.empty(), ("a link in a text: " + app.menu()).c_str());
    app.click("Copy the link");
    check(app.clipboard() == "https://example.com/page" && opened.empty(), "its address is copied");
    const accessibility::t_node* const text = app.find("More of them.");
    app.click(text->shown.center(), input::right);
    check(app.menu() == "-Copy, Select all", ("next to one it's about the text: " + app.menu()).c_str());
    app.click("Select all");
    const std::string all = "Some words and a link in them.\n\nMore of them.";
    check(app.selected() == all, "all of it is selected");
    app.click(app.middle_of("More of them."), input::right);
    app.click("Copy");
    check(app.clipboard() == all, "and copied");
    app.click(t_vec2(790.f, 590.f));
    app.press("Tab");
    app.press(keys::menu);
    check(app.menu().starts_with("Copy the link"), "the menu key is about the link that the keyboard is on");
}

static std::string one, two, digits, lines, taken;

static void to_and_from() {
    window::begin("page", t_vec2(0.f, 0.f), ui::size);
    widgets::text_box("##one", &one, { .hint = "One" });
    widgets::text_box("##two", &two, { .hint = "Two" });
    widgets::text_box("##digits", &digits, { .hint = "Digits", .allow = [](unsigned int c) { return c >= '0' && c <= '9'; } });
    widgets::text_box("##fixed", &fixed, { .hint = "Fixed", .read_only = true });
    widgets::text_box("##secret", &secret, { .hint = "Secret", .password = true });
    widgets::text_area("##lines", &lines, 4, { .hint = "Lines" });
    widgets::button("Tag");
    widgets::drags("tagged");
    widgets::button("Bin");
    if (const auto text = widgets::takes<std::string>())
        taken = *text;
    window::end();
}

static void dragged() {
    one = "one two three", two = "in here", digits = "1", fixed = "as it is", secret = "word", lines = "first\nsecond\nthird", taken = "";
    t_page app(to_and_from);
    const auto carry = [&](t_vec2 from, t_vec2 to) {
        app.take(from, to);
        app.let_go();
    };
    const auto on = [&](const char* box, const std::string& text, int letter) { return (app.before(box, text, letter) + app.before(box, text, letter + 1)) * 0.5f; };

    app.select("One", 4, 8);
    app.take(on("One", one, 5), app.before("One", one, 0));
    check(one == "one two three" && app.selects("One", 4, 8), "what's selected goes along with the mouse, nothing is somewhere else yet");
    app.let_go();
    check(one == "two one three" && app.selects("One", 0, 4) && app.typing(), ("let go it's there, and still selected: " + one).c_str());
    app.press("Ctrl+Z");
    check(one == "one two three" && app.selects("One", 4, 8), "that's one step, it can be taken back");
    app.select("One", 0, 4);
    carry(on("One", one, 1), app.before("One", one, 13));
    check(one == "two threeone " && app.selects("One", 9, 13), ("to the end: " + one).c_str());
    app.press("Ctrl+Z");
    app.select("One", 4, 8);
    carry(on("One", one, 5), on("One", one, 6));
    check(one == "one two three" && app.selects("One", 4, 8), "on itself nothing happens");
    app.click(on("One", one, 6) - t_vec2(2.f, 0.f));
    check(app.selects("One", 6, 6), "neither does it when it's only clicked, but for the cursor that goes there");

    app.select("One", 4, 8);
    app.use([] { input::add_key(keys::control, true); });
    carry(on("One", one, 5), app.before("One", one, 0));
    app.use([] { input::add_key(keys::control, false); });
    app.settle();
    check(one == "two one two three" && app.selects("One", 0, 4), ("with ctrl it's there twice: " + one).c_str());
    app.press("Ctrl+Z");

    app.select("One", 4, 8);
    app.take(on("One", one, 5), app.before("Two", two, 3));
    bool shows = false;
    const t_vec2 there = app.before("Two", two, 3);
    app.use([&] {
        for (const t_drawlist* const list : core::draw_data()->lists)
            for (const t_vertex& v : list->vertices)
                shows |= fabsf(v.pos.x - there.x) < 1.5f && fabsf(v.pos.y - there.y) < 12.f && v.color == t_rgba(style::themes::active.text_box.cursor);
    });
    check(shows, "a line shows where it would go");
    app.let_go();
    check(one == "one three" && two == "in two here" && app.selects("Two", 3, 7) && app.typing(), ("it goes from one box to another: " + one + ", " + two).c_str());
    app.press("Ctrl+Z");
    app.click("One");
    app.press("Ctrl+Z");
    check(one == "one two three" && two == "in here", "each of them can take that back");

    app.select("One", 4, 8);
    app.take(on("One", one, 5), app.before("Two", two, 3));
    app.press(keys::escape);
    app.let_go();
    check(one == "one two three" && two == "in here", "escape and it stays where it was");
    app.select("One", 4, 8);
    carry(on("One", one, 5), app.behind("Digits"));
    check(one == "one two three" && digits == "1", "a box takes only what can be typed there");
    one = "a 23";
    app.select("One", 0, 4);
    carry(on("One", one, 1), app.behind("Digits"));
    check(one == "a 23" && digits == "123", ("when that isn't all of it the other one keeps it: " + digits).c_str());
    app.select("Fixed", 0, 5);
    carry(on("Fixed", fixed, 1), app.before("Two", two, 0));
    check(fixed == "as it is" && two == "as itin here", ("of one that can't be changed there's a copy: " + two).c_str());
    app.select("One", 0, 1);
    carry(on("One", one, 0), app.before("Fixed", fixed, 0));
    check(one == "a 23" && fixed == "as it is", "and nothing goes into it");
    two = "in here";
    app.select("Secret", 0, 4);
    carry(app.find("Secret")->rect.min + style::frame::size_padding + t_vec2(6.f, 6.f), app.before("Two", two, 0));
    check(secret == "word" && two == "in here", "a password stays where it is");

    app.select("Lines", 6, 13);
    carry(app.before("Lines", "second", 1, 1) + t_vec2(3.f, 0.f), app.before("Lines", "first", 0));
    check(lines == "second\nfirst\nthird", ("whole lines go somewhere else: " + lines).c_str());
    app.select("Lines", 0, 13);
    carry(app.before("Lines", "second", 1) + t_vec2(3.f, 0.f), app.before("One", one, 4));
    check(lines == "third" && one == "a 23second first ", ("into a box with one line: " + one).c_str());
    app.select("One", 0, 4);
    carry(on("One", one, 1), app.find("Bin")->shown.center());
    check(taken == "a 23" && one == "a 23second first ", "and to whatever of the app takes a text");
    app.drag("Tag", "Two", { 0.99f, 0.5f });
    check(two == "in heretagged" && app.selects("Two", 7, 13), ("what widgets::drags() has goes into a box as well: " + two).c_str());

    one = "one two three";
    app.select("One", 4, 8);
    app.take(on("One", one, 5), app.before("Lines", "third", 0));
    one = "something else";
    app.let_go();
    check(one == "something else" && lines == "two third", ("what the app has put there meanwhile stays: " + lines).c_str());
}

static void dragged_further() {
    static std::string own;
    one = "one two", two = "", taken = "", own = "", lines = "";
    for (int i = 0; i < 40; i++)
        lines += std::to_string(i) + "\n";
    t_page app([] {
        window::begin("page", t_vec2(0.f, 0.f), ui::size);
        widgets::text_box("##one", &one, { .hint = "One" });
        widgets::text_area("##lines", &lines, 4, { .hint = "Lines" });
        widgets::text_area("##two", &two, 1, { .hint = "Two", .max_lines = 5 });
        widgets::text_box("##own", &own, { .hint = "Own" });
        if (const auto text = widgets::takes<std::string>())
            taken = *text;
        const widgets::disabled off;
        widgets::text_box("##off", &fixed, { .hint = "Off" });
        window::end();
    });
    const auto from = [&] { return app.before("One", one, 5) + t_vec2(3.f, 0.f); };
    app.select("One", 4, 7);
    const t_rect area = app.find("Lines")->rect;
    app.take(from(), t_vec2(area.min.x + 30.f, area.max.y - 3.f));
    app.wait(0.5f);
    app.let_go();
    const size_t at = lines.find("two");
    check(one == "one " && at != std::string::npos && std::count(lines.begin(), lines.begin() + at, '\n') > 6, "an area scrolls while it's held at its edge");
    app.press("Ctrl+Z");
    one = "one two", fixed = "";
    app.select("One", 4, 7);
    app.take(from(), app.middle_of("Two"));
    app.let_go();
    check(one == "one " && two == "two" && app.typing(), "one that gets taller with its text takes it as well");
    one = "one two";
    app.select("One", 4, 7);
    app.take(from(), app.middle_of("Own"));
    app.let_go();
    check(one == "one two" && own.empty() && taken == "two", "what the app does with it goes before what a text box does");
    app.take(from(), app.middle_of("Off"));
    app.let_go();
    check(one == "one two" && fixed.empty(), "one that's disabled doesn't take any");
}

static void out_of_markdown() {
    one = "", lines = "";
    t_page app([] {
        window::begin("page", t_vec2(0.f, 0.f), ui::size);
        widgets::markdown("##text", "Some words **in bold**.\n\n- one\n- two\n\nMore of them.");
        widgets::text_box("##one", &one, { .hint = "One" });
        widgets::text_area("##lines", &lines, 4, { .hint = "Lines" });
        window::end();
    });
    const auto selected = [&] {
        std::string out;
        app.use([&] { out = widgets::selected_text(); });
        return out;
    };
    const t_rect last = app.find("More of them.")->shown;
    float width = 0.f; // of a word
    app.use([&] { width = render::text::size("More").x; });
    const t_vec2 begin(last.min.x + 1.f, last.center().y), word = begin + t_vec2(width * 0.5f, 0.f);
    app.take(begin, begin + t_vec2(width, 0.f));
    app.let_go();
    check(selected() == "More", ("a word of a text is selected: " + selected()).c_str());
    app.take(word, app.behind("One"));
    check(selected() == "More" && one.empty(), "that goes along with the mouse too");
    app.let_go();
    check(one == "More" && app.selects("One", 0, 4) && app.typing(), ("into a text box: " + one).c_str());
    check(selected() == "More", "and it's still selected where it was");
    app.wait(1.f); // otherwise it's a double click
    app.click(word);
    check(selected().empty() && one == "More", "until that's clicked");
    app.right_click("More of them.");
    app.click("Select all");
    app.take(word, app.find("Lines")->shown.center());
    app.let_go();
    check(lines == "Some words in bold.\n\n- one\n- two\n\nMore of them.", ("more than one line goes along like it's copied: " + lines).c_str());
}

int main(int argc, char** argv) {
    from_the_right = argc > 1 && !strcmp(argv[1], "--from-the-right");
    if (!testing::start({ 800.f, 600.f }))
        return 1;
    menus();
    with_the_keyboard();
    kinds_of_boxes();
    of_the_app();
    with_dialogs();
    in_a_table();
    middle_button();
    in_markdown();
    dragged();
    dragged_further();
    out_of_markdown();
    return testing::finish();
}
