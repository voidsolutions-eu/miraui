#include <ui/testing/testing.h>
#include <ui/widgets/plot_values.h>
#include <cmath>
#include <ctime>
#include <random>
#include <set>
#include <shaders/plain.h>

// values over time: widgets::plot(), and what it knows of millions of them (plot_values.h)

using namespace mira;
using accessibility::e_role;
using testing::check;
using widgets::t_numbers;
using widgets::t_plot_values;
using widgets::t_reach;

static bool from_the_right = false;

struct t_page : testing::t_app {
    explicit t_page(void (*page)()) : t_app(page) {
        use([] { ui::right_to_left = from_the_right; });
        settle();
    }
    t_rect at(const char* name) {
        const accessibility::t_node* const node = find(name);
        return node ? node->rect : t_rect();
    }
    void mouse(t_vec2 at) {
        use([at] { input::add_mouse_pos(at); });
        frames(2);
    }
    void mouse(const char* name, float part) { // so far from its left edge, which is there from the right too: time goes that way everywhere
        const t_rect rect = at(name);
        mouse(t_vec2(rect.min.x + rect.width() * part, rect.center().y));
    }
    void button(bool down) {
        use([down] { input::add_mouse_button(input::left, down); });
        frames(1);
    }
    void wheel_here(float notches) {
        use([notches] { input::add_wheel(notches); });
        settle();
    }
};

static bool is(double a, double b, double off = 0.01) { return fabs(a - b) <= off; }

// how far they go

static t_reach plainly(const std::vector<float>& values, int level, int i) {
    t_reach out;
    const int64_t size = (int64_t)1 << level;
    double sum = 0.0, squares = 0.0, of = 0.0;
    for (int64_t k = i * size; k < smaller((i + 1) * size, (int64_t)values.size()); k++)
        if (const float value = values[(size_t)k]; std::isfinite(value))
            out.low = smaller(out.low, value), out.high = larger(out.high, value), sum += value, squares += (double)value * value, of++;
    if (of > 0.0)
        out.mean = (float)(sum / of), out.spread = (float)(squares / of - sum / of * (sum / of));
    return out;
}
static bool same(const t_reach& a, const t_reach& b) { return a.low == b.low && a.high == b.high; }
static bool typical(const t_reach& a, const t_reach& b, float off) { return fabsf(a.mean - b.mean) <= off && fabsf(sqrtf(a.spread) - sqrtf(b.spread)) <= off; }

static void knows_how_far_they_go() {
    std::mt19937 random(7);
    const auto one = [&random] { // some of them are none
        const unsigned int which = random() % 50;
        return which == 0 ? NAN : which == 1 ? INFINITY : which == 2 ? -INFINITY : (float)(random() % 20001) * 0.01f - 100.f;
    };
    std::vector<float> values;
    std::vector<double> doubles; // the same ones, read one by one
    t_plot_values known, known_doubles;
    uint64_t version = 1;
    int wrong = 0, off = 0, asked = 0;
    for (int round = 0; round < 300; round++) {
        switch (random() % 8) {
        case 0: values.resize(random() % (values.size() + 1)); break; // the last ones are gone
        case 1: case 2: // older ones changed, and the app says so
            for (int i = 0; i < 5 && !values.empty(); i++)
                values[random() % values.size()] = one();
            version++;
            break;
        case 3: values.push_back(one()); break;
        default:
            for (int i = (int)(random() % 3000); i > 0; i--)
                values.push_back(one());
        }
        if (random() % 30 == 0)
            values.clear();
        doubles.assign(values.begin(), values.end());
        known.follow(values, version, false);
        known_doubles.follow(doubles, version, false);
        for (int i = 0; i < 40; i++, asked++) {
            const int level = (int)(random() % 20), which = (int)(random() % ((values.size() >> level) + 2));
            const t_reach all = plainly(values, level, which);
            wrong += !same(known.of(level, which), all) + !same(known_doubles.of(level, which), all);
            off += !typical(known.of(level, which), all, 0.02f);
        }
    }
    check(wrong == 0, ("it knows how far values go that come, go and change (" + std::to_string(wrong) + " of " + std::to_string(asked) + " wrong)").c_str());

    check(off == 0, ("and where most of them are (" + std::to_string(off) + " wrong)").c_str());

    // without a version
    values.assign(200000, 1.f);
    t_plot_values plain;
    plain.follow(values, 0, true);
    values.back() = 7.f, values[3] = -7.f;
    plain.follow(values, 0, false);
    check(same(plain.of(20, 0), { -7.f, 7.f }), "the first and the last ones are looked at in every frame");
    values[100000] = 50.f;
    int frames = 0;
    for (; frames < 1000 && plain.of(20, 0).high != 50.f; frames++)
        plain.follow(values, 0, false);
    check(frames <= 200000 / 64 / 256 + 1, ("and those between them in turn, so a change is noticed after " + std::to_string(frames) + " frames").c_str());
    values[100001] = 60.f;
    plain.follow(values, 0, true);
    check(plain.of(20, 0).high == 60.f, "when the plot wasn't there in the last frame that's right away");
    plain.follow(t_numbers(), 0, false);
    check(plain.count() == 0 && plain.of(0, 0).empty() && plain.of(20, 0).empty() && std::isnan(plain.at(0)), "there can be none");
}

