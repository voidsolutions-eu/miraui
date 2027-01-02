#include <ui/testing/testing.h>
#include <ui/code/code.h>
#include <algorithm>
#include <cstring>
#include <random>

// text areas for code: the keys that keep its lines in order, its numbers and colors, and that all of it stays right while it changes.
// --from-the-right runs all of it in a ui from right to left

using namespace mira;
using testing::check;

static bool from_the_right = false;
static std::string text, other;
static std::string name = "main.cpp";
static widgets::t_code_options options;
static int lines = 12;
static bool twice = false, completes = false;
static int picked = -1;

static void area(const char* id, const char* named) { // as wide as the row's cell
    widgets::code_area(id, &text, lines, options);
    accessibility::name(named);
}

static void page() {
    window::begin("page", t_vec2(0.f, 0.f), ui::size);
    if (twice)
        layout::row({ layout::fixed(380.f), layout::fixed(380.f) }, [] { area("##it.cpp", "code"); }, [] { area(name.c_str(), "again"); });
    else {
        widgets::button("before");
        layout::row({ layout::fixed(600.f) }, [] { area(name.c_str(), "code"); });
        static const char* const words[] = { "return", "restrict" };
        if (completes)
            if (const int i = widgets::suggestions("words", words, 2); i >= 0)
                widgets::complete(words[i], false), picked = i;
        widgets::button("after");
        widgets::text_area("other", &other);
    }
    window::end();
}

struct t_page : testing::t_app {
    explicit t_page(std::string with = {}) : t_app((text = std::move(with), other.clear(), name = "##main.cpp", options = {}, lines = 12, twice = completes = false, picked = -1, page)) {
        use([] { ui::right_to_left = from_the_right; });
        settle();
    }
    std::string now() { // the code, with a | where the cursor is and a ^ where what's selected began
        const accessibility::t_node* const node = find("code");
        if (!node || node->cursor < 0)
            return text;
        std::string out = text;
        const int cursor = node->cursor, anchor = node->anchor;
        out.insert(larger(cursor, anchor), 1, cursor >= anchor ? '|' : '^');
        if (cursor != anchor)
            out.insert(smaller(cursor, anchor), 1, cursor < anchor ? '|' : '^');
        return out;
    }
    void put(std::string_view marked) { // the other way around, by keyboard
        text.clear();
        int cursor = 0, anchor = -1;
        for (const char c : marked)
            if (c == '|')
                cursor = (int)text.size();
            else if (c == '^')
                anchor = (int)text.size();
            else
                text += c;
        settle();
        if (!find("code") || find("code")->cursor < 0)
            click("code");
        press(keys::home, { keys::control });
        for (int i = 0; i < (anchor < 0 ? cursor : anchor); i++)
            press(keys::right);
        for (int i = anchor; anchor >= 0 && i != cursor; i += cursor > anchor ? 1 : -1)
            press(cursor > anchor ? keys::right : keys::left, { keys::shift });
    }
    std::string clipboard() {
        std::string out;
        use([&] { out = platform::clipboard(); });
        return out;
    }
};

static bool is(const char* what, const std::string& got, std::string_view as, testing::at where = testing::at::current()) {
    if (check(got == as, what, where))
        return true;
    printf("---- it has to be\n%.*s\n---- it is\n%s\n----\n", (int)as.size(), as.data(), got.c_str());
    return false;
}

