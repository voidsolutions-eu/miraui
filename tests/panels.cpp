#include <ui/testing/testing.h>

// windows made of panels: groupboxes in rows, columns and grids, and edges between them that the user pulls at: layout::resizable()

using namespace mira;
using testing::check;

static bool from_the_right = false;

struct t_page : testing::t_app {
    explicit t_page(void (*page)()) : t_app(page) {
        use([] { ui::right_to_left = from_the_right; });
        settle();
    }
    t_rect at(const char* name) { // from the left, whichever side the ui begins on
        const accessibility::t_node* const node = find(name);
        if (!node)
            return {};
        float width = 0.f;
        use([&width] { width = ui::size.x; });
        return from_the_right ? t_rect(width - node->rect.max.x, node->rect.min.y, width - node->rect.min.x, node->rect.max.y) : node->rect;
    }
    void mouse(t_vec2 at) {
        use([at] { input::add_mouse_pos(t_vec2(from_the_right ? ui::size.x - at.x : at.x, at.y)); });
        frames(1);
    }
    void button(bool down) {
        use([down] { input::add_mouse_button(input::left, down); });
        frames(1);
    }
    bool pull(const char* edge, t_vec2 by) { return drag(edge, t_vec2(from_the_right ? -by.x : by.x, by.y)); }
    int cursor() {
        int out = 0;
        use([&out] { out = ui::cursor; });
        return out;
    }
};

static bool is(float a, float b) { return fabsf(a - b) < 0.51f; }
static bool same(const t_rect& a, const t_rect& b) { return is(a.min.x, b.min.x) && is(a.min.y, b.min.y) && is(a.max.x, b.max.x) && is(a.max.y, b.max.y); }
static std::string told(const t_rect& rect) { return " (" + std::to_string((int)rect.min.x) + "," + std::to_string((int)rect.min.y) + " to " + std::to_string((int)rect.max.x) + "," + std::to_string((int)rect.max.y) + ")"; }

static void panel(const char* name, int buttons) {
    render::groupbox::begin(name);
    for (int i = 0; i < buttons; i++)
        widgets::button((std::string(name) + " " + std::to_string(i)).c_str());
    render::groupbox::end();
}

// a window of them

static float side, below;
static int buttons;
static std::string typed;

static void three() {
    window::begin();
    layout::row({ layout::resizable(&side, 100.f, 500.f), layout::grow(1.f, 200.f) },
        [] { panel("Files", 2); },
        [] {
            layout::column({ layout::grow(1.f, 100.f), layout::resizable(&below, 80.f) },
                [] {
                    render::groupbox::begin("Text");
                    widgets::text_box("Name", &typed);
                    widgets::button("Save");
                    render::groupbox::end();
                },
                [] { panel("Output", buttons); });
        });
    window::end();
}

static void fills_the_window() {
    side = 200.f, below = 120.f, buttons = 30;
    t_page app(three);
    const float top = app.at("Files").min.y, left = app.at("Files").min.x;
    const t_rect files = app.at("Files"), text = app.at("Text"), output = app.at("Output");
    check(is(files.width(), 200.f) && is(files.max.y, 600.f - left) && top > 30.f, ("a groupbox fills its cell of a row" + told(files)).c_str());
    check(same(text, t_rect(files.max.x + 8.f, top, 800.f - left, output.min.y - 8.f)), ("and one of a column" + told(text)).c_str());
    check(is(output.height(), 120.f) && is(output.max.y, files.max.y) && is(output.min.x, text.min.x) && is(output.max.x, text.max.x), ("each as tall as its cell" + told(output)).c_str());
    check(app.find("Output 29")->state & accessibility::state_hidden, "what's more than fits is scrolled in it");
    app.wheel("Output 0", -20.f);
    check(!(app.find("Output 29")->state & accessibility::state_hidden) && same(app.at("Output"), output), "by itself");
    app.resize({ 1000.f, 700.f });
    app.settle();
    check(is(app.at("Files").width(), 200.f) && is(app.at("Text").max.x, 1000.f - left) && is(app.at("Output").max.y, 700.f - left) && is(app.at("Output").height(), 120.f), "the one that grows has what a larger window adds");
}