static void reads_any_numbers() {
    struct t_sample { double at; short load; unsigned char level; };
    const std::vector<t_sample> samples = { { 0.5, -3, 200 }, { 1.5, 400, 7 }, { 2.5, 12, 255 } };
    const double doubles[] = { 1.0, 1e300, -2.0 }; // one is too large for a float
    const int64_t whole_ones[] = { 5, -6 };
    t_plot_values values;
    const auto goes = [&values](const t_numbers& of, float low, float high) {
        values.follow(of, 0, true);
        return same(values.of(10, 0), { low, high });
    };
    check(goes({ samples, &t_sample::load }, -3.f, 400.f) && values.at(1) == 400.f && goes({ samples, &t_sample::level }, 7.f, 255.f) && goes({ samples, &t_sample::at }, 0.5f, 2.5f),
        "the values can be a member of something");
    check(goes(doubles, -2.f, 1.f) && std::isnan(values.at(1)) && goes(whole_ones, -6.f, 5.f) && goes(std::span(doubles).first(1), 1.f, 1.f), "or any other numbers");
    values.follow({ std::vector<t_sample>(), &t_sample::load }, 0, true);
    check(values.of(10, 0).empty(), "or none of those");
}

// what's told of it, which is also what's written

static std::vector<float> cpu, disk;
static int points_at;
static widgets::t_plot_options given;

static void one() {
    window::begin();
    points_at = widgets::plot("Load", cpu, given);
    window::end();
}

static void says_what_it_shows() {
    cpu = { 3.f, 8.f, 2.f, 9.f, 4.f }, given = { .unit = " %" };
    t_page app(one);
    check(app.find({ "Load", e_role::plot }) && app.value("Load") == "4 %, from 2 % to 9 %", ("the last one, and how far they go: " + app.value("Load")).c_str());
    cpu.push_back(6.25f);
    app.settle();
    check(app.value("Load") == "6.2 %, from 2.0 % to 9.0 %" || app.value("Load") == "6.3 %, from 2.0 % to 9.0 %", ("another one came: " + app.value("Load")).c_str());
    app.mouse("Load", 0.999f);
    check(points_at == 5, ("the mouse is at the last one: " + std::to_string(points_at)).c_str());
    app.use([] { given.step = 1.0, given.time = true; });
    const t_rect rect = app.at("Load");
    app.mouse(t_vec2(rect.max.x - 1.f, rect.center().y));
    check(app.value("Load").starts_with("0:05: 6.") && !app.value("Load").ends_with("9.0 %"), ("where the mouse is and what it's at there: " + app.value("Load")).c_str());
    app.mouse({ 1.f, 1.f });
    check(points_at == -1 && app.value("Load").ends_with(" to 9.0 %"), "it's somewhere else");

    cpu.clear();
    app.settle();
    check(app.value("Load").empty(), "there are none yet");
    cpu = { NAN, NAN };
    app.settle();
    check(app.value("Load").empty(), "or none that is one");
    cpu = { 5.f };
    app.settle();
    check(app.value("Load") == "5 %", ("or a single one: " + app.value("Load")).c_str());
    cpu = { 1.f, 2.f, NAN };
    app.settle();
    check(app.value("Load") == "from 1 % to 2 %", ("there's none at the end: " + app.value("Load")).c_str());

    cpu = { 1500.f, 1750.f };
    app.use([] { given = { .text = [](double value) { return std::to_string((int)value / 1000) + "." + std::to_string((int)value / 100 % 10) + " s"; } }; });
    app.settle();
    check(app.value("Load") == "1.7 s, from 1.5 s to 1.7 s", ("the app can write them: " + app.value("Load")).c_str());
}

