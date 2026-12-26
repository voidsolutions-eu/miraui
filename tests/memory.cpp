#include <ui/testing/testing.h>
#include <ui/effects/memory.h>
#include <shaders/burns.h>
#include <shaders/counts.h>
#include <shaders/develops.h>
#include <shaders/echo.h>
#include <shaders/leaves.h>
#include <shaders/spreads.h>
#include <shaders/strokes.h>
#include <shaders/trail.h>

// shaders that remember what they returned a moment ago: how often that is, when they come to rest, and that it stays with what it
// belongs to while that's resized, moved, hidden and drawn somewhere else

using namespace celosia;
using testing::check;

static bool from_the_right = false;

typedef std::vector<unsigned char> t_pixels;

static t_vec2 window_size = { 800.f, 600.f };

static t_vec4 pixel(const t_pixels& from, float x, float y) { // 0 to 255
    const size_t at = ((size_t)y * (size_t)window_size.x + (size_t)x) * 4;
    return at + 3 < from.size() ? t_vec4(from[at], from[at + 1], from[at + 2], from[at + 3]) : t_vec4(-1.f, -1.f, -1.f, -1.f);
}

struct t_page : testing::t_app {
    explicit t_page(void (*page)(), bool moves = true) : t_app((accessibility::reduced_motion = accessibility::on, page)) {
        use([] {
            ui::right_to_left = from_the_right;
            style::window::noise = 0.f;
        });
        frames(3); // none of these is drawn, so the first step comes after them
        if (moves)
            accessibility::reduced_motion = accessibility::off;
    }
    ~t_page() { accessibility::reduced_motion = accessibility::on; }
    t_pixels now() { // the last frame, picture() is one more
        t_pixels out;
        use([&out] { out = platform::capture(); });
        return out;
    }
    t_vec4 at(float x, float y) { return pixel(now(), x, y); }
    bool rests() { // the window does, until something happens
        bool out = false;
        use([&out] { out = ui::idle() && ui::wait_time() >= ui::idle_interval; });
        return out;
    }
    void mouse(t_vec2 at) { use([at] { input::add_mouse_pos(at); }); }
    void mouse_away() { use([] { input::add_mouse_pos(t_vec2(-FLT_MAX, -FLT_MAX)); }); }
    int until_rest(int most = 400) { // how many frames that takes, 0 when it doesn't
        for (int count = 1; count <= most; count++) {
            frames(1);
            if (rests())
                return count;
        }
        return 0;
    }
};

static void begin() {
    window::begin("page", t_vec2(0.f, 0.f), ui::size);
    core::drawlist()->fill_rect(t_vec2(0.f, 0.f), ui::size, t_color(0, 0, 0));
}

static effects::t_fill fill; // what's drawn, and where
static t_rect place;
static bool is_there = true;
static t_color behind_it = t_color(0, 0, 0);
static t_rect shown;         // in the window

static void one() {
    begin();
    core::drawlist()->fill_rect(place.min, place.max, behind_it);
    if (is_there)
        effects::draw(core::drawlist(), place.min, place.max, fill);
    shown = core::in_window(place);
    window::end();
}

static t_vec2 in_window(float x, float y) { return t_vec2(from_the_right ? window_size.x - x : x, y); }
static t_vec4 middle(const t_pixels& from) { return pixel(from, shown.center().x, shown.center().y); }
static int counted(t_page& app) { return (int)middle(app.now()).x; } // by shaders::counts, how many steps there were
static bool near(float a, float b, float by) { return fabsf(a - b) <= by; }
static bool is_red(const t_vec4& color) { return color.x > 40.f && color.y < 10.f; }

static void in_a_frame() { // before that the app has no shader with a memory
    static const auto page = [] {
        begin();
        for (int i = 0; i < 2; i++)
            effects::draw(core::drawlist(), t_vec2(20.f, 20.f + 120.f * i), t_vec2(220.f, 120.f + 120.f * i), shaders::counts{});
        window::end();
    };
    t_page app(page);
    app.frames(3);
    const t_vec2 one = in_window(120.f, 70.f), other = in_window(120.f, 190.f);
    check(app.at(one.x, one.y).x == 3.f && app.at(other.x, other.y).x == 3.f, "the first one can come up in the middle of a frame");
}

