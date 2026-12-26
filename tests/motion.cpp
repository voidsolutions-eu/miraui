#include <ui/testing/testing.h>
#include <shaders/across.h>
#include <shaders/sweep.h>

// what moves from one state of the ui to the next: a shader that leads from what the window showed to what it shows now

using namespace celosia;
using testing::check;

static bool from_the_right = false;

struct t_page : testing::t_app {
    explicit t_page(void (*page)()) : t_app(page) {
        use([] {
            ui::right_to_left = from_the_right;
            style::window::noise = 0.f;
        });
        settle();
    }
    void click_once(const testing::t_what& what) { // without waiting for what comes of it
        const accessibility::t_node* const node = find(what);
        check(node != nullptr, ("there's " + std::string(what.name)).c_str());
        if (!node)
            return;
        const t_vec2 at = node->rect.center();
        use([at] { input::add_mouse_pos(at); });
        frames(2);
        use([] { input::add_mouse_button(input::left, true); });
        frames(1);
        use([] { input::add_mouse_button(input::left, false); });
        frames(1);
    }
    std::vector<unsigned char> now() { // the last frame, picture() is one more
        std::vector<unsigned char> out;
        use([&out] { out = platform::capture(); });
        return out;
    }
    bool rests() {
        bool out = false;
        use([&out] { out = core::last_of_all == nullptr; });
        return out && !platform::kept_frame();
    }
};

typedef std::vector<unsigned char> t_pixels;

static t_vec2 window_size = { 800.f, 600.f };

static bool same(const t_pixels& a, const t_pixels& b, int from_x, int to_x, int from_y = 0) { // between those
    if (a.size() != b.size() || a.size() != (size_t)window_size.x * (size_t)window_size.y * 4)
        return false;
    for (int y = from_y; y < (int)window_size.y; y++)
        for (int x = from_x; x < to_x; x++)
            for (int c = 0; c < 4; c++) {
                const size_t at = ((size_t)y * (size_t)window_size.x + x) * 4 + c;
                if (abs(a[at] - b[at]) > 1)
                    return false;
            }
    return true;
}
static bool same(const t_pixels& a, const t_pixels& b) { return same(a, b, 0, (int)window_size.x); }
static bool under(const t_pixels& a, const t_pixels& b, int from_x, int to_x) { return same(a, b, from_x, to_x, 100); } // the buttons, which know the mouse is on them

static int page = 0, clicks = 0;
static float seconds = 1.f;
static t_rect part;

static void pages() { // two that have nothing in common but the buttons
    window::begin("pages", t_vec2(0.f, 0.f), ui::size);
    const t_color colors[] = { t_color(200, 40, 40), t_color(40, 60, 200), t_color(30, 160, 60) };
    core::drawlist()->fill_rect(t_vec2(0.f, 100.f), ui::size, colors[page]);
    render::text::draw(core::drawlist(), t_vec2(300.f, 300.f), t_color(255, 255, 255), ("page " + std::to_string(page)).c_str());
    core::set_cursor(t_vec2(20.f, 20.f));
    if (widgets::button("Next", t_vec2(120.f, 0.f))) {
        ui::transition(shaders::sweep{}, seconds, part);
        page = (page + 1) % 3;
    }
    core::same_line();
    if (widgets::button("Count", t_vec2(120.f, 0.f)))
        clicks++;
    window::end();
}

static t_pixels look_of(int number) { // without anything moving
    page = number;
    t_page app(pages);
    return app.picture();
}