static void pulled() {
    side = 200.f, below = 120.f, buttons = 2;
    typed.clear();
    t_page app(three);
    app.hover("Width");
    check(app.cursor() == ui::cursor_resize_x, "the mouse shows that the edge between two cells can be pulled");
    app.hover("Height");
    check(app.cursor() == ui::cursor_resize_y, "the one in a column too");
    app.hover("Save");
    check(app.cursor() != ui::cursor_resize_x && app.cursor() != ui::cursor_resize_y, "and not next to it");

    app.pull("Width", { 60.f, 0.f });
    check(side == 260.f && is(app.at("Files").width(), 260.f) && is(app.at("Text").min.x, app.at("Files").max.x + 8.f), ("pulled, it's as wide as that" + told(app.at("Files"))).c_str());
    app.pull("Height", { 0.f, -50.f });
    check(below == 170.f && is(app.at("Output").height(), 170.f) && is(app.at("Text").max.y, app.at("Output").min.y - 8.f), "the last one of a column has its edge above it");

    // nothing is behind the mouse
    const t_vec2 edge = app.at("Width").center();
    app.mouse(edge + t_vec2(3.f, 40.f));
    app.button(true);
    bool follows = true;
    for (const float x : { 20.f, 90.f, 91.f, 30.f, -45.f, -40.f }) {
        app.mouse(edge + t_vec2(3.f + x, 40.f));
        follows &= is(app.at("Files").max.x, edge.x - 4.f + x) && is(app.at("Text").min.x, edge.x + 4.f + x);
    }
    check(follows, "both panels are at the mouse in each frame");
    app.mouse(edge + t_vec2(-600.f, 40.f));
    check(side == 100.f && is(app.at("Files").width(), 100.f), "it doesn't get smaller than its least");
    app.mouse(edge + t_vec2(600.f, 40.f));
    check(side == 500.f && is(app.at("Files").width(), 500.f), "nor larger than its most");
    app.mouse(edge + t_vec2(-20.f, 40.f));
    check(is(side, 237.f), ("and it's at the mouse again once that's back (" + std::to_string(side) + ")").c_str());
    app.button(false);
    app.settle();
    app.mouse(edge + t_vec2(100.f, 40.f));
    check(is(side, 237.f), "let go, it stays");
    app.pull("Height", { 0.f, -600.f });
    check(is(app.at("Text").height(), 100.f), ("the others keep their least" + told(app.at("Text"))).c_str());
    app.pull("Height", { 0.f, 1000.f });
    check(below == 80.f, "pulled the other way it's at its own");
}

static void less_room() {
    side = 400.f, below = 120.f, buttons = 2;
    t_page app(three);
    app.resize({ 500.f, 600.f });
    app.settle();
    const float left = app.at("Files").min.x, room = 500.f - left * 2.f;
    check(is(app.at("Files").width(), room - 8.f - 200.f) && is(app.at("Text").width(), 200.f) && side == 400.f, ("in a smaller window it's as wide as the others leave" + told(app.at("Files"))).c_str());
    app.resize({ 800.f, 600.f });
    app.settle();
    check(is(app.at("Files").width(), 400.f), "and as wide as it was in a larger one");
    app.resize({ 500.f, 600.f });
    app.settle();
    app.click(app.find("Width")->shown.center());
    check(side == 400.f, "a click on its edge changes nothing");
    app.pull("Width", { -30.f, 0.f });
    check(is(side, room - 8.f - 200.f - 30.f), "it's pulled from where it shows");
    app.use([] { style::set_scale(1.25f); });
    app.settle();
    check(is(app.at("Text").width(), 250.f) && is(app.at("Files").max.x, app.at("Text").min.x - 10.f) && fabsf(app.at("Files").min.x - 500.f + app.at("Text").max.x) < 1.1f, ("the least grows with the scale" + told(app.at("Files"))).c_str());
    side = 120.f;
    app.settle();
    check(is(app.at("Files").width(), 150.f), "so does what it is itself");
    app.pull("Width", { 11.f, 0.f });
    check(is(side * 1.25f, 161.f) && is(app.at("Files").width(), 161.f), ("and a pull is as far as the mouse goes (" + std::to_string(side) + ")").c_str());
}