static void as_often_as_it_says() {
    fill = shaders::counts{};
    place = t_rect(20.f, 20.f, 220.f, 120.f);
    t_page app(one, false);
    check(middle(app.picture()).x == 1.f && middle(app.picture()).x == 1.f, "with less motion there's only its first step");
    app.frames(4);
    check(app.rests(), "and the window rests");

    accessibility::reduced_motion = accessibility::off;
    const auto in = [&app](int frames, float a_second) { // so many steps
        fill = shaders::counts{ .fps = a_second };
        app.frames(3);
        const int before = counted(app);
        app.frames(frames);
        return counted(app) - before;
    };
    check(in(20, 60.f) == 20, "60 steps a second are one in every frame of a display that shows 60");
    check(in(20, 30.f) == 10 && !app.rests(), "30 are one in every other");
    check(in(20, 24.f) == 8, "24 are two in five");
    check(in(10, 120.f) == 20, "120 are two in each");
    check(in(20, 0.f) == 20, "without a number there's one in every frame");
    {
        const style::scoped faster(ui::fixed_step, 1.f / 144.f);
        check(near((float)in(72, 60.f), 30.f, 1.f), "on a faster display there are as many");
    }
    {
        const style::scoped slower(ui::fixed_step, 1.f / 40.f);
        check(near((float)in(10, 60.f), 15.f, 1.f), "on a slower one too");
    }
    const int before = counted(app);
    {
        const style::scoped very_slow(ui::fixed_step, 0.5f);
        app.frames(1);
    }
    const int after = counted(app);
    app.frames(10);
    check(after - before >= 4 && after - before <= 5 && counted(app) - after == 10, "what a frame that took long missed isn't made up for");
}

static void comes_to_rest() {
    fill = shaders::counts{ .most = 20.f };
    place = t_rect(20.f, 20.f, 220.f, 120.f);
    t_page app(one, false);
    app.frames(10); // none of these is drawn
    const bool rested = app.rests();
    accessibility::reduced_motion = accessibility::off;
    app.frames(1);
    check(rested && !app.rests() && counted(app) == 1, "the first step wakes a window that rests");
    app.frames(9);
    check(!app.rests() && counted(app) > 8 && counted(app) < 20, "it goes on");
    const int frames = app.until_rest();
    check(frames > 5 && counted(app) == 20, "until nothing in it changes anymore, then the window rests");
    app.frames(100);
    check(app.rests() && effects::steps.empty() && counted(app) == 20, "and stays like that");
    fill = shaders::counts{ .most = 30.f };
    app.frames(3);
    check(!app.rests() && counted(app) == 23, "until it's given something else");
    check(app.until_rest() > 0 && counted(app) == 30, "then it goes on from where it was");

    app.use([] { input::add_focus(false); });
    fill = shaders::counts{ .most = 40.f };
    app.frames(20);
    check(app.rests() && counted(app) == 31, "while the window isn't used there's one step for something new");
    app.use([] { input::add_focus(true); });
    check(app.until_rest() > 0 && counted(app) == 40, "and the others after that");
}