static void several() {
    window::begin();
    points_at = widgets::plot("Computer", { { "cpu", cpu }, { "disk", disk } }, given);
    window::end();
}

struct t_measured { double at; float load; int users; };
static std::vector<t_measured> measured;

static void members() { // all the ways to say what's in it
    window::begin();
    widgets::plot("One", { measured, &t_measured::load });
    widgets::plot("Two", { { "load", { measured, &t_measured::load } }, { "users", { measured, &t_measured::users }, style::tones::text } }, { .height = 100.f });
    widgets::plot("Three", { { "load", { measured, &t_measured::load } } });
    const int few[] = { 1, 2, 3 };
    widgets::plot("Four", few);
    widgets::plot("Five", std::vector<double>{ 5.0, 6.0 });
    window::end();
}

static void any_way() {
    measured = { { 0.0, 1.5f, 3 }, { 1.0, 2.5f, 4 } };
    t_page app(members);
    check(app.value("One") == "2.50, from 1.50 to 2.50" && app.value("Two") == "load 2.5, users 4.0" && app.value("Three") == "load 2.50, from 1.50 to 2.50" && app.value("Four") == "3, from 1 to 3" && app.value("Five") == "6, from 5 to 6",
        ("members of what the app has, or any numbers: " + app.value("One") + "; " + app.value("Two") + "; " + app.value("Three") + "; " + app.value("Four") + "; " + app.value("Five")).c_str());
}

static void several_lines() {
    cpu = { 10.f, 20.f, 30.f, 40.f }, disk = { 5.f, 6.f, 7.f }, given = { .min = 0.f, .max = 100.f, .unit = " %" };
    t_page app(several);
    check(app.value("Computer") == "cpu 40 %, disk 7 %", ("several lines: " + app.value("Computer")).c_str());
    app.mouse("Computer", 0.999f);
    check(points_at == 3 && app.value("Computer") == "cpu 40 %", ("one of them isn't as long: " + app.value("Computer")).c_str());
    std::vector<float> with_gap = { 5.f, NAN, 7.f };
    disk = with_gap;
    app.mouse(t_vec2(1.f, 1.f));
    check(app.value("Computer") == "cpu 40 %, disk 7 %", "one has a gap");
}

