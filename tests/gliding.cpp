#include <ui/testing/testing.h>
#include <algorithm>
#include <map>
#include <random>

// what goes to its new place when it has another one: layout::glides()

using namespace celosia;
using testing::check;

static bool from_the_right = false;

struct t_shown { t_rect rect; t_vec2 glides; int frame; bool drawn = true; }; // where one was drawn, and how far that's from its place. a list also has a few that aren't, for the keyboard
typedef std::map<std::string, t_shown> t_places;
struct t_dice { // they fall the same way everywhere. std::shuffle() and the order arguments are worked out in are up to the compiler
    std::mt19937 numbers;
    int below(int count) { return (int)(numbers() % (unsigned)count); }
    template<class T> void shuffle(std::vector<T>& all) {
        for (int i = (int)all.size(); i > 1; i--)
            std::swap(all[i - 1], all[below(i)]);
    }
};
static t_places shown; // in this frame

static t_vec2 place(const t_shown& one) { return one.rect.min - one.glides; }
static float length(t_vec2 way) { return sqrtf(length_squared(way)); }
static bool same(t_vec2 a, t_vec2 b, float by = 0.6f) { return fabsf(a.x - b.x) <= by && fabsf(a.y - b.y) <= by; }

struct t_page : testing::t_app {
    explicit t_page(void (*page)()) : t_app(page) {
        use([] {
            ui::right_to_left = from_the_right;
            style::window::noise = 0.f;
        });
        settle();
    }
    t_places step(int count = 1) { // the last of so many frames
        frames(count);
        return shown;
    }
    void mouse(t_vec2 at) { // where something was drawn
        use([at] { input::add_mouse_pos(core::in_window(at)); });
        frames(1);
    }
    void button(bool down) {
        use([down] { input::add_mouse_button(input::left, down); });
        frames(1);
    }
    std::vector<unsigned char> now() { // the last frame
        std::vector<unsigned char> out;
        use([&out] { out = platform::capture(); });
        return out;
    }
    bool rests() { // nothing glides
        return std::all_of(shown.begin(), shown.end(), [](const auto& one) { return one.second.glides.x == 0.f && one.second.glides.y == 0.f; });
    }
};

static bool can_be_seen(const t_rect& rect) { return rect.max.y > 22.f && rect.min.y < 518.f && rect.max.x > 22.f && rect.min.x < 778.f; } // more than the pixel at the edge of the area, where those that come from farther away begin
static float farthest(const t_places& before, const t_places& after) { // that one of those in both has moved
    float out = 0.f;
    for (const auto& [name, one] : after)
        if (const auto was = before.find(name); was != before.end() && (can_be_seen(one.rect) || can_be_seen(was->second.rect)))
            out = larger(out, length(one.rect.min - was->second.rect.min));
    return out;
}
static bool all_at(const t_places& now, const t_places& there) { // each of those is where that one was
    return std::all_of(now.begin(), now.end(), [&](const auto& one) { const auto was = there.find(one.first); return was == there.end() || same(one.second.rect.min, was->second.rect.min); });
}
static bool same_places(const t_places& now, const t_places& then) {
    return now.size() == then.size() && std::all_of(now.begin(), now.end(), [&](const auto& one) { const auto was = then.find(one.first); return was != then.end() && same(place(one.second), place(was->second)); });
}

// cards

struct t_card { std::string name; float height = 60.f; std::string text; bool on = false; int clicks = 0; };
static std::vector<t_card> cards;
static enum { in_a_grid, in_a_flow, under_each_other, in_rows } laid_out = in_a_grid;
static float above = 0.f, area_width = 0.f;
static t_id area = 0;
static double content = 0.0;
static bool with_widgets = false, anywhere = false;