static void without_a_mouse() {
    side = 200.f, below = 120.f, buttons = 2;
    typed.clear();
    t_page app(three);
    for (int i = 0; i < 20 && !(app.find("Width")->state & accessibility::state_focused); i++)
        app.press("Tab");
    check(app.find("Width")->state & accessibility::state_focused, "the keyboard goes to an edge");
    app.press(from_the_right ? "Left" : "Right");
    check(side == 210.f, "the arrows pull it");
    app.press(from_the_right ? "Shift+Right" : "Shift+Left");
    check(side == 160.f, "with shift farther");
    for (int i = 0; i < 4; i++)
        app.press(from_the_right ? "Shift+Right" : "Shift+Left");
    check(side == 100.f && is(app.at("Files").width(), 100.f), "up to its least");
    for (int i = 0; i < 20 && !(app.find("Height")->state & accessibility::state_focused); i++)
        app.press("Tab");
    app.press("Up");
    check(below == 130.f, "one in a column goes up and down");
    app.press("Down");
    app.press("Down");
    check(below == 110.f, "the way the key says");

    const accessibility::t_node* const width = app.find("Width");
    check(width->role == accessibility::e_role::slider && width->amount == 100.f && width->min == 100.f && width->max == 500.f, "a screen reader knows how wide it is and can be");
    app.set("Width", 300.0);
    check(side == 300.f && is(app.at("Files").width(), 300.f), "and sets it");

    app.click("Name");
    app.type("Mi");
    app.pull("Width", { 20.f, 0.f });
    app.type("a");
    check(typed == "Mia" && side == 320.f, "what's typed into keeps the keyboard while an edge is pulled");
}

// several, and ones that share what's left

static float first, second;
static int kind;
static void in_a_row() {
    window::begin();
    const auto one = [] { panel("One", 1); };
    const auto two = [] { panel("Two", 1); };
    const auto more = [] { panel("Three", 1); };
    switch (kind) {
    case 0: layout::row({ layout::resizable(&first, 40.f, FLT_MAX, "Left edge"), layout::resizable(&second, 40.f, FLT_MAX, "Right edge"), layout::grow(1.f, 100.f) }, one, two, more); break;
    case 1: layout::row({ layout::grow(1.f, 100.f), layout::resizable(&first), layout::resizable(&second) }, one, two, more); break;
    case 2: layout::row({ layout::grow(), layout::resizable(&first), layout::grow(3.f) }, one, two, more); break;
    case 3: layout::row({ layout::resizable(&first) }, one); break;
    }
    window::end();
}

static void several() {
    const auto pull = [](t_page& app, int which, float by) { // they have the same name, this is the one counted from the left
        float x = app.at("One").max.x + 4.f;
        if (which == 1)
            x = app.at("Two").max.x + 4.f;
        app.mouse({ x, 300.f });
        app.button(true);
        app.mouse({ x + by * 0.5f, 300.f });
        app.mouse({ x + by, 310.f });
        app.button(false);
        app.settle();
    };
    {
        first = 150.f, second = 200.f, kind = 0;
        t_page app(in_a_row);
        pull(app, 0, 40.f);
        check(first == 190.f && second == 200.f && is(app.at("Two").width(), 200.f), "of two next to each other each has its own edge");
        pull(app, 1, -30.f);
        check(first == 190.f && second == 170.f, "the second one too");
        app.set("Left edge", 210.0);
        app.pull("Right edge", { 10.f, 0.f });
        check(first == 210.f && second == 180.f && !app.has("Width"), "and its own name, when the app gives it one");
        first = 500.f, second = 300.f;
        app.settle();
        check(is(app.at("One").width(), 500.f) && is(app.at("Three").width(), 100.f) && is(app.at("Two").width(), app.at("Three").min.x - app.at("One").max.x - 16.f), "the first one keeps what it has when there isn't room for both");
    }
    {
        first = 150.f, second = 200.f, kind = 1;
        t_page app(in_a_row);
        pull(app, 0, -40.f);
        check(first == 190.f && second == 200.f, "behind one that grows their edges are in front of them");
        pull(app, 1, 30.f);
        check(first == 190.f && second == 170.f, "of the last one as well");
    }
    {
        first = 200.f, kind = 2;
        t_page app(in_a_row);
        const float right = app.at("Two").max.x;
        pull(app, 1, 60.f);
        check(is(app.at("Two").max.x, right + 60.f), ("between two that grow its edge goes as far as the mouse does, and it grows to both sides (" + std::to_string(first) + ")").c_str());
    }
    {
        first = 200.f, kind = 3;
        t_page app(in_a_row);
        pull(app, 0, 100.f);
        check(first == 300.f && is(app.at("One").width(), 300.f), "one by itself has its edge behind it");
    }
}