static void writes_times() {
    cpu = std::vector<float>(3601, 1.f), given = { .step = 1.0, .time = true };
    t_page app(one);
    const t_rect rect = app.at("Load");
    app.mouse(t_vec2(rect.max.x - 0.001f, rect.center().y));
    check(app.value("Load") == "1:00:00: 1", ("an hour: " + app.value("Load")).c_str());
    app.use([] { given.step = 0.001; });
    app.settle();
    app.mouse(t_vec2(rect.max.x - 0.001f, rect.center().y));
    check(app.value("Load") == "0:03.600: 1", ("or a few seconds: " + app.value("Load")).c_str());
    std::tm day = {};
    day.tm_year = 126, day.tm_mon = 11, day.tm_mday = 24, day.tm_hour = 14, day.tm_min = 5;
    day.tm_isdst = -1;
    const double since = (double)std::mktime(&day);
    app.use([since] { given = { .from = since - 3600.0, .step = 1.0, .time = true }; });
    app.settle();
    app.mouse(t_vec2(rect.max.x - 0.001f, rect.center().y));
    check(app.value("Load") == "14:05:00: 1", ("or a time of the day: " + app.value("Load")).c_str());
    app.use([] { given = { .step = 2.0, .place = [](double at) { return "#" + std::to_string((int)at); } }; });
    app.settle();
    app.mouse(t_vec2(rect.max.x - 0.001f, rect.center().y));
    check(app.value("Load") == "#7200: 1", ("or whatever the app says: " + app.value("Load")).c_str());
}

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__) // the time zone is set in another way there
static void writes_times_of_the_day() {
    const char* const zone = getenv("TZ");
    const std::string before = zone ? zone : "";
    std::vector<std::vector<unsigned char>> looks;
    for (const char* const where : { "UTC", "XYZ-5:30" }) { // it's half past three in the afternoon in both, so it has to look the same
        setenv("TZ", where, 1), tzset();
        cpu = std::vector<float>(5000, 1.f), given = { .from = 1798212600.0 - (looks.empty() ? 0.0 : 5.5 * 3600.0), .step = 10.0, .time = true };
        t_page app(one);
        looks.push_back(app.picture());
        cpu.resize(4000);
        app.settle();
        check(app.picture() != looks.back(), "another time of the day looks different");
    }
    check(looks[0] == looks[1], "the times under it are even ones on the clock that hangs there");
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1), tzset(); // in the night of 2027-03-28 two o'clock is three o'clock, in that of 2027-10-31 three o'clock is two o'clock
    for (const double night : { 1806184800.0, 1824933600.0 }) { // from eleven and from midnight on
        static std::set<std::string> under;
        under.clear();
        cpu = std::vector<float>(300, 1.f), given = { .from = night, .step = 240.0, .time = true, .place = [](double at) {
            const std::time_t then = (std::time_t)at;
            char text[32];
            std::strftime(text, sizeof(text), "%H:%M", std::localtime(&then));
            return *under.insert(text).first;
        } };
        t_page app(one);
        std::string all;
        for (const std::string& one : under)
            all += one + " ";
        check(all == (night < 1.81e9 ? "00:00 03:00 04:00 06:00 08:00 10:00 12:00 14:00 16:00 18:00 19:56 23:00 " : "00:00 02:00 04:00 06:00 08:00 10:00 12:00 14:00 16:00 18:00 18:56 "), ("also in the night when the clocks change: " + all).c_str());
    }
    zone ? setenv("TZ", before.c_str(), 1) : unsetenv("TZ");
    tzset();
}
#endif

// going closer. these are so low that there are no numbers next to them: they're as wide as all of it

static widgets::t_plot_view view;
static std::vector<float> many;
static int first_at, second_at;

static void two_views() {
    window::begin();
    first_at = widgets::plot("##first", many, { .step = 1.0, .view = &view, .height = 40.f });
    second_at = widgets::plot("##second", many, { .step = 1.0, .view = &view, .height = 40.f });
    for (int i = 0; i < 40; i++)
        widgets::button(("Button " + std::to_string(i)).c_str());
    window::end();
}

static t_vec2 place(t_page& app, int which, float part) { // in the first or the second one
    t_rect rect;
    app.use([&] {
        int left = which;
        const accessibility::t_tree& tree = accessibility::tree();
        for (int i = 0; i < tree.count; i++)
            if (tree.nodes[i].role == e_role::plot && left-- == 0)
                rect = tree.nodes[i].rect;
    });
    return t_vec2(rect.min.x + rect.width() * part, rect.center().y);
}