static void from_page_to_page() {
    const style::scoped moves(accessibility::reduced_motion, accessibility::off);
    const t_pixels first = look_of(0), second = look_of(1), third = look_of(2);
    check(!first.empty() && !same(first, second) && !same(second, third), "the pages look different");
    page = 0;
    t_page app(pages);
    app.click_once("Next");
    check(page == 1 && under(app.now(), first, 0, 800), "all of the old page is there at first");
    app.frames(30);
    const t_pixels half = app.now();
    check(under(half, second, 0, 380) && under(half, first, 420, 800), "in the middle one half has the new one");
    check(!app.rests(), "it goes on");
    app.click_once("Count");
    check(clicks == 1, "and the buttons work meanwhile");
    app.frames(10);
    check(under(app.now(), second, 0, 560) && under(app.now(), first, 640, 800), "at any time it's as far as the time is");
    app.frames(25);
    check(app.rests() && under(app.now(), second, 0, 800), "then there's only the new one, and the old picture is freed");

    app.click_once("Next"); // another one before the first is done
    app.frames(30);
    const t_pixels before = app.now();
    app.click_once("Next");
    const t_pixels at_first = app.now();
    app.frames(30);
    const t_pixels later = app.now();
    check(page == 0 && under(before, third, 0, 380) && under(before, second, 420, 800), "the next one leads to the third page");
    check(under(at_first, third, 0, 380) && under(at_first, second, 500, 800), "one that begins meanwhile starts with what there was");
    check(under(later, first, 0, 380) && under(later, second, 500, 800), "and leads from there to the page after it");
    app.settle();
    check(app.rests() && under(app.now(), first, 0, 800), "which is there in the end");
}

static void only_a_part() {
    const style::scoped moves(accessibility::reduced_motion, accessibility::off);
    const t_pixels first = look_of(0), second = look_of(1);
    page = 0;
    part = t_rect(200.f, 200.f, 600.f, 500.f);
    t_page app(pages);
    app.click_once("Next");
    const t_pixels begun = app.now();
    const auto pixel = [](const t_pixels& from, int x, int y) { return std::vector<int>(&from[((size_t)y * 800 + x) * 4], &from[((size_t)y * 800 + x) * 4 + 3]); };
    check(pixel(begun, 250, 450) == pixel(first, 250, 450) && pixel(begun, 550, 250) == pixel(first, 550, 250), "a part of the window has the old look at first");
    app.frames(1);
    const t_pixels next = app.now();
    check(pixel(next, 190, 450) == pixel(second, 190, 450) && pixel(next, 610, 250) == pixel(second, 610, 250) && pixel(next, 400, 550) == pixel(second, 400, 550), "and the rest the new one right after the click");
    app.frames(29);
    const t_pixels half = app.now();
    check(pixel(half, 250, 450) == pixel(second, 250, 450) && pixel(half, 550, 450) == pixel(first, 550, 450), "it's from the left to the right of that part, whichever way the ui is laid out");
    app.settle();
    check(app.rests() && under(app.now(), second, 0, 800), "it ends there too");
    part = {};
}

static void another_theme() { // what would ease is there at once under it
    const style::scoped moves(accessibility::reduced_motion, accessibility::off);
    static bool with = false, on = false;
    with = on = false;
    static const auto window = [] {
        window::begin("themes", t_vec2(0.f, 0.f), ui::size);
        core::drawlist()->fill_rect(t_vec2(0.f, 0.f), ui::size, style::tones::text);
        core::set_cursor(t_vec2(20.f, 20.f));
        if (widgets::button("Light", t_vec2(120.f, 0.f))) {
            style::themes::set(style::themes::light);
            on = true;
            if (with)
                ui::transition(shaders::sweep{}, 1.f);
        }
        widgets::toggle("Switched", &on);
        window::end();
    };
    const auto half_way = [](bool shader) {
        with = shader;
        on = false;
        t_page app(window);
        app.use([] { input::add_mouse_pos(t_vec2(400.f, 500.f)); });
        app.settle();
        const t_pixels old = app.now();
        app.press(keys::tab);
        app.use([] { input::add_key(keys::enter, true); });
        app.frames(1);
        app.use([] { input::add_key(keys::enter, false); });
        app.frames(1);
        const t_pixels begun = app.now();
        app.frames(28);
        const t_pixels half = app.now();
        app.wait(4.0);
        return std::vector<t_pixels>{ old, begun, half, app.now() };
    };
    const std::vector<t_pixels> eased = half_way(false), shown = half_way(true);
    const auto at = [](const t_pixels& from, int x, int y) { return (int)from[((size_t)y * 800 + x) * 4]; };
    const int background = 550, old = at(eased[0], 100, background), done = at(eased[3], 100, background);
    check(abs(done - old) > 100 && abs(at(eased[1], 100, background) - done) > 40, "a theme's colors ease in");
    check(at(shown[1], 100, background) == old && at(shown[1], 700, background) == old, "with a shader the window has the old ones at first");
    check(abs(at(shown[2], 100, background) - done) <= 1 && at(shown[2], 700, background) == old, "and then the new ones behind it, all the way there");
    check(under(shown[3], eased[3], 0, 800), "it's the same in the end");
}