static void keys_for_code() {
    t_page app;
    struct t_key {
        int key;
        bool shift = false;
        unsigned int character = 0;
    };
    const t_key tab{ keys::tab }, back{ keys::tab, true }, enter{ keys::enter }, erase{ keys::backspace }, home{ keys::home }, home_to{ keys::home, true };
    const auto closes = [](char c) { return t_key{ 0, false, (unsigned int)c }; };
    const auto does = [&](const char* what, std::string_view before, const t_key& key, std::string_view after, testing::at where = testing::at::current()) {
        app.put(before);
        if (!is("it begins like that", app.now(), before, where))
            return;
        if (key.character)
            app.type(std::string(1, (char)key.character));
        else if (key.shift)
            app.press(key.key, { keys::shift });
        else
            app.press(key.key);
        if (!is(what, app.now(), after, where) || text == before || key.key == keys::home)
            return;
        app.press('Z', { keys::control });
        is("one step back", app.now(), before, where);
    };
    does("a new line begins under the one before it", "    int a;|", enter, "    int a;\n    |");
    does("and further in after a bracket", "  if (a) {|", enter, "  if (a) {\n      |");
    does("also with blanks after that", "{ |", enter, "{ \n    |");
    does("or when it's another one", "f(|a", enter, "f(\n    |a");
    does("not for one that's closed", "  {}|", enter, "  {}\n  |");
    does("in the middle of a line", "    a|b", enter, "    a\n    |b");
    does("in place of what's selected", "  a^bc|d", enter, "  a\n  |d");
    does("also backwards", "  a|bc^d", enter, "  a\n  |d");
    does("at the beginning of one", "a\n|  b", enter, "a\n\n|  b");
    does("in its blanks", "a\n  |  b", enter, "a\n\n  |  b");
    does("blanks don't stay behind", "{\n    |", enter, "{\n\n    |");
    does("nor with more selected", "  ^  a|b", enter, "\n  |b");

    does("a bracket goes under the line with the one it closes", "if (a) {\n    b;\n    |", closes('}'), "if (a) {\n    b;\n}|");
    does("wherever that is", "  f(a,\n      b\n      |", closes(')'), "  f(a,\n      b\n  )|");
    does("past the ones in between", "  {\n    {\n    }\n    |", closes('}'), "  {\n    {\n    }\n  }|");
    does("not when there's none", "{}\n    |", closes('}'), "{}\n    }|");
    does("nor after something else", "{\n    a |", closes('}'), "{\n    a }|");
    does("nor at the line's beginning", "  {\n|", closes('}'), "  {\n}|");
    does("other signs stay where they are", "{\n    |", closes('/'), "{\n    /|");

    does("tab goes on to the next step", "a|", tab, "a   |");
    does("or a whole one", "|", tab, "    |");
    does("from where it is", "     |a", tab, "        |a");
    does("in place of what's selected in a line", "a^bc|d", tab, "a   |d");
    does("with several it moves all of them", "a^b\nc|d\n", tab, "    a^b\n    c|d\n");
    does("but for empty ones", "^a\n\nb|", tab, "^    a\n\n    b|");
    does("not the one that only begins there", "^a\nb\n|c", tab, "^    a\n    b\n|c");
    does("the cursor can be at the other end", "|a\nb^", tab, "|    a\n    b^");
    does("shift and tab take a step back", "      a|", back, "  a|");
    does("or what there is", "  a|", back, "a|");
    does("which can be nothing", "a|", back, "a|");
    does("in the blanks", "      a\n   |   b", back, "      a\n|  b");
    does("of several lines", "^    a\n  b\nc|", back, "^a\nb\nc|");
    does("with something selected in one", "    a^b|", back, "a^b|");
    does("tabs where there are some", "{\n\ta;\n|", tab, "{\n\ta;\n\t|");
    does("for a new line, too", "\tif (a) {|", enter, "\tif (a) {\n\t\t|");
    does("and back", "\t\ta;|", back, "\ta;|");
    does("several of those", "^\ta;\n\tb|;", tab, "^\t\ta;\n\t\tb|;");

    does("backspace takes a whole step", "        |a", erase, "    |a");
    does("or what's over one", "      |a", erase, "    |a");
    does("and a letter behind some", "    ab|", erase, "    a|");
    does("or a blank behind it", "    a   |", erase, "    a  |");
    does("or what's selected", "    ^  |", erase, "    |");

    does("home is where the words begin", "    ab|", home, "    |ab");
    does("or the line when it's there already", "    |ab", home, "|    ab");
    does("and back again", "|    ab", home, "    |ab");
    does("from in between", "  |  ab", home, "    |ab");
    does("with shift it selects", "    ab|", home_to, "    |ab^");
    does("in a line of blanks", "    |", home, "|    ");

    app.put("    a\n    b|");
    app.press(keys::tab, { keys::control });
    is("ctrl and tab are for something else", app.now(), "    a\n    b|");
    app.type(" float x;\n{\n");
    is("what's typed letter by letter", app.now(), "    a\n    b float x;\n    {\n        |");
    app.type("y;\n}");
    is("and closed", app.now(), "    a\n    b float x;\n    {\n        y;\n    }|");
    app.use([] { platform::set_clipboard("  one {\n two\n}\n"); });
    app.put("    |");
    app.press('V', { keys::control });
    is("what's pasted stays as it was", app.now(), "      one {\n two\n}\n|");
    text = "{\n" + std::string(30000, 'x') + "\n    ";
    app.settle();
    app.press(keys::end, { keys::control });
    app.type("}");
    check(text.ends_with("\n    }"), "a bracket isn't looked for forever");
}