static void behind_the_mouse() {
    fill = shaders::trail{};
    place = t_rect(100.f, 100.f, 500.f, 400.f);
    t_page app(one);
    check(app.until_rest() > 0 && app.at(shown.center().x, shown.center().y).x == 0.f, "there's nothing at first");
    const t_vec2 a = in_window(130.f, 180.f), b = in_window(470.f, 330.f);
    app.mouse(a);
    app.frames(1);
    app.mouse(b);
    app.frames(1);
    const t_pixels line = app.now();
    bool whole = true;
    for (int i = 0; i <= 20; i++) {
        const t_vec2 at = lerp(a, b, i / 20.f);
        whole &= is_red(pixel(line, at.x, at.y));
    }
    check(whole && !is_red(pixel(line, a.x, b.y)), "the mouse leaves no gaps, however far it goes in a frame");
    const float first = middle(line).x;
    app.frames(10);
    const float later = middle(app.now()).x;
    check(later > 20.f && later < first * 0.5f && app.at(b.x, b.y).x > 250.f, "what it left behind fades, and where it is it stays");
    check(app.until_rest() > 0 && middle(app.now()).x == 0.f && app.at(b.x, b.y).x > 250.f, "until it's gone, then the window rests with the mouse in it");
    app.mouse(a);
    app.frames(1);
    check(is_red(app.at(a.x, a.y)) && is_red(middle(app.now())), "the mouse wakes it");
    app.mouse_away();
    app.frames(30);
    check(app.until_rest() > 0 && app.at(a.x, a.y).x == 0.f, "and leaves nothing once it's not over the window");
}

static void with_a_brush() {
    fill = shaders::strokes{};
    place = t_rect(100.f, 100.f, 500.f, 400.f);
    t_page app(one);
    float y = 140.f;
    std::vector<t_vec4> middles;
    for (const int frames : { 1, 3, 40 }) { // a stroke that takes as many
        app.mouse(in_window(140.f, y));
        app.frames(2);
        for (int i = 1; i <= frames; i++) {
            app.mouse(in_window(lerp(140.f, 460.f, i / (float)frames), y));
            app.frames(1);
        }
        app.frames(5); // it doesn't go on while the mouse rests
        const t_pixels now = app.now();
        for (const float x : { 220.f, 300.f, 380.f }) {
            const t_vec2 at = in_window(x, y);
            middles.push_back(pixel(now, at.x, at.y));
        }
        y += 60.f;
        app.mouse_away(); // there's no stroke to the next one
        app.frames(2);
    }
    bool same = true;
    for (const t_vec4& color : middles)
        same &= near(color.x, 127.5f, 2.f);
    check(same, "a brush leaves the same in the middle of a stroke, however fast it was");
    const t_pixels now = app.now();
    const auto beside = [&](float y) { const t_vec2 at = in_window(300.f, y); return pixel(now, at.x, at.y).x; };
    check(near(beside(260.f - 12.f), 127.5f * 0.37f, 6.f) && near(beside(260.f + 12.f), 127.5f * 0.37f, 6.f), "less of it at its sides");
    check(beside(230.f) < 2.f && pixel(now, in_window(120.f, 300.f).x, 300.f).x < 2.f, "and nothing next to it or between two of them");
    check(app.until_rest() > 0, "then the window rests");
}

static int red_pixels(const t_pixels& from, float y) {
    int count = 0;
    for (int x = 0; x < (int)window_size.x; x++)
        count += is_red(pixel(from, (float)x, y));
    return count;
}

static void resized() {
    fill = shaders::trail{ .stays = 1.f }; // for good
    place = t_rect(100.f, 100.f, 500.f, 400.f);
    t_page app(one);
    const t_vec2 dot = in_window(300.f, 250.f);
    app.mouse(dot);
    app.frames(2);
    app.mouse_away();
    app.frames(2);
    const auto in_place = [&](float wide) {
        const t_pixels now = app.now();
        return is_red(pixel(now, dot.x, dot.y)) && near((float)red_pixels(now, dot.y), wide, 2.f) && !is_red(pixel(now, dot.x, dot.y - 20.f)) && !is_red(pixel(now, dot.x, dot.y + 20.f));
    };
    check(in_place(20.f), "a dot stays where the mouse was");
    place.max = t_vec2(620.f, 520.f);
    app.frames(4);
    check(in_place(20.f), "and where it is when there's more room");
    place.max = t_vec2(400.f, 300.f);
    app.frames(4);
    check(in_place(20.f), "or less");
    for (int i = 0; i < 40; i++) {
        place.max = place.max + t_vec2(3.f, 2.f);
        app.frames(1);
    }
    check(in_place(20.f), "also a little in every frame");
    place = t_rect(120.f, 90.f, 520.f, 390.f);
    app.frames(4);
    const float to_side = in_window(320.f, 0.f).x;
    check(is_red(app.at(to_side, 240.f)) && !is_red(app.at(dot.x + (dot.x - to_side) * 0.5f, 252.f)), "it moves along with the shape");
    check(app.until_rest() > 0, "and comes to rest there");
    app.use([] { style::set_scale(2.f); });
    place = t_rect(100.f, 100.f, 700.f, 600.f);
    app.frames(4);
    const t_vec2 larger_dot = in_window(100.f + 200.f * 2.f, 100.f + 150.f * 2.f);
    check(is_red(app.at(larger_dot.x, larger_dot.y)) && near((float)red_pixels(app.now(), larger_dot.y), 40.f, 3.f), "a ui that's twice as large has all of it twice as large");
    app.use([] { style::set_scale(1.f); });
}