static void draw(t_card& card) {
    const t_vec2 at = core::cursor(), size(laid_out == in_a_flow ? 60.f + (float)card.name.size() * 6.f : core::room().x, with_widgets ? 90.f : card.height);
    shown[card.name] = { t_rect(at, at + size), core::surface()->glide, core::frame(), core::surface()->clip.width() > 0.f };
    core::drawlist()->fill_rect(at, at + size, t_color(40, 200, 80));
    if (with_widgets) {
        if (widgets::button("Press", t_vec2(80.f, 0.f)))
            card.clicks++;
        widgets::text_box(("text of " + card.name).c_str(), &card.text);
        widgets::toggle("On", &card.on);
        core::set_cursor(at - core::surface()->pos + t_vec2(0.f, (float)core::surface()->scroll));
    }
    core::layout(size);
}

static void cards_page() {
    if (!core::trial)
        shown.clear();
    window::begin("cards", t_vec2(0.f, 0.f), ui::size);
    core::drawlist()->fill_rect(t_vec2(0.f, 0.f), ui::size, t_color(20, 20, 60));
    core::set_cursor(t_vec2(20.f, 20.f));
    scroll_area::begin("area", t_vec2(area_width > 0.f ? area_width : 760.f, 500.f));
    area = core::surface()->id;
    content = core::surface()->content_height;
    if (above > 0.f)
        core::layout(t_vec2(100.f, above));
    const auto one = [](int i) { layout::glides(cards[i].name.c_str(), [&] { draw(cards[i]); }, { .anywhere = anywhere }); };
    if (laid_out == in_a_grid)
        layout::grid(200.f, (int)cards.size(), one);
    else if (laid_out == in_a_flow)
        layout::flow((int)cards.size(), one);
    else if (laid_out == in_rows)
        widgets::list("rows", (int)cards.size(), one);
    else
        for (int i = 0; i < (int)cards.size(); i++)
            one(i);
    scroll_area::end();
    window::end();
}

static void deal(int count, float height = 60.f) {
    cards.clear();
    for (int i = 0; i < count; i++)
        cards.push_back({ "card " + std::to_string(i + 1), height });
    above = area_width = 0.f;
    with_widgets = anywhere = false;
    laid_out = in_a_grid;
}

static t_vec4 pixel(const std::vector<unsigned char>& from, t_vec2 at) { // where that was drawn
    if (from_the_right)
        at.x = 800.f - at.x;
    const size_t i = ((size_t)at.y * 800 + (size_t)at.x) * 4;
    return i + 3 < from.size() ? t_color((int)from[i], (int)from[i + 1], (int)from[i + 2]) : t_color(0, 0, 0);
}

static void to_another_place() {
    for (const auto how : { in_a_grid, in_a_flow, under_each_other, in_rows }) {
        deal(7);
        laid_out = how;
        const std::string where = how == in_a_grid ? " in a grid" : how == in_a_flow ? " in a flow" : how == in_rows ? " in a list" : " under each other";
        t_page app(cards_page);
        const t_places before = app.step();
        check(before.size() == 7 && app.rests(), ("cards are where they belong" + where).c_str());
        std::rotate(cards.begin(), cards.begin() + 2, cards.end());
        const t_places first = app.step();
        check(all_at(first, before), ("with another order they're where they were in the first frame" + where).c_str());
        check(!same(place(first.at("card 1")), place(before.at("card 1"))) && same(place(first.at("card 3")), place(before.at("card 1"))), ("and have their new place already" + where).c_str());
        const double height = content;
        t_places last = first;
        bool closer = true, steady = true, places = true;
        float most = 0.f;
        for (int i = 0; i < 40; i++) {
            const t_places now = app.step();
            for (const auto& [name, one] : now)
                closer &= length(one.glides) <= length(last.at(name).glides) + 1.f;
            most = larger(most, farthest(last, now));
            places &= same_places(now, first);
            steady &= content == height;
            last = now;
        }
        check(closer && most > 5.f, ("they come closer to it in each frame" + where).c_str());
        check(most < length(first.at("card 1").glides) * 0.2f, ("without a jump" + where).c_str());
        check(steady && places, ("while the room for them stays what it is" + where).c_str());
        check(app.rests() && same_places(last, first), ("and they get there" + where).c_str());
        const int frame = last.at("card 1").frame;
        app.settle();
        check(shown.at("card 1").frame - frame < 40, ("then nothing moves anymore" + where).c_str());
    }
}