// in what scrolls

static int lines;
static void page() {
    widgets::button("Before");
    panel("By itself", lines);
    widgets::button("After");
    layout::grid(200.f, 5, [](int i) { panel(("In a grid " + std::to_string(i)).c_str(), 1 + i); });
    widgets::button("After the grid");
    layout::row({ layout::resizable(&side), layout::grow() },
        [] { panel("Left", 2); },
        [] { panel("Right", 5); });
    widgets::button("The end");
}

static void as_tall_as_whats_in_it() {
    lines = 2, side = 200.f;
    t_page app(window::page<page>);
    const t_rect panel = app.at("By itself"), last = app.at("By itself 1"), after = app.at("After");
    const float around = panel.max.y - last.max.y;
    check(around > 4.f && around < 30.f && is(app.at("After").min.y - panel.max.y, app.at("By itself").min.y - app.at("Before").max.y), ("in a page a groupbox is as tall as what's in it" + told(panel)).c_str());
    check(is(panel.min.x, app.at("Before").min.x) && is(panel.max.x, app.at("In a grid 2").max.x), "and as wide as there's room");
    lines = 4;
    app.frames(3);
    check(is(app.at("By itself").max.y - app.at("By itself 3").max.y, around) && app.at("After").min.y > after.min.y + 30.f, "it grows along with it");
    lines = 1;
    app.frames(3);
    check(is(app.at("By itself").max.y - app.at("By itself 0").max.y, around) && app.at("After").min.y < after.min.y, "and gets smaller again");

    app.show("In a grid 4");
    const t_rect zero = app.at("In a grid 0"), one = app.at("In a grid 1"), two = app.at("In a grid 2"), three = app.at("In a grid 3");
    const float four = app.at("In a grid 4").height();
    check(is(two.max.y - app.at("In a grid 2 2").max.y, around) && is(zero.height(), two.height()) && is(one.height(), two.height()) && is(zero.min.y, two.min.y), ("the ones next to each other in a grid are as tall as the tallest" + told(zero)).c_str());
    check(is(three.min.y, two.max.y + 8.f) && is(three.min.x, zero.min.x) && is(one.min.x, zero.max.x + 8.f) && is(three.height(), four) && four > two.height() + 50.f, ("each line by itself" + told(three)).c_str());

    app.show("The end");
    const t_rect left = app.at("Left"), right = app.at("Right");
    check(is(left.min.y, right.min.y) && is(left.max.y, right.max.y) && is(right.max.y - app.at("Right 4").max.y, around), ("so are those in a row" + told(left)).c_str());
    const t_rect edge = app.at("Width");
    check(is(edge.max.y, right.max.y) && is(edge.min.y, right.min.y), ("the edge in it is as tall as the tallest" + told(edge)).c_str());
    app.pull("Width", { 50.f, 0.f });
    check(side == 250.f && is(app.at("Left").width(), 250.f), "and can be pulled there too");

    app.show("Before");
    const float before = app.at("By itself").min.y;
    app.wheel("By itself 0", -2.f);
    check(app.at("By itself").min.y < before - 50.f, "over one of them the whole page scrolls");
}

