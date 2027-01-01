#include <ui/testing/testing.h>

// windows made of panels: groupboxes in rows, columns and grids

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
    layout::row({ layout::fixed(side), layout::grow(1.f, 200.f) },
        [] { panel("Files", 2); },
        [] {
            layout::column({ layout::grow(1.f, 100.f), layout::fixed(below) },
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

// in what scrolls

static int lines;
static void page() {
    widgets::button("Before");
    panel("By itself", lines);
    widgets::button("After");
    layout::grid(200.f, 5, [](int i) { panel(("In a grid " + std::to_string(i)).c_str(), 1 + i); });
    widgets::button("After the grid");
    layout::row({ layout::fixed(side), layout::grow() },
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

    app.show("Before");
    const float before = app.at("By itself").min.y;
    app.wheel("By itself 0", -2.f);
    check(app.at("By itself").min.y < before - 50.f, "over one of them the whole page scrolls");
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
    as_tall_as_whats_in_it();
    gliding();
    fitting_cells();
    in_each_other();
    the_first_way();
    return testing::finish();
}