static void laid_out_in_another_way() {
    deal(9);
    t_page app(cards_page);
    const auto goes_from_there = [&app](const char* what) {
        const t_places before = app.step(), first = (laid_out = laid_out == in_a_grid ? in_a_flow : in_a_grid, app.step());
        check(all_at(first, before) && !app.rests() && !same(place(first.at("card 9")), place(before.at("card 9"))), what);
        app.settle();
        check(app.rests(), "and gets there");
    };
    goes_from_there("what's in a flow from now on, and was in a grid, goes there from its place in that");
    goes_from_there("the other way round as well");
    anywhere = true;
    cards.resize(7); // a list only has the rows that show
    app.settle();
    const t_places before = app.step(), first = (laid_out = in_rows, app.step());
    check(all_at(first, before) && !app.rests(), "into a list too, when only the name counts");
    app.settle();
    check(app.rests(), "all the way");
}

static void when_it_changes_again() { // before they're there
    deal(9);
    t_page app(cards_page);
    app.step();
    t_dice dice{ std::mt19937(7) };
    t_places last = shown;
    float most = 0.f, at_first = 0.f;
    for (int i = 0; i < 60; i++) {
        dice.shuffle(cards);
        t_places now = app.step();
        at_first = larger(at_first, farthest(last, now));
        last = now;
        for (int frames = dice.below(12); frames > 0; frames--) {
            now = app.step();
            most = larger(most, farthest(last, now));
            last = now;
        }
    }
    check(most > 20.f && most < 120.f && at_first <= most * 1.2f, "they turn round on their way, and don't jump either");
    app.settle();
    check(app.rests(), "and come to rest");
}

static void new_ones_fade_in() {
    deal(8);
    const t_vec4 card = t_color(40, 200, 80), ground = t_color(20, 20, 60);
    const auto is = [](const t_vec4& a, const t_vec4& b) { return fabsf(a.x - b.x) < 0.02f && fabsf(a.y - b.y) < 0.02f && fabsf(a.z - b.z) < 0.02f; };
    t_page app(cards_page);
    {
        testing::t_app fresh(cards_page);
        fresh.use([] { ui::right_to_left = from_the_right, style::window::noise = 0.f; });
        fresh.frames(1);
        std::vector<unsigned char> pixels;
        fresh.use([&] { pixels = platform::capture(); });
        check(is(pixel(pixels, shown.at("card 2").rect.center()), card), "with the page they're there at once");
    }
    cards.push_back({ "new" }); // in the last line, where nothing goes over it
    app.step();
    const t_vec2 at = shown.at("new").rect.center();
    check(same(shown.at("new").glides, t_vec2()), "a new one is at its place");
    const t_vec4 first = pixel(app.now(), at);
    app.step(5);
    const t_vec4 later = pixel(app.now(), at);
    app.settle();
    const t_vec4 done = pixel(app.now(), at);
    check(is(first, ground) && later.y > first.y + 0.1f && later.y < done.y - 0.02f && is(done, card), "and fades in");

    // scrolled into view it was there all along
    deal(400);
    laid_out = in_rows;
    for (int i = 0; i < 400; i++)
        cards[i].height = 20.f + (float)(i * 37 % 60);
    t_page rows(cards_page);
    rows.step();
    bool rested = true, full = true;
    for (int i = 0; i < 60; i++) {
        rows.use([i] {
            core::t_surface* const s = core::find(area);
            s->scroll_target = (double)(i * 7919 % 1000) / 1000.0 * s->scroll_max;
            if (i % 2)
                s->scroll_eased = s->scroll_target;
            ui::redraw();
        });
        for (int frames = 0; frames < 4; frames++) {
            rows.step();
            rested &= rows.rests();
        }
        const std::vector<unsigned char> pixels = rows.now();
        for (const auto& [name, one] : shown)
            if (one.rect.min.y > 30.f && one.rect.max.y < 510.f)
                full &= is(pixel(pixels, one.rect.center()), card);
    }
    check(rested && full, "rows that are scrolled into view neither fade in nor glide");
    rows.settle();
    std::reverse(cards.begin(), cards.end());
    const t_places before = shown;
    rows.step();
    int fading = 0, there = 0;
    const std::vector<unsigned char> pixels = rows.now();
    for (const auto& [name, one] : shown)
        if (one.rect.min.y > 30.f && one.rect.max.y < 510.f)
            (is(pixel(pixels, one.rect.center()), ground) ? fading : there)++;
    check(fading > 5 && there <= 2, "rows from somewhere else in the list do when it's sorted");
}