static void with_the_keyboard() { // tab doesn't leave the code, but escape does
    t_page app("int a;");
    const auto on = [&](const char* what) {
        const t_id id = app.find(what)->id;
        bool out = false;
        app.use([&] { out = core::has_keyboard(id); });
        return out;
    };
    const auto typing = [&] {
        bool out = false;
        app.use([&] { out = core::typing(); });
        return out;
    };
    app.press(keys::tab);
    app.press(keys::tab);
    is("tab comes to it, and types nothing", app.now(), "|int a;");
    check(typing(), "it can be typed into then");
    app.press(keys::tab);
    is("the next one does", app.now(), "    |int a;");
    app.press(keys::escape);
    app.press(keys::tab);
    check(on("after") && text == "    int a;", "after escape it goes on to the next thing");
    app.press(keys::tab, { keys::shift });
    check(typing() && text == "    int a;", "and back");
    app.press(keys::tab, { keys::shift });
    check(typing() && text == "int a;", "where shift and tab are for the code again");
    app.press(keys::escape);
    app.press(keys::tab, { keys::shift });
    check(on("before") && text == "int a;", "and after escape for what's before it");

    completes = true;
    app.put("    |");
    app.type("re");
    check(app.has("restrict"), "words can be suggested");
    app.press(keys::down);
    app.press(keys::tab);
    check(picked == 1, "then tab picks one");
    is("and isn't for the line", app.now(), "    restrict|");
    completes = false;
    app.click("other");
    app.press(keys::tab);
    check(other.empty() && !typing(), "a text area that isn't for code is left with it");
}

// where things are

static float line_height, letter; // how tall a line is and how wide a letter
static t_vec2 corner;             // of the first one when it isn't scrolled

static void find_places(t_page& app, int count) { // count: of lines
    const t_vec2 min = app.find("code")->rect.min;
    app.use([&] {
        const style::themes::t_font& font = style::themes::active.fonts.code;
        const float size = larger(rounded(font.size > 0.f ? font.size : resources::fonts::size_of(core::font()) * style::themes::active.markdown.code_size), 1.f);
        letter = resources::fonts::get(font.name, size)->advance('0');
        line_height = size + rounded(style::themes::active.markdown.code_line_gap * style::scale);
        const int digits = larger((int)std::to_string(options.first + count - 1).size(), 2);
        corner = min + style::frame::size_padding + t_vec2(options.numbers ? whole(letter * (digits + 1.5f)) : 0.f, 0.f);
        if (from_the_right && count > lines) // the scrollbar is on that side then
            corner.x += style::scrollbar::width;
    });
}

static t_vec2 place(int line, int at) { return corner + t_vec2(at * letter, (line + 0.5f) * line_height); }

static void clicking() {
    t_page app("int a;\n  int b;\n\nint c;");
    for (const bool numbers : { false, true }) {
        options.numbers = numbers;
        app.settle();
        find_places(app, 4);
        app.click(place(1, 6));
        is("the cursor goes where it's clicked", app.now(), "int a;\n  int |b;\n\nint c;");
        app.click(place(2, 9));
        is("in an empty line", app.now(), "int a;\n  int b;\n|\nint c;");
        app.click(place(9, 9));
        is("under the last one", app.now(), "int a;\n  int b;\n\nint c;|");
    }
    app.click(place(3, -2));
    is("on a number it's the line's beginning", app.now(), "int a;\n  int b;\n\n|int c;");
    app.click(place(1, 3), 0, 2);
    is("two clicks are a word", app.now(), "int a;\n  ^int| b;\n\nint c;");
    app.wait(1.f);
    app.click(place(0, 2), 0, 3);
    is("three a line", app.now(), "^int a;\n|  int b;\n\nint c;");
    app.press('C', { keys::control });
    is("it's copied without its number", app.clipboard(), "int a;\n");
    for (const int first : { 97, 998 }) { // one of them has another digit
        options.first = first;
        app.settle();
        find_places(app, 4);
        app.click(place(0, 4));
        is("longer numbers take more room", app.now(), "int |a;\n  int b;\n\nint c;");
    }
    text.clear();
    for (int i = 0; i < 99; i++)
        text += "x;\n";
    options.first = 1;
    lines = 20;
    app.settle();
    find_places(app, 100);
    app.click(place(0, 1));
    is("also when there are more lines", app.now().substr(0, 4), "x|;\n");
}

// what it looks like