static void from_pixel_to_pixel() {
    fill = shaders::spreads{ .tint = t_color(255, 0, 0) };
    place = t_rect(100.f, 100.f, 500.f, 200.f);
    t_page app(one);
    const auto wide = [&] { return red_pixels(app.now(), 150.f); };
    app.frames(1);
    const int before = wide();
    app.frames(20);
    check(before > 0 && wide() - before == 40 && is_red(app.at(shown.min.x + 2.f, 150.f)), "texel is one of the memory's pixels, two of the display's with a grid of 2");
    fill = shaders::spreads{ .tint = t_color(255, 0, 0), .grid = 5.f };
    app.frames(2);
    const int now = wide();
    app.frames(10);
    check(near((float)(wide() - now), 50.f, 2.f), "five with one of 5, what was there stays");
    check(app.until_rest() > 0 && near((float)wide(), 400.f, 1.f), "in the end it's everywhere");
}

static void around_it() {
    fill = shaders::leaves{};
    place = t_rect(300.f, 200.f, 500.f, 300.f);
    t_page app(one);
    const t_vec2 beside(shown.min.x - 10.f, 250.f), too_far(shown.min.x - 40.f, 250.f), in_it(shown.min.x + 10.f, 250.f);
    app.mouse(too_far);
    app.frames(1);
    app.mouse(in_it);
    app.frames(2);
    app.mouse_away();
    app.frames(1);
    check(is_red(app.at(beside.x, beside.y)) && is_red(app.at(in_it.x, in_it.y)) && !is_red(app.at(too_far.x, too_far.y)), "with an outside it remembers what's around the shape too, as far as that goes");
    check(app.until_rest() > 0 && app.at(beside.x, beside.y).x == 0.f, "and comes to rest there as well");
}

static std::vector<int> order;
static t_vec2 places[4]; // in the window

static void buttons() {
    begin();
    core::set_cursor(t_vec2(20.f, 20.f));
    for (const int i : order) {
        core::push_id(i);
        widgets::button("", t_vec2(200.f, 40.f));
        places[i] = core::in_window(core::last.rect).center();
        core::pop_id();
    }
    window::end();
}

static void each_its_own() {
    order = { 0 };
    t_page app(buttons);
    app.use([] {
        style::themes::t_theme mine = style::themes::dark;
        mine.fills.button = shaders::counts{};
        style::themes::set(mine, true);
    });
    app.frames(20);
    order = { 0, 1 };
    app.frames(20);
    order = { 2, 1, 0 };
    app.frames(20);
    const t_pixels now = app.now();
    const auto of = [&](int i) { return pixel(now, places[i].x, places[i].y).x; };
    check(near(of(0), 60.f, 4.f) && near(of(1), 40.f, 2.f) && near(of(2), 20.f, 2.f), "a theme's buttons each have their own, and keep it when they change places");
}