static void scrolled_to_the_end() { // where it gets shorter
    deal(60);
    t_page app(cards_page);
    app.use([] {
        core::t_surface* const s = core::find(area);
        s->scroll_target = s->scroll_eased = s->scroll_max;
    });
    app.settle();
    const t_places before = shown;
    cards.erase(cards.begin() + 40, cards.begin() + 57);
    t_places last = app.step();
    check(all_at(last, before), "what's left is where it was when the content gets shorter than what's scrolled away");
    float most = 0.f;
    for (int i = 0; i < 40; i++) {
        const t_places now = app.step();
        most = larger(most, farthest(last, now));
        last = now;
    }
    const float way = length(last.at("card 60").rect.min - before.at("card 60").rect.min);
    check(way > 30.f && most < larger(way, 200.f) * 0.2f, "and goes on from there");
    check(app.rests() && last.at("card 60").rect.max.y <= 520.f, "down to the new end");
}

static void only_among_the_others() { // it's another place
    deal(12);
    with_widgets = true;
    t_page app(cards_page);
    app.step();
    const auto far_off = [&] { // any of them
        float out = 0.f;
        for (const auto& [name, one] : shown)
            out = larger(out, length(one.glides));
        return out;
    };
    float most_off = 0.f;
    for (int i = 0; i < 30; i++) {
        above += 7.f;
        app.step();
        most_off = larger(most_off, far_off());
    }
    check(most_off < 10.f, "what's above them pushes them along, only the scrollbar that comes takes a little of their width");
    app.settle();
    bool rested = true;
    app.use([] { input::add_mouse_pos(t_vec2(400.f, 300.f)), input::add_wheel(-3.f); });
    for (int i = 0; i < 30; i++) {
        app.step();
        rested &= app.rests();
    }
    double scrolled = 0.0;
    app.use([&] { scrolled = core::find(area)->scroll; });
    check(rested && scrolled > 50.0, "scrolling them isn't another place");

    // the window gets narrower, step by step
    deal(12);
    area_width = 700.f;
    t_page narrower(cards_page);
    t_places last = narrower.step();
    float behind = 0.f, most = 0.f;
    int lines = 0;
    for (int i = 0; i < 200; i++) {
        area_width -= 2.f;
        const t_places now = narrower.step();
        const bool another_line = !same(t_vec2(0.f, place(now.at("card 12")).y), t_vec2(0.f, place(last.at("card 12")).y));
        lines += another_line;
        if (i < 40)
            behind = larger(behind, length(now.at("card 3").glides));
        most = larger(most, farthest(last, now));
        last = now;
    }
    check(behind <= 8.f, "they go along with their size");
    check(lines == 2 && most < 90.f, "and glide when they go to another line by that");
}