static void plain_colors() { // every kind of word has one that's easy to tell from the others
    style::t_look& look = style::themes::active;
    look.text_box.fill = t_color(0, 0, 0);
    look.text_box.text = t_color(255, 255, 255);
    look.text_box.cursor = t_color(0, 0, 0, 0); // it covers some of a letter
    look.code.keyword = t_color(255, 0, 0);
    look.code.type = t_color(0, 255, 0);
    look.code.function = t_color(0, 0, 255);
    look.code.text = t_color(255, 255, 0);
    look.code.value = t_color(255, 0, 255);
    look.code.comment = t_color(0, 255, 255);
    look.code.special = t_color(255, 128, 0);
}

static std::string drawn(t_page& app, std::string out = text) { // what each letter is drawn as, found by its color. k: a keyword, t: a type, f: a function, s: a text, v: a value, c: a comment, x: special
    find_places(app, 1);
    const std::vector<unsigned char> pixels = app.picture();
    t_vec2 at = corner;
    for (char& c : out) {
        if (c == '\n') {
            at = t_vec2(corner.x, at.y + line_height);
            continue;
        }
        int r = 0, g = 0, b = 0;
        for (int y = (int)at.y; y < (int)(at.y + line_height); y++)
            for (int x = (int)at.x; x < (int)(at.x + letter); x++)
                if (const unsigned char* p = &pixels[(y * 800 + x) * 4]; larger(p[0], larger(p[1], p[2])) > larger(r, larger(g, b)))
                    r = p[0], g = p[1], b = p[2];
        const int most = larger(r, larger(g, b));
        const auto there = [most](int color) { return color * 4 > most * 3 ? 2 : color * 4 > most ? 1 : 0; };
        const int kind = there(r) * 100 + there(g) * 10 + there(b);
        if (c != ' ')
            c = most < 60 ? '?' : kind == 200 ? 'k' : kind == 20 ? 't' : kind == 2 ? 'f' : kind == 220 ? 's' : kind == 202 ? 'v' : kind == 22 ? 'c' : kind == 210 ? 'x' : kind == 222 ? '.' : '!';
        at.x += letter;
    }
    return out;
}

static std::string read(const char* language) { // what they are when all of it is read at once
    std::vector<mira::code::t_part> parts;
    mira::code::read_all(text, mira::code::find(language), 0, &parts);
    std::string out = text;
    for (char& c : out)
        if (c != '\n' && c != ' ')
            c = '.';
    for (const mira::code::t_part& part : parts)
        for (int i = part.begin; i < part.end; i++)
            if (out[i] == '.')
                out[i] = "?ktfsvcx"[(int)part.kind];
    return out;
}

static void colors() {
    t_page app("#include <cmath>\n// what's added\nstatic int add(int a, float b) {\n    return a + b + 1.5f;\n}\nconst char* s = \"a b\"; /* x\ny */ int c;");
    app.use(plain_colors);
    app.settle();
    const std::string first = drawn(app);
    is("its words have the color of what they are", first, read("cpp"));
    check(first.starts_with("xxxxxxxx sssssss\ncc cccccc ccccc\nkkkkkk ttt fff.ttt"), "which are these");
    app.put("int a;\n|int b; // c\nint d;");
    app.type("/*");
    is("a comment that begins goes on to the end", drawn(app), read("cpp"));
    check(drawn(app).ends_with("ccc cc"), "all of it");
    app.press(keys::end, { keys::control });
    app.type("*/ return");
    is("and only up to where that is", drawn(app), read("cpp"));
    app.press(keys::home, { keys::control });
    app.type("// ");
    is("something in another line", drawn(app), read("cpp"));
    app.press('Z', { keys::control });
    is("and back", drawn(app), read("cpp"));
    text.insert(0, "\"text\";\n");
    app.settle();
    is("when the app changes it", drawn(app), read("cpp"));
    text = "def f(a):\n    return a # c";
    options.language = "python";
    app.settle();
    is("in another language", drawn(app), read("py"));
    check(drawn(app).ends_with("kkkkkk . c c"), "with its own words");
    options = {};
    name = "##x.py";
    app.settle();
    is("that's found by its name", drawn(app), read("py"));
    name = "##x";
    app.settle();
    is("without one they're all the same", drawn(app), "... .....\n    ...... . . .");
    options.language = "cpp";
    app.put("int a;\n|int b;");
    const std::string before = drawn(app);
    app.use([] { input::add_composition("/*", 2, 0, 2); });
    app.settle();
    check(drawn(app, "int a;\n/*int b;").ends_with("ccc cc"), "what's put together there counts, too");
    app.use([] { input::add_composition("", 0, 0, 0); });
    app.settle();
    is("until it's gone", drawn(app), before);
}