static void several_in_one() { // place, without a widget
    static bool other = false;
    other = false;
    t_page app([] {
        begin();
        const auto draw = [](float y, const effects::t_fill& with) { effects::draw(core::drawlist(), t_vec2(20.f, y), t_vec2(120.f, y + 50.f), with); };
        draw(20.f, shaders::counts{});
        draw(100.f, shaders::counts{ .fps = 30.f });
        if (other)
            draw(180.f, shaders::trail{});
        draw(260.f, shaders::counts{ .most = 5.f });
        window::end();
    });
    app.frames(30);
    other = true;
    app.frames(10);
    const t_pixels now = app.now();
    const float x = in_window(70.f, 0.f).x;
    check(near(pixel(now, x, 45.f).x, 42.f, 3.f) && near(pixel(now, x, 125.f).x, 21.f, 2.f) && pixel(now, x, 285.f).x == 5.f, "so do several that are drawn one after the other");
}

static void out_of_sight() {
    fill = shaders::counts{};
    place = t_rect(20.f, 20.f, 220.f, 120.f);
    t_page app(one);
    app.frames(20);
    const int before = counted(app);
    const t_vec2 at = shown.center();
    place = t_rect(20.f, 720.f, 220.f, 820.f);
    check(app.until_rest(20) > 0, "one that's scrolled away lets the window rest");
    app.frames(100);
    check(app.rests(), "for as long as it is");
    place = t_rect(20.f, 20.f, 220.f, 120.f);
    app.frames(1);
    const int back = (int)app.at(at.x, at.y).x;
    app.frames(10);
    check(back > before && back <= before + 5 && counted(app) == back + 10, "and goes on from where it was");

    is_there = false; // on another page
    app.wait(5.0);
    is_there = true;
    app.frames(1);
    const int again = counted(app);
    check(again > back + 10 && again <= back + 15, "it's kept for a while when it isn't drawn at all");
    is_there = false;
    app.wait(12.0);
    is_there = true;
    app.frames(2);
    check(counted(app) == 2, "but not for good");
}

static void what_is_behind() {
    fill = shaders::echo{};
    place = t_rect(200.f, 200.f, 400.f, 300.f);
    behind_it = t_color(200, 0, 0);
    t_page app(one);
    check(app.until_rest() > 0 && near(middle(app.now()).x, 200.f, 1.f), "it can remember what's behind it, and rests when that does");
    behind_it = t_color(0, 0, 200);
    app.frames(2);
    const t_vec4 between = middle(app.now());
    check(between.x > 100.f && between.x < 180.f && between.z > 20.f && between.z < 100.f, "something else there wakes it");
    int copied = -1;
    app.use([&copied] { copied = platform::frame_stats.copied_pixels; });
    check(copied == 0 && !app.rests(), "and is only copied for it once");
    check(app.until_rest() > 0 && near(middle(app.now()).z, 200.f, 1.f) && middle(app.now()).x < 2.f, "and it goes over to that");
    bool all = true;
    for (int early = 0; early < 12; early++) { // the graphics card may just be saying that nothing changes anymore
        behind_it = t_color(early % 2 ? 200 : 0, 200, 0);
        const int frames = app.until_rest();
        behind_it = t_color(0, 0, 200);
        app.until_rest();
        behind_it = t_color(early % 2 ? 200 : 0, 200, 0);
        app.frames(frames - early);
        behind_it = t_color(0, 0, 200);
        all &= frames > early && app.until_rest() > 0 && near(middle(app.now()).z, 200.f, 1.f) && middle(app.now()).y < 2.f;
    }
    check(all, "also when that comes right before it would have rested");
    behind_it = t_color(0, 0, 0);
}

static void with_a_picture() {
    const t_rgba yellow = rgba(255, 255, 0), blue = rgba(0, 0, 255);
    const t_texture photo = platform::create_texture((const unsigned char*)&yellow, 1, 1);
    fill = shaders::develops{ .photo = photo };
    place = t_rect(200.f, 200.f, 400.f, 300.f);
    {
        t_page app(one);
        app.frames(2);
        const float early = middle(app.now()).x;
        check(early > 20.f && early < 200.f && app.until_rest() > 0 && near(middle(app.now()).x, 255.f, 1.f) && middle(app.now()).z < 2.f, "a picture works along with it");
        platform::update_texture(photo, (const unsigned char*)&blue, 1, 0, 0, 1, 1);
        app.frames(2);
        const float mixed = middle(app.now()).z;
        check(mixed > 40.f && mixed < 200.f && app.until_rest() > 0 && near(middle(app.now()).z, 255.f, 1.f), "and wakes it when it's painted over");
    }
    platform::destroy_texture(photo);
}