static void when_there_is_none() {
    const t_pixels second = look_of(1);
    page = 0;
    {
        t_page app(pages);
        app.click_once("Next");
        check(page == 1 && app.rests() && under(app.picture(), second, 0, 800), "with less motion the new page is there at once");
    }
    const style::scoped moves(accessibility::reduced_motion, accessibility::off);
    {
        static bool ask = false;
        ask = false;
        t_page app([] {
            window::begin("plain", t_vec2(0.f, 0.f), ui::size);
            if (std::exchange(ask, false)) {
                ui::transition(shaders::across{}, 1.f);
                ui::transition({}, 1.f);
                ui::transition(shaders::sweep{}, 0.f);
            }
            window::end();
        });
        ask = true;
        app.frames(1);
        check(!ask && app.rests(), "nothing happens with a shader that has no progress, without one or in no time");
    }
    {
        page = 0;
        t_page app(pages);
        app.click_once("Next");
        app.frames(10);
        check(!app.rests(), "one goes on");
        app.resize(t_vec2(640.f, 500.f));
        app.frames(2);
        check(app.rests(), "until the window has another size");
        app.settle();
        app.resize(window_size);
        app.settle();
        const t_pixels last = app.now();
        check(under(last, look_of(1), 0, 800), "then there's what it lead to");
    }
    {
        page = 0;
        t_page app(pages);
        app.click_once("Next");
        app.frames(10);
        accessibility::reduced_motion = accessibility::on;
        app.frames(2);
        accessibility::reduced_motion = accessibility::off;
        check(app.rests(), "or the user wants less of it");
    }
    {
        page = 0;
        t_page app(pages);
        app.click_once("Next");
        app.frames(10);
        app.use([] { platform::lose_device("trying it"); });
        app.frames(3);
        check(app.rests() && under(app.now(), second, 0, 800), "or the graphics device is lost, with the picture");
    }
    check(!platform::kept_frame(), "no picture is left over");
}

static void of_its_own() { // every ui
    const style::scoped moves(accessibility::reduced_motion, accessibility::off);
    page = 0;
    t_page app(pages);
    app.click_once("Next");
    app.frames(10);
    static bool drawn = false;
    t_page other([] {
        window::begin("other", t_vec2(0.f, 0.f), ui::size);
        core::drawlist()->fill_rect(t_vec2(0.f, 0.f), ui::size, t_color(10, 200, 200));
        drawn = true;
        window::end();
    });
    const t_pixels picture = other.picture();
    check(drawn && picture[3 * 4 * 100] == 10 && picture[(300 * 800 + 700) * 4] == 10, "it isn't drawn in another ui");
    app.settle();
    check(app.rests(), "and goes on in its own");
}

int main(int argc, char** argv) {
    from_the_right = argc > 1 && std::string_view(argv[1]) == "--from-the-right";
    if (!testing::start(window_size))
        return 1;
    from_page_to_page();
    only_a_part();
    another_theme();
    when_there_is_none();
    of_its_own();
    return testing::finish();
}