static void as_wide_as_the_panel() {
    lines = 2;
    t_page app([] {
        window::begin();
        layout::row({ layout::fixed(300.f), layout::grow() },
            [] {
                render::groupbox::begin("Panel");
                widgets::button("Plain");
                widgets::button("Wide", { -FLT_MIN, 0.f });
                widgets::button("Less", { -40.f, 0.f });
                widgets::custom("Own", { .size = { -FLT_MIN, 30.f }, .label = false });
                for (int i = 0; i < lines; i++)
                    widgets::button(("More " + std::to_string(i)).c_str(), { -FLT_MIN, 0.f });
                render::groupbox::end();
            },
            [] {
                layout::column({ layout::fit(), layout::grow() }, [] { widgets::button("In a cell", { -FLT_MIN, 0.f }); }, [] { panel("Below", 1); });
            });
        window::end();
    });
    const t_rect panel = app.at("Panel"), wide = app.at("Wide");
    const float gap = app.at("Plain").min.x - panel.min.x;
    check(gap > 4.f && is(wide.min.x, panel.min.x + gap) && is(wide.max.x, panel.max.x - gap), ("what's as wide as there's room in a groupbox ends as far from its right as it begins from its left" + told(wide) + " in" + told(panel)).c_str());
    check(is(app.at("Less").max.x, wide.max.x - 40.f) && is(app.at("Own").max.x, wide.max.x), "what ends before that is counted from there, and a widget of one's own is as wide");
    check(is(app.at("In a cell").max.x, app.at("Below").max.x), "a cell has no such gap");
    lines = 40;
    app.frames(3);
    const float with_bar = app.at("Wide").max.x;
    check(with_bar <= wide.max.x + 0.51f && with_bar > wide.max.x - 10.f, "next to a scrollbar it ends before that");
}

static void plain() { // without a groupbox
    layout::row({ layout::resizable(&side), layout::grow() },
        [] { widgets::button("One"); },
        [] { widgets::button("Two\nin two lines"); });
    widgets::tooltip("For the last one");
    const widgets::disabled all;
    layout::row({ layout::resizable(&below), layout::grow() }, [] { widgets::button("Three"); }, [] { widgets::button("Four"); });
}

static void between_widgets() {
    side = 200.f, below = 120.f;
    t_page app(window::page<plain>);
    const t_rect one = app.at("One"), two = app.at("Two\nin two lines"), edge = app.at("Width");
    check(is(one.center().y, two.center().y) && is(edge.min.y, smaller(one.min.y, two.min.y)) && is(edge.max.y, larger(one.max.y, two.max.y)) && is(two.min.x, one.min.x + 208.f), ("there can be an edge between any two cells, as tall as the row" + told(edge)).c_str());
    app.pull("Width", { -40.f, 0.f });
    check(side == 160.f && is(app.at("Two\nin two lines").min.x, one.min.x + 168.f), "that's pulled");
    check(app.find("Two\nin two lines")->help == "For the last one", "a tooltip after the row is for the last widget in it");
    const t_rect three = app.at("Three"), four = app.at("Four");
    app.mouse({ four.min.x - 4.f, four.center().y });
    app.button(true);
    app.mouse({ four.min.x + 50.f, four.center().y });
    app.button(false);
    check(below == 120.f && is(app.at("Four").min.x, four.min.x) && three.max.x < four.min.x, "a disabled one isn't");
}

// with a name each, they go to their new place

static std::vector<std::pair<std::string, int>> sorted;
static void dashboard() {
    layout::grid(200.f, (int)sorted.size(), [](int i) {
        layout::glides(sorted[i].first.c_str(), [i] { panel(sorted[i].first.c_str(), sorted[i].second); });
    });
}

static void gliding() {
    sorted = { { "Mail", 1 }, { "News", 2 }, { "Weather", 3 }, { "Music", 4 }, { "Notes", 1 } };
    accessibility::reduced_motion = accessibility::off;
    t_page app(window::page<dashboard>);
    const t_rect mail = app.at("Mail"), weather = app.at("Weather"), music = app.at("Music"), notes = app.at("Notes");
    check(is(mail.height(), weather.height()) && is(music.height(), notes.height()) && music.height() > mail.height() + 20.f, "panels that can change places are as tall as the ones next to them");
    std::swap(sorted[0], sorted[3]);
    bool inside = true, on_its_way = false;
    for (int i = 0; i < 60; i++) {
        app.frames(1);
        for (const auto& [name, buttons] : sorted) {
            const t_rect around = app.at(name.c_str()), first_in = app.at((name + " 0").c_str()), last_in = app.at((name + " " + std::to_string(buttons - 1)).c_str());
            inside &= around.contains(first_in) && around.contains(last_in);
        }
        on_its_way |= !is(app.at("Mail").min.y, mail.min.y) && !is(app.at("Mail").min.y, music.min.y);
    }
    app.settle();
    check(inside && on_its_way, "on its way to another place a panel has all of its widgets in it");
    check(is(app.at("Music").min.y, mail.min.y) && is(app.at("Music").height(), app.at("Weather").height()) && is(app.at("Mail").height(), app.at("Notes").height()) && app.at("Mail").height() < app.at("Music").height() - 20.f, "there it's as tall as its new neighbors");
    accessibility::reduced_motion = accessibility::on;
}