static void any_changes() { // after all kinds of them it's drawn like the same code that's seen for the first time
    static const char* const pieces[] = { "/*", "*/", "//", "\"", "{", "}", "(", ")", "\n", "\n", "\n", "int ", "x", "  ", "        ", "return", "#define ", "'", "1.5f", "a line that's long enough to go on in the next one, and some more of it ",
        "\xC3\xBC", "\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D", "\t", "f(" };
    std::mt19937 random(5);
    const auto one_of = [&](int count) { return (int)(random() % (unsigned int)count); };
    std::string start;
    for (int i = 0; i < 300; i++)
        start += i % 7 == 0 ? "/* one\n   more */\n" : i % 5 == 0 ? "    int a = f(1, \"b\"); // c\n" : "if (a) { return; }\n";
    t_page app(start);
    options = { .language = "cpp", .numbers = true };
    twice = true;
    app.use([] { core::keyboard_nav = false; });
    app.settle();
    int others = 0;
    for (int round = 0; round < 120 && others < 3; round++) {
        const accessibility::t_node* const node = app.find("code");
        app.click(node->rect.min + t_vec2(20.f + one_of(300), 10.f + one_of((int)node->rect.height() - 20)));
        std::string did;
        for (int n = 1 + one_of(4); n > 0; n--) {
            const int what = one_of(12);
            did += " " + std::to_string(what);
            if (what < 4)
                app.type(pieces[one_of((int)std::size(pieces))]);
            else if (what == 4)
                for (int i = one_of(6); i >= 0; i--)
                    app.press(one_of(2) ? keys::backspace : keys::del);
            else if (what == 5)
                one_of(2) ? app.press(keys::tab) : app.press(keys::tab, { keys::shift });
            else if (what == 6)
                for (int i = one_of(5); i >= 0; i--)
                    app.press(keys::down, { keys::shift });
            else if (what == 7)
                app.press('Z', { keys::control });
            else if (what == 8 && !text.empty()) { // the app does
                const int at = one_of((int)text.size());
                one_of(2) ? (void)text.insert(text.rfind('\n', at) + 1, pieces[one_of(20)]) : (void)text.erase(text.rfind('\n', at) + 1, one_of(40));
                app.settle();
            }
            else if (what == 9)
                app.press(one_of(2) ? keys::page_down : keys::page_up);
            else if (what == 10)
                app.press(one_of(3) ? keys::end : keys::home, { keys::control });
            else
                options.marked = 1 + (int)std::count(text.begin(), text.begin() + app.find("code")->cursor, '\n');
        }
        app.press(keys::escape);
        app.use([] { input::add_mouse_pos(t_vec2(700.f, 590.f)); });
        name = "##again" + std::to_string(round);
        app.settle();
        const t_rect of = app.find("code")->rect, again = app.find("again")->rect;
        const t_id ids[] = { app.find("code")->id, app.find("again")->id };
        app.use([&] { // scrolled as far
            core::t_surface* const to = core::find(hash("##text", ids[1]));
            to->scroll = to->scroll_target = core::find(hash("##text", ids[0]))->scroll;
        });
        app.settle();
        const std::vector<unsigned char> pixels = app.picture();
        int off = 0;
        const auto at = [&](const t_rect& rect, int x, int y) { return (int)pixels[(((int)rect.min.y + y) * 800 + (int)rect.min.x) * 4 + x]; };
        for (int y = 0; y < (int)of.height(); y++)
            for (int x = 0; x < (int)of.width() * 4; x++)
                off += abs(at(of, x, y) - at(again, x, y)) > 8;
        if (!check(off == 0, ("it's the same after" + did).c_str())) {
            others++;
            printf("---- round %d, %d of them are others\n", round, off);
            app.save("code_area_" + std::to_string(round) + ".png");
        }
    }
    check(text != start, "a lot changed");
}

static void growing() {
    t_page app("a");
    lines = 2;
    options.max_lines = 4;
    app.settle();
    const float one = app.find("code")->rect.height();
    find_places(app, 1);
    app.click("code");
    app.type("\n\n\n\n");
    check(app.find("code")->rect.height() == one + 2.f * line_height, "it grows with its lines up to what it's told");
    options.max_lines = 0;
    app.settle();
    check(app.find("code")->rect.height() == one, "or stays like it is");
}

int main(int argc, char** argv) {
    from_the_right = argc > 1 && !strcmp(argv[1], "--from-the-right");
    if (!testing::start({ 800.f, 600.f }))
        return 1;
    keys_for_code();
    with_the_keyboard();
    clicking();
    colors();
    any_changes();
    growing();
    return testing::finish();
}