static void goes_closer() {
    many.resize(1001);
    for (size_t i = 0; i < many.size(); i++)
        many[i] = (float)i;
    view = {};
    t_page app(two_views);
    app.mouse(place(app, 0, 0.25f));
    check(first_at == 250 && second_at == -1 && is(view.at, 250.0), ("the mouse is at " + std::to_string(first_at)).c_str());
    app.wheel_here(1.f);
    check(is(view.from, 50.0, 0.3) && is(view.to, 850.0, 0.3) && first_at == 250, ("the wheel goes closer to where the mouse is (" + std::to_string(view.from) + " to " + std::to_string(view.to) + ", at " + std::to_string(first_at) + ")").c_str());
    check(!app.find("Button 39") || app.find("Button 0")->rect.min.y < 600.f, "and the page stays where it is");
    const float button = app.at("Button 0").min.y;
    app.wheel_here(3.f);
    check(is(view.to - view.from, 1000.0 * std::pow(0.8, 4.0), 0.5) && first_at == 250, ("closer (" + std::to_string(view.from) + " to " + std::to_string(view.to) + ")").c_str());
    app.wheel_here(-30.f);
    check(view.from == 0.0 && view.to == 0.0 && first_at == 250 && app.at("Button 0").min.y == button, "back again until all of it shows");
    app.wheel_here(100.f);
    check(is(view.to - view.from, 4.0, 0.001) && first_at == 250, ("but not closer than a few of them (" + std::to_string(view.to - view.from) + ")").c_str());

    view.from = 200.0, view.to = 300.0;
    app.settle();
    app.mouse(place(app, 1, 0.5f));
    check(second_at == 250 && first_at == -1 && is(view.at, 250.0), "the app can say what shows, and both show that");
    app.button(true);
    app.mouse(place(app, 1, 0.75f));
    check(is(view.from, 175.0, 0.3) && is(view.to, 275.0, 0.3) && second_at == 250, ("what the mouse holds goes along (" + std::to_string(view.from) + " to " + std::to_string(view.to) + ")").c_str());
    app.mouse(place(app, 1, 40.f));
    check(is(view.from, 0.0, 0.001) && is(view.to, 100.0, 0.3), ("up to the first one (" + std::to_string(view.from) + " to " + std::to_string(view.to) + ")").c_str());
    app.button(false);
    app.wait(1.0);
    app.mouse({ 1.f, 1.f });
    check(std::isnan(view.at) && first_at == -1 && second_at == -1, "the mouse is somewhere else");
    app.click(place(app, 0, 0.3f), input::left, 2);
    check(view.from == 0.0 && view.to == 0.0, "a double click shows all of it again");
    app.mouse(place(app, 0, 0.5f));
    app.use([] { input::add_wheel(0.f, 1.f); });
    app.settle();
    check(view.from == 0.0 && view.to == 0.0, "to the side there's nothing more");
    view.from = 200.0, view.to = 300.0;
    app.settle();
    app.use([] { input::add_wheel(0.f, 1.f); });
    app.settle();
    check(is(view.from, 190.0, 0.3) && is(view.to, 290.0, 0.3), ("the wheel goes to the side as well (" + std::to_string(view.from) + " to " + std::to_string(view.to) + ")").c_str());

    // it grows
    view.from = 900.0, view.to = 1000.0;
    app.settle();
    many.push_back(1001.f);
    app.settle();
    check(is(view.from, 901.0) && is(view.to, 1001.0), "at the end it goes along with new ones");
    view.from = 100.0, view.to = 200.0;
    app.settle();
    many.push_back(1002.f);
    app.settle();
    check(view.from == 100.0 && view.to == 200.0, "elsewhere it stays");
}