static void what_they_remember() {
    deal(9);
    with_widgets = true;
    t_page app(cards_page);
    app.click("text of card 5");
    app.type("ab");
    check(cards[4].text == "ab", "a text box in a card takes text");
    std::reverse(cards.begin(), cards.begin() + 5);
    app.type("c");
    check(cards[0].name == "card 5" && cards[0].text == "abc", "the keyboard goes along with the card it's in");
    const bool sorted = app.settle();
    app.type("d");
    check(sorted && cards[0].text == "abcd" && std::count_if(cards.begin(), cards.end(), [](const t_card& card) { return !card.text.empty(); }) == 1, "and stays there");

    // one is clicked where it's drawn, and goes on while the button is down
    for (const bool mouse_moves : { false, true }) {
        std::reverse(cards.begin(), cards.end());
        t_shown before = app.step(6).at("card 5"), moving = app.step().at("card 5");
        t_vec2 on_it = moving.rect.min + (moving.rect.min - before.rect.min) + t_vec2(40.f, 20.f);
        app.use([&] { // both in one frame
            input::add_mouse_pos(core::in_window(on_it));
            input::add_mouse_button(input::left, true);
        });
        app.step(6);
        const t_vec2 now = shown.at("card 5").rect.min;
        check(length(moving.glides) > 60.f && !t_rect(now, now + t_vec2(80.f, 36.f)).contains(on_it), "its button is gone on from under the mouse");
        if (mouse_moves)
            app.mouse(on_it + t_vec2(0.f, 9.f));
        app.button(false);
        app.settle();
        const auto it = std::find_if(cards.begin(), cards.end(), [](const t_card& card) { return card.name == "card 5"; });
        check(it->clicks == 1, mouse_moves ? "it isn't clicked when the mouse left it" : "and is clicked all the same");
    }

    // the keyboard goes to where they're going to be
    deal(60);
    with_widgets = true;
    t_page keys(cards_page);
    keys.click("Press");
    keys.press(keys::tab);
    std::rotate(cards.begin(), cards.begin() + 30, cards.end());
    keys.use([] { input::add_key(keys::tab, true); });
    keys.frames(1);
    keys.use([] { input::add_key(keys::tab, false); });
    keys.settle();
    const t_shown first = shown.at("card 1");
    check(first.rect.min.y > 0.f && first.rect.max.y < 540.f && keys.rests(), "it scrolls there, not to where they were");
}

static void at_once() {
    deal(9);
    {
        const style::scoped less(accessibility::reduced_motion, accessibility::on);
        t_page app(cards_page);
        std::reverse(cards.begin(), cards.end());
        app.step();
        check(app.rests(), "with less motion they're there at once");
    }
    t_page app(cards_page);
    app.use([] {
        style::themes::t_theme mine = style::themes::dark;
        mine.glide.speed = 0.f;
        style::themes::set(mine);
    });
    app.wait(2.0);
    std::reverse(cards.begin(), cards.end());
    app.step();
    check(app.rests(), "and with a speed of 0");

    t_page larger_one(cards_page);
    std::reverse(cards.begin(), cards.end());
    larger_one.step(4);
    const bool moved = !larger_one.rests();
    larger_one.use([] { style::set_scale(1.5f); });
    larger_one.step();
    check(moved && larger_one.rests(), "with everything in another size they're where they belong");

    // one after the other they'd never get anywhere
    t_page shaken(cards_page);
    std::reverse(cards.begin(), cards.end());
    shaken.step();
    shaken.use([] { ui::transition({}, 1.f); }); // no shader, so nothing
    shaken.step();
    check(!shaken.rests(), "a transition without a shader doesn't change that");
}

static void tried_out() { // frames that nobody sees
    const auto ways = [](bool tries) {
        deal(9);
        t_page app(cards_page);
        app.step();
        std::vector<t_places> out;
        for (int i = 0; i < 20; i++) {
            if (i == 2 || i == 7)
                std::rotate(cards.begin(), cards.begin() + 4, cards.end());
            if (tries)
                app.use([] { core::try_out(cards_page); });
            out.push_back(app.step());
        }
        return out;
    };
    const std::vector<t_places> plain = ways(false), tried = ways(true);
    bool same_ways = true;
    for (size_t i = 0; i < plain.size(); i++)
        same_ways &= all_at(plain[i], tried[i]);
    check(same_ways && length(plain[3].at("card 1").glides) > 0.f, "a frame that's only tried doesn't move them");
}

// from one surface to another

static std::vector<int> sides[2];
static void two_sides() {
    if (!core::trial)
        shown.clear();
    window::begin("sides", t_vec2(0.f, 0.f), ui::size);
    for (int side = 0; side < 2; side++) {
        core::set_cursor(t_vec2(20.f + (float)side * 380.f, 20.f));
        scroll_area::begin(side ? "right" : "left", t_vec2(360.f, 500.f));
        for (const int number : sides[side])
            layout::glides(number, [number] {
                const t_vec2 at = core::cursor(), size(core::room().x, 40.f);
                shown[std::to_string(number)] = { t_rect(at, at + size), core::surface()->glide, core::frame() };
                widgets::text(std::to_string(number).c_str());
                core::set_cursor(at - core::surface()->pos + t_vec2(0.f, (float)core::surface()->scroll));
                core::layout(size);
            }, { .anywhere = true });
        scroll_area::end();
    }
    window::end();
}