static float measured;
static void fits() {
    window::begin();
    layout::column({ layout::fit(), layout::grow() },
        [] { panel("On top", lines); },
        [] { panel("The rest", 1); });
    measured = layout::measure([] { panel("On top", lines); }).y;
    window::end();
}

static void fitting_cells() {
    lines = 3;
    t_page app(fits);
    const t_rect top = app.at("On top");
    const float around = top.max.y - app.at("On top 2").max.y;
    check(around > 4.f && around < 30.f && is(app.at("The rest").min.y, top.max.y + 8.f), ("one in a cell that fits is as tall as what's in it" + told(top)).c_str());
    check(is(measured, top.height()), ("and measured it has the same height (" + std::to_string(measured) + ")").c_str());
    lines = 5;
    app.frames(1);
    check(is(app.at("On top").max.y - app.at("On top 4").max.y, around) && is(app.at("The rest").min.y, app.at("On top").max.y + 8.f), "in the same frame in which there's more in it");
}

static void in_each_other() {
    lines = 2;
    t_page app(window::page<[] {
        render::groupbox::begin("Outer");
        panel("Inner", lines);
        widgets::button("Under it");
        render::groupbox::end();
    }>);
    const t_rect outer = app.at("Outer"), inner = app.at("Inner"), under = app.at("Under it");
    check(inner.min.x > outer.min.x + 5.f && inner.max.x < outer.max.x - 5.f && inner.max.y < under.min.y && under.max.y < outer.max.y, ("one can be in another" + told(inner)).c_str());
}

// the first way: they share the window or a part of it

static render::groupbox::e_group_layout arranged;
static void shared() {
    window::begin();
    for (const char* name : { "A", "B", "C", "D" })
        panel(name, 1);
    window::end();
}
static void shared_by_four() {
    window::begin();
    for (const char* name : { "A", "B", "C", "D" }) {
        render::groupbox::begin(name, "", arranged);
        render::groupbox::end();
    }
    window::end();
}

static void the_first_way() {
    t_page app(shared);
    const t_rect a = app.at("A"), b = app.at("B");
    check(is(a.max.x, 800.f - a.min.x) && is(a.height(), b.height()) && is(b.min.y - a.max.y, a.min.x) && is(b.max.y, 600.f - a.min.x * 2.f), ("without a layout two groupboxes share the window" + told(a)).c_str());
    check(same(app.at("C"), a) && same(app.at("D"), b), "and begin again with the third");
    arranged = render::groupbox::four;
    t_page grid(shared_by_four);
    const t_rect one = grid.at("A"), four = grid.at("D");
    check(is(one.min.x, a.min.x) && is(one.height(), a.height()) && is(four.max.x, a.max.x) && is(four.min.y, b.min.y) && is(four.width(), (780.f - 0.f) * 0.5f) && is(four.min.x - one.max.x, a.min.x), ("or four of them" + told(four)).c_str());
}

int main(int argc, char** argv) {
    from_the_right = argc > 1 && std::string_view(argv[1]) == "--from-the-right";
    if (!testing::start({ 800.f, 600.f }))
        return 1;
    fills_the_window();
    pulled();
    less_room();
    without_a_mouse();
    several();
    as_tall_as_whats_in_it();
    as_wide_as_the_panel();
    between_widgets();
    gliding();
    fitting_cells();
    in_each_other();
    the_first_way();
    return testing::finish();
}