static void goes_by_keys() {
    many.resize(1001);
    for (size_t i = 0; i < many.size(); i++)
        many[i] = (float)i;
    view = {};
    t_page app(two_views);
    app.click(place(app, 0, 0.5f));
    check(first_at == 500, "after a click the mouse still points");
    app.press(keys::left);
    check(first_at == 1000 && is(view.at, 1000.0), ("the keys begin at the end (" + std::to_string(first_at) + ")").c_str());
    app.use([] { check(accessibility::announced == "1000: 1000", ("which is read out loud: " + accessibility::announced).c_str()); });
    app.press(keys::left);
    check(first_at < 1000 && first_at >= 998, ("they go from one pixel to the next (" + std::to_string(first_at) + ")").c_str());
    app.press(keys::home);
    check(first_at == 0, "or to the first one");
    app.press(keys::up);
    app.press(keys::up);
    check(is(view.from, 0.0) && is(view.to, 250.0), ("closer to it (" + std::to_string(view.from) + " to " + std::to_string(view.to) + ")").c_str());
    app.press(keys::right, { keys::shift });
    check(first_at == 10, ("ten of them at once (" + std::to_string(first_at) + ")").c_str());
    app.press(keys::end);
    check(first_at == 1000 && is(view.to, 1000.0) && is(view.from, 750.0), ("it goes along (" + std::to_string(view.from) + " to " + std::to_string(view.to) + ")").c_str());
    app.press(keys::down, { keys::shift });
    check(view.from == 0.0 && view.to == 0.0, "and away from it");
    app.mouse(place(app, 1, 0.25f));
    check(second_at == 250 && first_at == -1 && is(view.at, 250.0), ("the mouse points again when it moves, also in the other one (" + std::to_string(first_at) + ", " + std::to_string(second_at) + ")").c_str());
    app.press(keys::tab);
    app.press(keys::tab);
    app.press(keys::right);
    check(app.disabled("Button 0") == false && first_at == -1, "elsewhere the keys do nothing here");
}

// what it looks like

static std::vector<float> drawn;
static widgets::t_plot_options looks;
static t_rect drawn_at;

static void a_line() {
    window::begin();
    const t_vec2 pos = core::cursor();
    const widgets::t_plot_line line = { "", drawn, t_color(0.f, 1.f, 0.f) };
    widgets::plot("##line", std::span(&line, 1), looks);
    drawn_at = t_rect(pos, pos + t_vec2(whole(core::room().x), looks.height));
    window::end();
}

struct t_pixels {
    std::vector<unsigned char> all;
    int width = 0;
    explicit t_pixels(t_page& app) : all(app.picture()) {
        app.use([this] { width = (int)ui::size.x; });
        if (from_the_right) { // drawn_at is where it would be from the left
            const t_rect was = drawn_at;
            drawn_at.min.x = (float)width - was.max.x, drawn_at.max.x = (float)width - was.min.x;
        }
    }
    int green(int x, int y) const { // more than the other ones, 255 is the line
        const unsigned char* const at = &all[((size_t)y * (size_t)width + (size_t)x) * 4];
        return at[1] - larger(at[0], at[2]);
    }
    float middle(float part, float* amount = nullptr) const { // of what's green in the column there, in pixels from its top. only the line, not what's under it
        const int x = (int)(drawn_at.min.x + drawn_at.width() * part);
        float sum = 0.f, weight = 0.f;
        for (int y = (int)drawn_at.min.y - 3; y < (int)drawn_at.max.y + 3; y++)
            if (const float here = (float)larger(green(x, y) - 130, 0); here > 0.f)
                sum += here * ((float)y + 0.5f), weight += here;
        if (amount)
            *amount = weight / 125.f;
        return weight > 0.f ? sum / weight - drawn_at.min.y : NAN;
    }
};