static void between_two() {
    sides[0] = { 1, 2, 3, 4 };
    sides[1] = { 5, 6 };
    t_page app(two_sides);
    const t_places before = app.step();
    sides[0].erase(sides[0].begin());
    sides[1].push_back(1);
    const t_places first = app.step();
    const t_shown &one = first.at("1"), &was = before.at("1");
    check(one.rect.max.x <= 402.f && one.rect.min.y == was.rect.min.y && place(one).x > 390.f && same(first.at("2").rect.min, before.at("2").rect.min), "one that goes to another area comes from that side");
    check(app.step(8).at("1").rect.min.x > one.rect.min.x + 50.f, "and goes there");
    app.settle();
    check(app.rests(), "all the way");
}

static void with_the_same_name() {
#ifdef CELOSUI_DEBUG
    deal(3);
    cards[2].name = "card 1";
    t_page app(cards_page);
    int repeated = 0;
    app.use([&] { repeated = core::repeated_ids(); });
    check(repeated > 0, "two with the same name are told about");
#endif
}

// anything at any time, compared with what it's like without motion

static void all_the_time() {
    t_dice dice{ std::mt19937(1234) };
    for (const auto how : { in_a_grid, in_a_flow, in_rows, under_each_other }) {
        deal(30);
        laid_out = how;
        int next = 100;
        t_page app(cards_page);
        t_places last = app.step();
        float most = 0.f;
        bool scrolled = false;
        double scroll = 0.0;
        for (int i = 0; i < 400; i++) {
            const int what = dice.below(40);
            if (what == 0)
                dice.shuffle(cards);
            else if (what == 1)
                for (int n = 0; n < 5; n++) {
                    const float height = 20.f + (float)dice.below(80);
                    cards.insert(cards.begin() + dice.below((int)cards.size() + 1), { "card " + std::to_string(next++), height });
                }
            else if (what == 2 && cards.size() > 12) {
                const int from = dice.below(6), to = 6 + dice.below(6);
                cards.erase(cards.begin() + from, cards.begin() + to);
            }
            else if (what == 3)
                std::sort(cards.begin(), cards.end(), [](const t_card& a, const t_card& b) { return a.name < b.name; });
            else if (what == 4)
                app.use([&] {
                    core::t_surface* const s = core::find(area);
                    s->scroll_target = dice.below(1000) / 1000.0 * s->scroll_max;
                    ui::redraw();
                });
            const t_places now = app.step();
            double at = 0.0;
            app.use([&] { at = core::find(area)->scroll; });
            scrolled = at != scroll;
            scroll = at;
            if (!scrolled) // by the user, or because it got shorter
                for (const auto& [name, one] : now)
                    if (const auto was = last.find(name); was != last.end() && one.drawn && was->second.drawn && one.rect.max.y > 20.f && one.rect.min.y < 520.f && was->second.rect.max.y > 20.f && was->second.rect.min.y < 520.f)
                        most = larger(most, length(one.rect.min - was->second.rect.min));
            last = now;
        }
        app.settle();
        check(app.rests() && most > 20.f && most < 100.f, ("whatever changes nothing jumps, " + std::to_string((int)most) + " pixels at most").c_str());
    }
}

int main(int argc, char** argv) {
    from_the_right = argc > 1 && std::string_view(argv[1]) == "--from-the-right";
    if (!testing::start({ 800.f, 600.f }))
        return 1;
    accessibility::reduced_motion = accessibility::off;
    to_another_place();
    laid_out_in_another_way();
    when_it_changes_again();
    new_ones_fade_in();
    scrolled_to_the_end();
    only_among_the_others();
    what_they_remember();
    at_once();
    tried_out();
    between_two();
    with_the_same_name();
    all_the_time();
    return testing::finish();
}