static int page = 0;
static void from_page_to_page() {
    page = 0;
    static bool go = false;
    t_page app([] {
        begin();
        if (std::exchange(go, false)) {
            ui::transition(shaders::burns{}, 1.f);
            page++;
        }
        const t_color colors[] = { t_color(200, 0, 0), t_color(0, 200, 0), t_color(0, 0, 200) };
        core::drawlist()->fill_rect(t_vec2(0.f, 0.f), ui::size, colors[page]);
        window::end();
    });
    app.frames(2);
    go = true;
    app.frames(2);
    check(app.at(700.f, 300.f).x > 190.f, "a transition can have a memory");
    app.frames(18);
    t_pixels now = app.now();
    check(pixel(now, 300.f, 300.f).y > 190.f && pixel(now, 500.f, 300.f).x > 190.f, "that knows how far it is");
    app.frames(60);
    check(app.at(700.f, 300.f).y > 190.f, "until it's there");
    go = true;
    app.frames(3);
    now = app.now();
    check(pixel(now, 200.f, 300.f).y > 190.f && pixel(now, 10.f, 300.f).z > 190.f, "and the next one begins from the start");
    app.settle();
}

static void once_more() { // next to the mouse
    static t_rect card;
    t_page app([] {
        begin();
        core::set_cursor(t_vec2(40.f, 40.f));
        widgets::button("", t_vec2(200.f, 60.f));
        widgets::drags(1);
        card = core::in_window(core::last.rect);
        window::end();
    });
    app.use([] {
        style::themes::t_theme mine = style::themes::dark;
        mine.fills.button = shaders::counts{ .most = 10.f };
        style::themes::set(mine, true);
    });
    app.frames(30);
    const t_vec2 from = card.center(), to(400.f, 400.f);
    app.mouse(from);
    app.frames(2);
    app.use([] { input::add_mouse_button(input::left, true); });
    app.frames(1);
    for (int i = 1; i <= 20; i++) {
        app.mouse(lerp(from, to, i / 20.f));
        app.frames(1);
    }
    app.frames(30);
    const t_pixels now = app.now();
    const t_vec4 left = pixel(now, from.x + 30.f, from.y + 10.f), taken = pixel(now, to.x + 30.f, to.y + 10.f);
    check(near(taken.y, 165.f, 4.f) && left.y > 40.f && left.y < 100.f, "what's dragged shows what it remembers next to the mouse too");
    app.use([] { input::add_mouse_button(input::left, false); });
    app.settle();
}

static void starts_over() {
    fill = shaders::counts{};
    place = t_rect(20.f, 20.f, 220.f, 120.f);
    t_page app(one);
    app.frames(30);
    check(counted(app) >= 30, "before the graphics device is lost");
    app.use([] { platform::lose_device("trying it"); });
    app.frames(4);
    check(counted(app) > 0 && counted(app) <= 4, "it begins again with another one");

    t_page other(one);
    other.frames(3);
    const int its = counted(other);
    app.frames(3);
    check(its <= 6 && counted(app) >= 6, "and every ui has its own");
}

int main(int argc, char** argv) {
    from_the_right = argc > 1 && std::string_view(argv[1]) == "--from-the-right";
    if (!testing::start(window_size))
        return 1;
    in_a_frame();
    as_often_as_it_says();
    comes_to_rest();
    behind_the_mouse();
    with_a_brush();
    resized();
    from_pixel_to_pixel();
    around_it();
    each_its_own();
    several_in_one();
    out_of_sight();
    what_is_behind();
    with_a_picture();
    from_page_to_page();
    once_more();
    starts_over();
    return testing::finish();
}