static void draws_the_line() {
    drawn = { 0.f, 1.f, 0.f }, looks = { .min = 0.f, .max = 1.f, .height = 42.f };
    t_page app(a_line);
    std::string places;
    bool right = true;
    {
        const t_pixels pixels(app);
        for (const auto& [part, up] : { std::pair(0.1f, 0.2f), std::pair(0.25f, 0.5f), std::pair(0.4f, 0.8f), std::pair(0.6f, 0.8f), std::pair(0.75f, 0.5f), std::pair(0.9f, 0.2f) }) {
            const float at = pixels.middle(part), goal = 41.25f - up * 40.5f; // half a line from its edges
            right &= fabsf(at - goal) < 0.8f;
            places += " " + std::to_string(at) + "/" + std::to_string(goal);
        }
    }
    check(right, ("the line goes where the values are:" + places).c_str());
    drawn = { 0.5f, 0.5f, NAN, 0.5f, 0.5f };
    app.settle();
    {
        const t_pixels pixels(app);
        check(!std::isnan(pixels.middle(0.1f)) && std::isnan(pixels.middle(0.35f)) && std::isnan(pixels.middle(0.65f)) && !std::isnan(pixels.middle(0.9f)), "nothing is drawn where there's no value");
    }
    drawn.clear();
    for (int i = 0; i < 100000; i++)
        drawn.push_back(i % 2 == 0 ? 0.25f : 0.75f);
    app.settle();
    {
        const t_pixels pixels(app);
        float thick = 0.f, least = FLT_MAX;
        for (float part = 0.01f; part < 0.99f; part += 0.0101f)
            pixels.middle(part, &thick), least = smaller(least, thick);
        check(least > 20.f && is(pixels.middle(0.5f), 21.0, 0.6), ("where they go up and down all the time it's all of what's between (" + std::to_string(least) + " pixels)").c_str());
    }
    for (int i = 0; i < 100000; i++)
        drawn[i] = i / 150 % 2 == 0 ? 0.25f : 0.75f; // a pixel begins at one of them and the next one at the other, now and then
    looks.version = 1;
    app.settle();
    {
        const t_pixels pixels(app);
        int gaps = 0;
        for (int x = 2; x < (int)drawn_at.width() - 2; x++) {
            float thick = 0.f;
            pixels.middle(((float)x + 0.5f) / drawn_at.width(), &thick);
            gaps += thick < 15.f;
        }
        check(gaps == 0, ("without a gap in it (" + std::to_string(gaps) + " columns)").c_str());
    }
    drawn[50000] = 1.f, looks.version = 2; // one of a hundred thousand, it's a pixel's
    app.settle();
    {
        const t_pixels pixels(app);
        int seen = 0;
        for (int x = (int)drawn_at.min.x; x < (int)drawn_at.max.x; x++)
            seen += pixels.green(x, (int)drawn_at.min.y + 4) > 60;
        check(seen >= 1 && seen <= 4, ("a single one that's higher shows (" + std::to_string(seen) + " columns)").c_str());
    }
}

static const unsigned char* pixel(const t_pixels& pixels, float part, float y) { return &pixels.all[((size_t)(drawn_at.min.y + y) * (size_t)pixels.width + (size_t)(drawn_at.min.x + drawn_at.width() * part)) * 4]; }

static void filled_under_it() {
    drawn = std::vector<float>(50, 0.9f), looks = { .min = 0.f, .max = 1.f, .height = 42.f };
    t_page app(a_line);
    {
        const t_pixels pixels(app);
        const int x = (int)drawn_at.center().x, top = (int)drawn_at.min.y;
        check(pixels.green(x, top + 9) > pixels.green(x, top + 20) + 15 && pixels.green(x, top + 20) > pixels.green(x, top + 36) + 15 && pixels.green(x, top + 1) <= pixels.green(x, top + 38), "it fades out under the line");
    }
    app.use([] { style::themes::active.plot.fill = 0.f; });
    app.settle();
    {
        const t_pixels pixels(app);
        check(pixels.green((int)drawn_at.center().x, (int)drawn_at.min.y + 9) <= 2, "or there's nothing under it");
    }
    app.use([] { style::fills::plot = shaders::plain{ .tint = t_color(0.f, 0.f, 1.f) }; });
    app.settle();
    {
        const t_pixels pixels(app);
        const unsigned char* const under = pixel(pixels, 0.5f, 20.f), * const over = pixel(pixels, 0.5f, 1.f);
        check(under[2] > 200 && under[0] < 60 && over[2] < 120 && !std::isnan(pixels.middle(0.5f)), ("or a shader (" + std::to_string(under[0]) + "," + std::to_string(under[1]) + "," + std::to_string(under[2]) + ")").c_str());
    }
}

// whatever an app gives it

static std::vector<std::vector<float>> any_values;
static std::vector<widgets::t_plot_line> any_lines;
static widgets::t_plot_options any_options;
static widgets::t_plot_view any_view;
static float any_width;

static void any_plot() {
    window::begin();
    layout::row({ layout::fixed(any_width), layout::grow() }, [] { widgets::plot("Any", any_lines, any_options); }, [] { widgets::button("Next to it"); });
    window::end();
}

static void takes_anything() {
    std::mt19937 random(11);
    const auto one_of = [&random](std::initializer_list<double> all) { return all.begin()[random() % all.size()]; };
    any_lines.clear(), any_options = {}, any_view = {}, any_width = 300.f;
    t_page app(any_plot);
    int wrong = 0, drawn_ones = 0;
    std::string first_wrong;
    for (int round = 0; round < 1500; round++) {
        if (round % 5 == 0) {
            any_values.assign(random() % 8, {});
            any_lines.clear();
            for (std::vector<float>& values : any_values) {
                const double size = one_of({ 1.0, 1e-30, 1e30, 3e38, 0.001, 100.0 }), off = one_of({ 0.0, 0.0, 1e6, -5.0, -1e30 });
                for (int i = (int)one_of({ 0, 1, 2, 3, 60, 1000, 20000 }); i > 0; i--)
                    values.push_back(random() % 40 == 0 ? (float)one_of({ NAN, INFINITY, -INFINITY }) : (float)(((int)(random() % 2001) - 1000) * 0.001 * size + off));
                any_lines.push_back({ random() % 3 ? "a line" : nullptr, values });
            }
        }
        any_options = { .min = (float)one_of({ 0, 0, 0, -5, 1e20 }), .max = (float)one_of({ 0, 0, 10, 1e-20 }), .newest = (int)one_of({ 0, 0, 1, 2, 50, 1e9 }), .from = one_of({ 0.0, -1e9, 1.7e9, 1e300 }),
            .step = one_of({ 0.0, 1.0, 1e-9, 1e9, -1.0, 86400.0 }), .time = random() % 2 == 0, .view = random() % 2 ? &any_view : nullptr, .height = (float)one_of({ 0, 1, 13, 60, 400, -1, -1e9 }) };
        if (random() % 4 == 0)
            any_view.from = one_of({ 0.0, 10.0, -1e9, 1e300, NAN, 5.0, INFINITY }), any_view.to = one_of({ 0.0, 20.0, 1e9, NAN, 5.0000001, INFINITY });
        any_width = (float)one_of({ 1, 2, 20, 300, 700 });
        app.use([&] {
            input::add_mouse_pos(t_vec2((float)(random() % 800), (float)(random() % 300)));
            if (random() % 3 == 0)
                input::add_wheel((float)one_of({ 1, -1, 100, -100 }), (float)one_of({ 0, 0, 1, -1 }));
            if (random() % 5 == 0)
                input::add_mouse_button(input::left, random() % 2 == 0);
            const int key = (int)one_of({ keys::left, keys::right, keys::up, keys::down, keys::home, keys::end, keys::tab });
            input::add_key(key, true), input::add_key(key, false);
        });
        app.frames(1);
        app.use([&] {
            for (const t_drawlist* const list : core::draw_data()->lists)
                for (const t_vertex& vertex : list->vertices) {
                    drawn_ones++;
                    if (!(fabsf(vertex.pos.x) < 40000.f && fabsf(vertex.pos.y) < 40000.f) && !wrong++)
                        first_wrong = ", first in round " + std::to_string(round);
                }
        });
    }
    app.use([] { input::add_mouse_button(input::left, false); });
    check(wrong == 0 && drawn_ones > 100000, ("whatever the values are, it's drawn where the window is (" + std::to_string(wrong) + " of " + std::to_string(drawn_ones) + " aren't" + first_wrong + ")").c_str());
}

int main(int argc, char** argv) {
    from_the_right = argc > 1 && !strcmp(argv[1], "--from-the-right");
    if (!testing::start())
        return 1;
    knows_how_far_they_go();
    reads_any_numbers();
    says_what_it_shows();
    any_way();
    several_lines();
    writes_times();
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    writes_times_of_the_day();
#endif
    goes_closer();
    goes_by_keys();
    draws_the_line();
    filled_under_it();
    takes_anything();
    return testing::finish();
}
