#include "../ui.h"
#include "../core/forget.h"
#include "plot_values.h"
#include <algorithm>
#include <ctime>
#include <utility>

// plot(): what shows of each line is looked up first. where values are a pixel or more apart that's each of them, otherwise how far those go
// that a pixel stands for (plot_values.h). how high and low that is says where everything goes, and then it's drawn. places are counted in
// values, in a double: a float doesn't know each of ten million

using namespace mira;
using namespace mira::widgets;

static int digits_for(double step) { return clamp((int)-std::floor(std::log10(step) + 1e-6), 0, 9); } // behind the point

namespace {
    struct t_remembered { // from one frame to the next
        double from = 0.0, to = 1.0;          // the values at the left and the right edge, where it's going to be
        float late_from = 0.f, late_to = 0.f; // how far what shows is from that, on its way
        double moved = -1.0;                  // when they were others last
        double view_from = 0.0, view_to = 0.0; // what the app's view said
        int last = -1;                        // the last value there was
        double grabbed = -1.0;                // what the mouse took hold of
        int pointed = -1;                     // the value the keys are at
        t_vec2 mouse_then;                    // where the mouse was when they went there. it's the mouse that points again when it moves
        double said = NAN;                    // what it told the view's .at
        float gutter = 0.f;                   // for the numbers next to it
        int rows = 0;                         // of text over it
        double shown_from = 0.0, shown_to = 1.0; // the values at the left and the right edge
        int level = 0;                        // 2^level of them are a part
    };

    class t_plot : t_remembered {
    public:
        int build(const char* label, std::span<const t_plot_line> lines, const t_plot_options& options);
        double seen = -1.0; // when it was built last
    private:
        struct t_part { float x, first; t_reach reach; }; // a value, or those that a pixel stands for. x: from the left edge
        bool part(double* from, double* to) const;
        void find_view(const t_rect& area, int count);
        bool use(const t_rect& area);
        static void cut(t_part* one, const t_part& next, float x);
        void find_parts(float width);
        void find_range(const t_rect& area);
        void find_points(int which, const t_rect& area);
        void find_names(const t_rect& all, const core::t_label& name);
        void fill(const t_rect& area, t_rgba color) const;
        void grid(const t_rect& all, const t_rect& area) const;
        void places(const t_rect& all, const t_rect& area) const;
        void names(const t_rect& all, const core::t_label& name, const char* label) const;
        void draw(const t_rect& all, const t_rect& area);
        void describe(const char* label) const;
        void add_value(std::string& to, double value, int digits) const;
        void add_reading(std::string& to, int which) const;
        void add_place(std::string& to, double at, double every) const;
        int reading_digits() const { return whole_ones ? 0 : digits_for(every / 10.0); }
        double between() const { return larger(step(), (1 << level) * step()); } // from one place the user can point at to the next
        double place_of(double value) const { return options->from + value * step(); }
        double value_of(double place) const { return (place - options->from) / step(); }
        double step() const { return options->step > 0.0 ? options->step : 1.0; }
        float x_of(const t_rect& area, double value) const { return area.min.x + (float)(value - shown_from) * apart; }
        float y_of(const t_rect& area, double value) const { return clamp(area.max.y - (float)((value - low) / (high - low)) * area.height(), area.min.y - 1000.f, area.max.y + 1000.f); }
        t_rgba color_of(int which) const;

        // in this frame
        std::span<const t_plot_line> lines;
        const t_plot_options* options = nullptr;
        t_id id = 0;
        float line = 0.f; // of text
        int frame = -1;
        float apart = 1.f;                         // so far it's from one value to the next
        double low = 0.0, high = 1.0, every = 1.0; // at the bottom and at the top, and from one line across to the next
        t_reach reach;                             // of everything that shows
        bool numbered = false;                     // there's room for the numbers and the lines across it
        bool whole_ones = false;                   // all that show are, a count of something
        bool placed = false;                       // and for where the values are under it
        bool keys_went = false;                    // to another value
        int at = -1;                               // the value that's pointed at, also in another plot with the same view
        int last_shown = -1;                       // the one at the right edge
        std::vector<t_plot_values> values;         // of each line
        std::vector<std::vector<t_part>> parts;
    };
}
static std::unordered_map<t_id, t_plot> remembered;

// of the plot that's being built
static std::vector<t_vec2> points; // of a line
static std::vector<int> ends;      // so many of them come before each gap, and before its end
struct t_band { float x, top, bottom, most_top, most_bottom; };
static std::vector<t_band> bands;  // where the line goes up and down so often that it's all of what's between those, and most of it between the other two
static std::vector<int> band_ends;
static std::vector<t_vec2> edge;   // of what's under it
static std::vector<int> edge_ends;
struct t_legend { float x; int row; float called, width; }; // where a line's name and number are, and how wide
static std::vector<t_legend> legend;
static constexpr t_rgba opaque = 0xFF000000;
static constexpr float row_height = 1.6f; // of text over and under it, in heights of its letters
static float look_thickness() { return style::themes::active.plot.thickness * style::scale; }

static float plot_height(const t_plot_options& options) {
    const float line = core::font_size();
    if (options.height < 0.f)
        return larger(whole(core::room().y + options.height * style::scale), line);
    return larger(whole((options.height > 0.f ? options.height : style::themes::active.plot.height) * style::scale), 4.f);
}

// numbers and places that are easy to read

static double even(double least) { // 1, 2, 5, 10, 20 and so on, the first that isn't less
    if (!(least > 0.0) || !std::isfinite(least))
        return 1.0;
    const double ten = std::pow(10.0, std::floor(std::log10(least)));
    for (const double by : { 1.0, 2.0, 5.0 })
        if (ten * by >= least * 0.999999)
            return ten * by;
    return ten * 10.0;
}
static double even_time(double least) { // what a clock has in place of that
    if (least < 1.0)
        return even(least);
    for (const int seconds : { 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 900, 1800, 3600, 7200, 10800, 21600, 43200, 86400 })
        if (seconds >= least)
            return seconds;
    return even(least / 86400.0) * 86400.0;
}

static void add_number(std::string& to, double value, int digits) {
    static constexpr const char* formats[] = { "%.0f", "%.1f", "%.2f", "%.3f", "%.4f", "%.5f", "%.6f", "%.7f", "%.8f", "%.9f" };
    char text[64];
    if (fabs(value) < 0.5 * std::pow(10.0, -digits))
        value = 0.0; // "-0" is none
    format_number(text, sizeof(text), fabs(value) < 1e15 ? formats[digits] : "%g", value);
    to += text;
}

// times of the day are those of the clock that hangs here

static bool on_calendar(double seconds) { return seconds > 1e8 && seconds < 3e10; } // they count from 1970. windows knows none after the year 3000
static std::tm on_clock(double seconds, bool here) { // or in utc
    const std::time_t at = (std::time_t)std::floor(seconds);
    std::tm out = {};
#ifdef _WIN32
    here ? localtime_s(&out, &at) : gmtime_s(&out, &at);
#else
    here ? localtime_r(&at, &out) : gmtime_r(&at, &out);
#endif
    return out;
}
static double ahead_of_utc(double seconds) {
    if (!on_calendar(seconds))
        return 0.0;
    const std::tm here = on_clock(seconds, true), there = on_clock(seconds, false);
    const int days = here.tm_year != there.tm_year ? here.tm_year - there.tm_year : here.tm_yday - there.tm_yday;
    return days * 86400.0 + (here.tm_hour - there.tm_hour) * 3600.0 + (here.tm_min - there.tm_min) * 60.0;
}

static void add_time(std::string& to, double seconds, double every) {
    char text[64];
    const int digits = digits_for(every);
    const double tens = std::pow(10.0, digits);
    if (on_calendar(seconds)) {
        const double all = std::round(seconds * tens) / tens;
        const std::tm time = on_clock(all, true);
        std::strftime(text, sizeof(text), every >= 300.0 * 86400.0 ? "%Y" : every >= 86400.0 ? "%b %d" : every >= 60.0 ? "%H:%M" : "%H:%M:%S", &time);
        to += text;
        if (digits > 0) {
            snprintf(text, sizeof(text), "%.*f", digits, all - std::floor(all));
            to += text + 1; // without the 0 before the point
        }
        return;
    }
    if (!(fabs(seconds) < 1e12))
        return add_number(to, seconds, 0);
    const double all = std::round(fabs(seconds) * tens) / tens, minutes = std::floor(all / 60.0);
    if (seconds < 0.0 && all > 0.0)
        to += '-';
    if (minutes >= 60.0)
        snprintf(text, sizeof(text), "%.0f:%02.0f:", std::floor(minutes / 60.0), std::fmod(minutes, 60.0));
    else
        snprintf(text, sizeof(text), "%.0f:", minutes);
    to += text;
    snprintf(text, sizeof(text), "%0*.*f", digits > 0 ? 3 + digits : 2, digits, all - minutes * 60.0);
    to += text;
}

void t_plot::add_value(std::string& to, double value, int digits) const {
    if (options->text)
        to += options->text(value);
    else
        add_number(to, value, digits), to += options->unit;
}

void t_plot::add_reading(std::string& to, int which) const { // what a line is at where the user points, or how far it goes in that pixel. and at its end when they don't
    const t_plot_values& its = values[which];
    const float last = its.at(smaller(last_shown, its.count() - 1));
    const t_reach there = at >= 0 ? its.of(level, at >> level) : std::isnan(last) ? t_reach() : t_reach{ last, last };
    if (there.empty())
        return;
    if (there.high - there.low > every * 0.01) {
        options->text ? to += options->text(there.low) : (add_number(to, there.low, reading_digits()), to);
        to += " \xE2\x80\x93 ";
    }
    add_value(to, there.high, reading_digits());
}

void t_plot::add_place(std::string& to, double at, double every) const {
    if (options->place)
        to += options->place(at);
    else if (options->time)
        add_time(to, at, every);
    else
        add_number(to, at, digits_for(every));
}

t_rgba t_plot::color_of(int which) const {
    const style::t_look::t_plot& look = style::themes::active.plot;
    const style::t_tone* const all[] = { &look.line, &look.line_2, &look.line_3, &look.line_4, &look.line_5, &look.line_6 };
    return lines[which].color ? *lines[which].color : *all[which % (int)std::size(all)];
}

// where it is

bool t_plot::part(double* its_from, double* its_to) const { // what the app's view says, in values. false when it's all of them, or nothing that can be shown
    const t_plot_view* const view = options->view;
    if (!view || !(view->from < view->to))
        return false;
    const double a = value_of(view->from), b = value_of(view->to);
    if (!(b > a) || !std::isfinite(b - a) || fabs(a) > 1e15 || fabs(b) > 1e15) // those wouldn't know one value from the next
        return false;
    *its_from = a, *its_to = b;
    return true;
}

bool t_plot::use(const t_rect& area) { // what the user does with a view. true when it has to be there at once
    t_plot_view& view = *options->view;
    bool hovered = false, held = false;
    core::button(area, id, &hovered, &held, core::item_moves);
    const double last_one = larger(last, 1), aside = (input::mouse_pos().x - area.min.x) / area.width(), at = shown_from + aside * (shown_to - shown_from);
    const auto show = [&](double new_from, double new_to) { // no closer than four of them, and not past the ends
        const double wide = clamp(new_to - new_from, smaller(4.0, last_one), last_one);
        new_from = clamp(new_from, 0.0, last_one - wide);
        const bool all = wide >= last_one && options->newest <= 0;
        view.from = all ? 0.0 : place_of(new_from), view.to = all ? 0.0 : place_of(new_from + wide);
    };
    double now_from = from, now_to = to;
    part(&now_from, &now_to);
    const double wide = now_to - now_from;
    const auto closer = [&](double by, double about, double aside) { // what's there stays there, also on the way
        const double new_wide = clamp(wide * by, smaller(4.0, last_one), last_one);
        show(about - aside * new_wide, about + (1.0 - aside) * new_wide);
    };
    if (const float notches = core::wheel_on(id, area); notches != 0.f && !input::key_down(keys::shift)) // that's to the side
        closer(std::pow(0.8, notches), at, aside);
    if (const float notches = core::wheel_to_side(area, id); notches != 0.f)
        show(now_from - wide * 0.1 * notches, now_to - wide * 0.1 * notches);
    if (core::activated(id)) {
        grabbed = at;
        if (input::mouse_clicks(input::left) > 1)
            view.from = view.to = 0.0, grabbed = -1.0;
    }
    if (!held)
        grabbed = -1.0;
    if (grabbed >= 0.0) {
        const double by = grabbed - at;
        show(shown_from + by, shown_to + by);
        ui::cursor = ui::cursor_hand;
        return true;
    }
    // the keys: left and right go to other values, up and down closer and farther
    const bool far_one = input::key_down(keys::shift), left = core::focus_key(id, keys::left, false), right = core::focus_key(id, keys::right, false);
    const bool home = core::focus_key(id, keys::home, false), end = core::focus_key(id, keys::end, false);
    const double here = pointed >= 0 ? pointed : (now_from + now_to) * 0.5;
    for (const auto& [key, by] : { std::pair(keys::up, far_one ? 0.25 : 0.5), std::pair(keys::down, far_one ? 4.0 : 2.0) })
        if (core::focus_key(id, key, false))
            closer(by, here, clamp((here - now_from) / wide, 0.0, 1.0));
    if (left || right || home || end) {
        const double by = larger(1 << level, 1) * (far_one ? 10 : 1);
        const double to = home ? 0.0 : end ? last : pointed < 0 ? left ? std::floor(now_to) : std::ceil(now_from) : left ? pointed - by : pointed + by; // the first time it's the one at that end
        pointed = (int)clamp(to, 0.0, (double)last);
        mouse_then = input::mouse_pos(), keys_went = true;
        if (pointed < now_from || pointed > now_to) // it goes along
            show(pointed - wide * 0.5, pointed + wide * 0.5);
        ui::animate();
    }
    return false;
}

void t_plot::find_view(const t_rect& area, int count) {
    t_plot_view* const view = options->view;
    const bool first = last < 0;
    double new_from, new_to;
    const bool by_app = view && (view->from != view_from || view->to != view_to);
    if (!first && count - 1 > last && part(&new_from, &new_to) && new_to >= last - 0.5) { // it shows the newest ones, so it goes along
        const double wide = view->to - view->from;
        view->to = place_of(count - 1), view->from = view->to - wide;
    }
    const double was_from = view ? view->from : 0.0, was_to = view ? view->to : 0.0;
    last = count - 1;
    const bool at_once = view && !core::trial && !first && use(area);
    if (!part(&new_from, &new_to)) {
        new_to = options->newest > 0 ? last : larger(last, 1);
        new_from = options->newest > 0 ? new_to - larger(options->newest - 1, 1) : 0.0;
    }
    const bool asked = by_app || (view && (view->from != was_from || view->to != was_to)); // somebody wants to see something else
    if (view)
        view_from = view->from, view_to = view->to;
    if (!first && (new_from != from || new_to != to)) { // when more come in all the time it's only there
        if (asked || ui::time - moved > 0.1)
            late_from += (float)(from - new_from), late_to += (float)(to - new_to);
        moved = ui::time;
    }
    from = new_from, to = new_to;
    double left = animations::functions::calc_smooth(1.f, 0.f, style::themes::active.plot.speed); // of the way there
    const double wide = to - from, was = wide + late_to - late_from;
    if (was > 0.0 && fabs(was - wide) > wide * 0.001) // it gets closer by as much in each moment, and farther just the same
        left = (std::pow(was / wide, left) - 1.0) / (was / wide - 1.0);
    late_from = (float)(late_from * left), late_to = (float)(late_to * left);
    const double tenth = (to - from) / larger(area.width(), 1.f) * 0.1; // of a pixel
    if (first || at_once || accessibility::less_motion || (fabs(late_from) < tenth && fabs(late_to) < tenth) || to + late_to <= from + late_from)
        late_from = late_to = 0.f;
    else
        ui::animate();
    shown_from = from + late_from, shown_to = to + late_to;
}

// what shows

void t_plot::cut(t_part* one, const t_part& next, float x) { // the line to the next one begins there
    const float value = one->first + (next.first - one->first) * ((x - one->x) / (next.x - one->x));
    *one = { x, value, std::isfinite(value) ? t_reach{ value, value } : t_reach() };
}

void t_plot::find_parts(float width) { // of all lines
    apart = (float)(width / (shown_to - shown_from));
    level = 0;
    while (level < 30 && (double)(1 << level) * apart * ui::framebuffer_scale.x < 1.0)
        level++;
    const double size = 1 << level;
    reach = {}, whole_ones = true;
    if (parts.size() < lines.size())
        parts.resize(lines.size());
    for (size_t which = 0; which < lines.size(); which++) {
        const t_plot_values& its = values[which];
        std::vector<t_part>& here = parts[which];
        here.clear();
        const double last_one = its.count() > 0 ? (its.count() - 1) >> level : -1;
        const int first = (int)clamp(std::floor(shown_from / size), 0.0, last_one + 1.0), end = (int)clamp(std::ceil(shown_to / size), -1.0, last_one);
        for (int i = first; i <= end; i++) {
            const float x = (float)((double)i * size - shown_from) * apart, value = its.at(i << level);
            const t_reach those = level == 0 ? std::isnan(value) ? t_reach() : t_reach{ value, value } : its.of(level, i);
            here.push_back({ x, value, those });
            whole_ones &= those.empty() || (whole(those.low) == those.low && whole(those.high) == those.high);
        }
        if (level == 0 && !here.empty()) { // the ones next to what shows can be far outside. a single one is its own neighbor, and gone then
            const size_t next = here.size() > 1 ? 1 : 0;
            if (here.front().x < -4.f)
                cut(&here.front(), here[next], -4.f);
            if (here.back().x > width + 4.f)
                cut(&here.back(), here[here.size() - 1 - next], width + 4.f);
        }
        for (const t_part& one : here)
            reach.add(one.reach);
    }
}

void t_plot::find_range(const t_rect& area) { // from one even number to another, so that what's between them can be read
    const bool given = options->min != options->max;
    double least = given ? options->min : reach.empty() ? 0.0 : reach.low, most = given ? options->max : reach.empty() ? 1.0 : reach.high;
    if (least > most)
        std::swap(least, most);
    if (!given) {
        if (least > 0.0 && least < most * 0.5)
            least = 0.0;
        if (most < 0.0 && most > least * 0.5)
            most = 0.0;
        if (most - least <= fabs(most) * 1e-6) // all of them are the same
            least = smaller(least * 1.2, 0.0), most = larger(most * 1.2, least == 0.0 && most == 0.0 ? 1.0 : 0.0);
    }
    every = even((most - least) / clamp((double)area.height() / (line * 1.6), 1.0, 6.0));
    if (!given && numbered)
        least = std::floor(least / every + 1e-6) * every, most = std::ceil(most / every - 1e-6) * every;
    least = clamp(least, -1e37, 1e37), most = clamp(most, -1e37, 1e37); // there's room for the way from one to the other
    const float speed = style::themes::active.plot.speed;
    low = animations::set(animations::key("plot_low", id), (float)least, speed);
    high = animations::set(animations::key("plot_high", id), (float)most, speed);
    if (!(high > low))
        high = low + larger(1.0, fabs(low) * 1e-6);
}

void t_plot::find_points(int which, const t_rect& area) {
    points.clear(), ends.clear(), bands.clear(), band_ends.clear(), edge.clear(), edge_ends.clear();
    const auto add = [](std::vector<t_vec2>& to, const std::vector<int>& ends, t_vec2 point) {
        if (to.size() == (ends.empty() ? 0 : (size_t)ends.back()) || fabsf(point.x - to.back().x) + fabsf(point.y - to.back().y) > 0.02f)
            to.push_back(point);
    };
    const auto end = [](auto& of, std::vector<int>& ends) {
        if (of.size() > (ends.empty() ? 0 : (size_t)ends.back()))
            ends.push_back((int)of.size());
    };
    const auto end_line = [&] {
        if (points.size() == (ends.empty() ? 0 : (size_t)ends.back()) + 1) // one by itself is a short line
            points.push_back(points.back() + t_vec2(larger(1.f, style::themes::active.plot.thickness * style::scale), 0.f));
        end(points, ends);
    };
    const std::vector<t_part>& all = parts[which];
    const float wide = (float)(1 << level) * apart, pixel = (float)((high - low) / larger(area.height(), 1.f)), half = look_thickness() * 0.5f;
    const auto in_line = [] { return points.size() > (ends.empty() ? 0 : (size_t)ends.back()); };
    const auto in_band = [] { return bands.size() > (band_ends.empty() ? 0 : (size_t)band_ends.back()); };
    const auto next_of = [&all](size_t i) { return i + 1 < all.size() && !std::isnan(all[i + 1].first) ? all[i + 1].first : all[i].first; };
    const auto up_and_down = [&](size_t i, float least) { // in there, by more pixels than it takes to get to the next one. it's all of that then
        const auto& [aside, first, reach] = all[i];
        return level > 0 && !reach.empty() && !(reach.high - reach.low - (std::isnan(first) ? 0.f : fabsf(next_of(i) - first)) <= pixel * least);
    };
    for (size_t i = 0; i < all.size(); i++) {
        const auto& [aside, first, reach] = all[i];
        const float x = area.min.x + aside;
        if (reach.empty()) {
            end_line(), end(bands, band_ends), end(edge, edge_ends);
            continue;
        }
        const bool has_first = !std::isnan(first);
        // how far those go that aren't between this one and the next part's
        const float next = next_of(i);
        const float from = has_first ? smaller(first, next) : INFINITY, to = has_first ? larger(first, next) : -INFINITY;
        const bool lower = level > 0 && reach.low < from - pixel * 0.5f, higher = level > 0 && reach.high > to + pixel * 0.5f, up = next >= first;
        bool many = up_and_down(i, in_band() ? 0.5f : 3.f);
        if (!many && in_band() && i + 1 < all.size()) // it may begin at one end and go on at the other just by chance. one or two like that aren't a gap in the band
            many = up_and_down(i + 1, 0.5f) || (!all[i + 1].reach.empty() && i + 2 < all.size() && up_and_down(i + 2, 0.5f));
        if (has_first && (!many || in_line())) {
            add(points, ends, { x, y_of(area, first) });
            add(edge, edge_ends, points.back());
        }
        if (many) {
            end_line();
            const float most = sqrtf(reach.spread), onward = std::isnan(next) ? reach.high : next; // the band goes on there
            t_band band = { x, y_of(area, larger(reach.high, onward)) - half, y_of(area, smaller(reach.low, onward)) + half, y_of(area, smaller(reach.mean + most, reach.high)) - half, y_of(area, larger(reach.mean - most, reach.low)) + half };
            if (!in_band())
                bands.push_back(band);
            band.x = x + wide * 0.5f;
            bands.push_back(band);
            add(edge, edge_ends, { band.x, y_of(area, clamp(0.f, reach.low, reach.high)) });
            if (i + 1 == all.size() || all[i + 1].reach.empty())
                band.x = x + wide, bands.push_back(band);
            continue;
        }
        if (in_band()) {
            t_band last = bands.back();
            last.x = x, bands.push_back(last);
            end(bands, band_ends);
        }
        for (const bool low_one : { up, !up })
            if (low_one ? lower : higher) {
                add(points, ends, { x + wide * (low_one == up ? 0.33f : 0.67f), y_of(area, low_one ? reach.low : reach.high) });
                add(edge, edge_ends, points.back());
            }
    }
    end_line(), end(bands, band_ends), end(edge, edge_ends);
}

// how it looks

static void draw_line(t_drawlist* drawlist, const t_vec2* points, int count, t_rgba color, float thickness) {
    // one that turns back sharply is cut off there: a pointed end like polyline() has would be higher than the value
    const float inside = larger(thickness - 1.f, 0.f) * 0.5f, outside = inside + 1.f;
    constexpr int most = 4000; // the index of a vertex isn't larger than 65535
    for (int from = 0; from < count - 1; from += most) {
        const int here = smaller(count - from, most + 1);
        const t_drawlist::t_room room = drawlist->reserve((here * 2 - 1) * 18, here * 8);
        t_vertex* vertex = room.vertices;
        t_index* index = room.indices;
        int first = room.first;
        const auto across = [&](int i) { // the line from there
            const t_vec2 way = points[from + i + 1] - points[from + i];
            const float length = sqrtf(way.x * way.x + way.y * way.y);
            return length > 0.f ? t_vec2(way.y / length, -way.x / length) : t_vec2(0.f, -1.f);
        };
        const t_vec2 uv = drawlist->white_pixel();
        const auto rib = [&](t_vec2 at, t_vec2 to, bool begins) { // one faded vertex on each side of it
            vertex[0] = { at + to * outside, uv, color & ~opaque };
            vertex[1] = { at + to * inside, uv, color };
            vertex[2] = { at - to * inside, uv, color };
            vertex[3] = { at - to * outside, uv, color & ~opaque };
            vertex += 4;
            if (!begins)
                for (int k = 0; k < 3; k++, index += 6) {
                    index[0] = (t_index)(first + k), index[1] = (t_index)(first + k + 1), index[2] = (t_index)(first + k + 5);
                    index[3] = (t_index)(first + k), index[4] = (t_index)(first + k + 5), index[5] = (t_index)(first + k + 4);
                }
            first += begins ? 0 : 4;
        };
        t_vec2 before = across(0);
        rib(points[from], before, true);
        for (int i = 1; i < here; i++) {
            const t_vec2 at = points[from + i], after = from + i + 1 < count ? across(i) : before;
            const float straight = before.x * after.x + before.y * after.y;
            if (straight > 0.3f)
                rib(at, (before + after) * (1.f / (1.f + straight)), false);
            else {
                rib(at, before, false);
                rib(at, after, false);
            }
            before = after;
        }
        drawlist->give_back((here * 2 - 1) * 18 - (int)(index - room.indices), here * 8 - (int)(vertex - room.vertices));
    }
}

static void draw_band(t_drawlist* drawlist, const t_band* bands, int count, float t_band::* top, float t_band::* bottom, t_rgba color) {
    constexpr int most = 12000;
    const t_vec2 uv = drawlist->white_pixel();
    for (int from = 0; from < count - 1; from += most) {
        const int here = smaller(count - from, most + 1);
        const t_drawlist::t_room room = drawlist->reserve((here - 1) * 18, here * 4);
        for (int i = 0; i < here; i++) {
            const float x = bands[from + i].x, from_y = bands[from + i].*top, to_y = bands[from + i].*bottom, inside = smaller(0.5f, (to_y - from_y) * 0.5f);
            room.vertices[i * 4] = { t_vec2(x, from_y - 0.5f), uv, color & ~opaque };
            room.vertices[i * 4 + 1] = { t_vec2(x, from_y + inside), uv, color };
            room.vertices[i * 4 + 2] = { t_vec2(x, to_y - inside), uv, color };
            room.vertices[i * 4 + 3] = { t_vec2(x, to_y + 0.5f), uv, color & ~opaque };
            t_index* const index = room.indices + (i - 1) * 18;
            for (int k = 0; k < 3 && i > 0; k++) {
                const int first = room.first + (i - 1) * 4 + k;
                index[k * 6] = (t_index)first, index[k * 6 + 1] = (t_index)(first + 1), index[k * 6 + 2] = (t_index)(first + 5);
                index[k * 6 + 3] = (t_index)first, index[k * 6 + 4] = (t_index)(first + 5), index[k * 6 + 5] = (t_index)(first + 4);
            }
        }
    }
}

void t_plot::fill(const t_rect& area, t_rgba color) const { // from the line down to 0, or up to it
    const float base = clamp(y_of(area, 0.0), area.min.y, area.max.y), strength = saturate(style::themes::active.plot.fill);
    t_drawlist* const drawlist = core::drawlist();
    const bool by_shader = (bool)style::fills::plot && effects::begin(drawlist, area.min, area.max, style::fills::plot, { .color = t_color(color) });
    if (!by_shader && strength <= 0.f)
        return;
    const t_rgba clear = color & ~opaque;
    const float opacity = (float)(color >> 24) * strength / larger(area.height(), 1.f);
    const auto at_height = [&](float y) { return by_shader ? white : clear | (t_rgba)smaller(fabsf(base - y) * opacity + 0.5f, 255.f) << 24; };
    constexpr int most = 16000;
    const t_vec2 uv = drawlist->white_pixel();
    for (size_t run = 0, begins = 0; run < edge_ends.size(); begins = (size_t)edge_ends[run++])
        for (int from = (int)begins; from < edge_ends[run] - 1; from += most) {
            const int here = smaller(edge_ends[run] - from, most + 1);
            const t_drawlist::t_room room = drawlist->reserve((here - 1) * 6, here * 2);
            for (int i = 0; i < here; i++) {
                const t_vec2 at = edge[(size_t)(from + i)];
                room.vertices[i * 2] = { at, uv, at_height(at.y) };
                room.vertices[i * 2 + 1] = { t_vec2(at.x, base), uv, by_shader ? white : clear };
                if (i == 0)
                    continue;
                t_index* const index = room.indices + (i - 1) * 6;
                const int first = room.first + (i - 1) * 2;
                index[0] = (t_index)first, index[1] = (t_index)(first + 2), index[2] = (t_index)(first + 3);
                index[3] = (t_index)first, index[4] = (t_index)(first + 3), index[5] = (t_index)(first + 1);
            }
        }
    if (by_shader)
        effects::end(drawlist);
}

void t_plot::grid(const t_rect& all, const t_rect& area) const { // lines across it, and what they're at next to it
    const style::t_look::t_plot& look = style::themes::active.plot;
    const float thickness = larger(rounded(style::scale), 1.f);
    static std::string text;
    const double first = std::ceil(low / every - 0.01);
    for (int i = 0; i < 20 && (first + i) * every <= high + every * 0.01; i++) {
        const double value = (first + i) * every;
        const float y = whole(y_of(area, value));
        core::drawlist()->fill_rect(t_vec2(area.min.x, y), t_vec2(area.max.x, y + thickness), look.grid);
        text.clear(), add_value(text, value, digits_for(every));
        const t_vec2 size = render::text::size(text.c_str());
        render::text::draw(core::drawlist(), t_vec2(area.min.x - whole(line * 0.5f) - size.x, clamp(y - whole(size.y * 0.5f), all.min.y, all.max.y - size.y)), look.faint, text.c_str());
    }
}

void t_plot::places(const t_rect& all, const t_rect& area) const { // under it
    const style::t_look::t_plot& look = style::themes::active.plot;
    const double from = place_of(shown_from), to = place_of(shown_to);
    const float y = all.max.y - line;
    static std::string text;
    const auto wide = [](const std::string& text) { return render::text::size(text.c_str()).x; };
    const auto draw = [&](float x, float width, const style::t_tone& tone) { render::text::draw(core::drawlist(), t_vec2(whole(x - width * 0.5f), y), tone, text.c_str()); };
    const auto inside = [&](float x, float width) { return clamp(x, area.min.x + width * 0.5f, larger(all.max.x - width * 0.5f, area.min.x + width * 0.5f)); };
    const auto next = [&](double least) { return options->time ? even_time(least) : even(least); };
    double step = next((to - from) * line * 3.f / area.width());
    for (int i = 0; i < 12; i++) { // until there's room between them
        text.clear(), add_place(text, to, step);
        float width = wide(text);
        text.clear(), add_place(text, from, step);
        width = larger(width, wide(text));
        if (step / (to - from) * area.width() >= width + line * 1.5f)
            break;
        step = next(step * 1.01);
    }
    float taken_from = FLT_MAX, taken_to = -FLT_MAX, last_to = -FLT_MAX;
    if (at >= 0) {
        text.clear(), add_place(text, place_of(at), between());
        const float width = wide(text), x = inside(x_of(area, at), width);
        draw(x, width, look.text);
        taken_from = x - width * 0.5f - line * 0.5f, taken_to = x + width * 0.5f + line * 0.5f;
    }
    const double aside = options->time ? ahead_of_utc(from) : 0.0, first = std::ceil((from + aside) / step - 1e-6);
    for (int i = 0; i < 100; i++) {
        double place = (first + i) * step - aside;
        if (options->time && step > 3600.0) // it can be summer there
            if (const double now = ahead_of_utc(place), there = place + aside - now; ahead_of_utc(there) == now)
                place = there;
        if (!(place <= to + step * 1e-6))
            break;
        text.clear(), add_place(text, place, step);
        const float width = wide(text), x = inside(x_of(area, value_of(place)), width);
        if ((x + width * 0.5f >= taken_from && x - width * 0.5f <= taken_to) || x - width * 0.5f < last_to + line * 0.5f)
            continue;
        draw(x, width, look.faint);
        last_to = x + width * 0.5f;
    }
}

// over it is what it's called, and on the other side each line with what it's at where the user points, or at its end. when there's no room for
// those next to its name they're under it. a number has the room that the widest one needs, otherwise all would move with every new value

void t_plot::find_names(const t_rect& all, const core::t_label& name) {
    legend.clear();
    static std::string text;
    float widest = 0.f;
    for (const double value : { low, high }) {
        text.clear(), add_value(text, value, reading_digits());
        for (char& letter : text)
            letter = letter >= '1' && letter <= '9' ? '0' : letter;
        widest = larger(widest, whole(render::text::size(text.c_str()).x));
    }
    const float gap = whole(line * 0.4f), dot = lines.size() > 1 ? whole(line * 0.5f) + gap : 0.f;
    float wide = -line;
    for (size_t which = 0; which < lines.size(); which++) {
        text.clear(), add_reading(text, (int)which);
        const float called = lines[which].name ? whole(render::text::size(lines[which].name).x) : 0.f;
        legend.push_back({ 0.f, 0, called, larger(widest, whole(render::text::size(text.c_str()).x)) });
        legend.back().width += dot + called + (called > 0.f ? gap : 0.f);
        wide += line + legend.back().width;
    }
    const bool next_to = all.min.x + (name.size.x > 0.f ? name.size.x + line : 0.f) + wide <= all.max.x;
    float x = next_to ? all.max.x - wide : all.min.x;
    rows = next_to || name.size.x <= 0.f ? 0 : 1;
    for (t_legend& one : legend) {
        if (!next_to && x > all.min.x && x + one.width > all.max.x)
            x = all.min.x, rows++;
        one.x = x, one.row = rows;
        x += one.width + line;
    }
    rows++;
}

void t_plot::names(const t_rect& all, const core::t_label& name, const char* label) const {
    const style::t_look::t_plot& look = style::themes::active.plot;
    t_drawlist* const drawlist = core::drawlist();
    static std::string text;
    if (const std::string_view called = render::text::fitting({ label, (size_t)(name.end - label) }, all.width()); name.size.x > 0.f)
        render::text::draw(drawlist, all.min, look.text, called.data(), called.data() + called.size());
    for (size_t which = 0; which < legend.size(); which++) {
        const t_legend& one = legend[which];
        if (one.row >= rows)
            break;
        text.clear(), add_reading(text, (int)which);
        const float y = all.min.y + one.row * whole(line * row_height), right = one.x + one.width;
        if (lines.size() > 1)
            drawlist->fill_circle(t_vec2(one.x + line * 0.25f, y + line * 0.5f), line * 0.25f, color_of((int)which));
        render::text::draw(drawlist, t_vec2(right - whole(render::text::size(text.c_str()).x), y), look.text, text.c_str());
        if (one.called > 0.f)
            render::text::draw(drawlist, t_vec2(one.x + (lines.size() > 1 ? whole(line * 0.5f) + whole(line * 0.4f) : 0.f), y), look.faint, lines[which].name);
    }
}

void t_plot::describe(const char* label) const {
    static std::string text;
    text.clear();
    if (at >= 0 && options->step > 0.0)
        add_place(text, place_of(at), between()), text += ": ";
    for (size_t which = 0; which < lines.size(); which++) {
        const size_t before = text.size();
        add_reading(text, (int)which);
        if (const char* const its = lines[which].name; its && its[0] && text.size() > before)
            text.insert(before, " ").insert(before, its);
        if (which > 0 && text.size() > before)
            text.insert(before, ", ");
    }
    if (lines.size() == 1 && at < 0 && reach.low < reach.high) { // what one sees
        static std::string least, most;
        least.clear(), add_value(least, reach.low, reading_digits());
        most.clear(), add_value(most, reach.high, reading_digits());
        char from_to[200];
        snprintf(from_to, sizeof(from_to), accessibility::words.reach, least.c_str(), most.c_str());
        text += text.empty() ? "" : ", ", text += from_to;
    }
    accessibility::item(accessibility::e_role::plot, label, { .value = text.c_str() });
    if (keys_went)
        accessibility::announce(text.c_str(), true);
}

void t_plot::draw(const t_rect& all, const t_rect& area) {
    const style::t_look::t_plot& look = style::themes::active.plot;
    const float thickness = look.thickness * style::scale, half = thickness * 0.5f;
    t_drawlist* const drawlist = core::drawlist();
    if (numbered)
        grid(all, area);
    if (placed)
        places(all, area);
    drawlist->push_clip(t_vec2(area.min.x, area.min.y - half - 1.f), t_vec2(area.max.x, area.max.y + half + 1.f), true);
    const float pointer = at >= 0 ? x_of(area, at) : -FLT_MAX;
    const bool there = pointer >= area.min.x - 1.f && pointer <= area.max.x + 1.f;
    if (there)
        drawlist->fill_rect(t_vec2(whole(pointer), area.min.y), t_vec2(whole(pointer) + larger(rounded(style::scale), 1.f), area.max.y), look.pointer);
    for (int which = (int)lines.size() - 1; which >= 0; which--) { // the first is on top
        find_points(which, area);
        if (lines.size() == 1)
            fill(area, color_of(which));
        const t_rgba color = color_of(which), rare = (color & ~opaque) | (t_rgba)((float)(color >> 24) * saturate(look.rare) + 0.5f) << 24;
        for (size_t run = 0, begins = 0; run < band_ends.size(); begins = (size_t)band_ends[run++]) {
            draw_band(drawlist, bands.data() + begins, band_ends[run] - (int)begins, &t_band::top, &t_band::bottom, rare);
            draw_band(drawlist, bands.data() + begins, band_ends[run] - (int)begins, &t_band::most_top, &t_band::most_bottom, color);
        }
        for (size_t run = 0, begins = 0; run < ends.size(); begins = (size_t)ends[run++])
            draw_line(drawlist, points.data() + begins, ends[run] - (int)begins, color, thickness);
    }
    drawlist->pop_clip();
    for (int which = (int)lines.size() - 1; which >= 0 && there; which--)
        if (const float value = values[which].at(at); !std::isnan(value)) {
            const t_vec2 center(pointer, y_of(area, value));
            drawlist->fill_circle(center, (look.dot + 1.5f) * style::scale, style::t_tone(style::tones::background).alpha(1.f));
            drawlist->fill_circle(center, look.dot * style::scale, color_of(which));
        }
}

int t_plot::build(const char* label, std::span<const t_plot_line> the_lines, const t_plot_options& given) {
    const std::optional<t_remembered> before = core::trial ? std::optional(static_cast<const t_remembered&>(*this)) : std::nullopt; // nobody sees this frame, so nothing is remembered of it
    lines = the_lines, options = &given;
    const core::t_label name = core::label(label);
    id = name.id, line = core::font_size();
    const t_vec2 pos = whole(core::cursor());
    const t_rect all(pos, pos + t_vec2(whole(core::room().x), plot_height(given)));
    numbered = all.height() > line * 4.f, placed = numbered && given.step > 0.0;
    const bool named = all.height() > line * 3.f && (name.size.x > 0.f || lines.size() > 1 || (!lines.empty() && lines[0].name && lines[0].name[0]));
    core::layout(all, named ? 0.f : -1.f);

    int points_at = -1;
    bool visible;
    t_rect area;
    {
        const core::from_left always(all.min.x, all.max.x); // also in a ui from the right, like any other
        visible = core::add(all, id, given.view ? core::item_moves : core::item_no_focus);
        if (visible || accessibility::active) {
            const bool over = visible && core::over_last(), anew = !core::trial && std::exchange(frame, core::frame()) != core::frame() - 1;
            values.resize(lines.size());
            int count = 0;
            for (size_t i = 0; i < lines.size(); i++) {
                values[i].follow(lines[i].values, given.version, anew);
                count = larger(count, values[i].count());
            }
            const float over_it = whole(line * row_height), half = look_thickness() * 0.5f;
            area = t_rect(all.min.x + (numbered ? gutter : 0.f), all.min.y + (named ? rows * over_it : numbered ? whole(line * 0.5f) : half), all.max.x, all.max.y - (placed ? over_it : numbered ? whole(line * 0.5f) : half));
            area.max.x = larger(area.max.x, area.min.x + 1.f);
            at = -1, keys_went = false;
            find_view(area, count);
            last_shown = (int)clamp(std::floor(to + 0.001), -1.0, (double)count - 1.0);
            for (int again = 0; again < 3; again++) { // the numbers have to fit next to it
                find_parts(area.width());
                find_range(area);
                float needed = 0.f;
                if (numbered)
                    for (const double at : { std::ceil(low / every - 0.01) * every, std::floor(high / every + 0.01) * every }) {
                        static std::string text;
                        text.clear(), add_value(text, at, digits_for(every));
                        needed = larger(needed, render::text::size(text.c_str()).x + whole(line * 0.5f));
                    }
                if (given.view && numbered && !core::trial) {
                    auto& own = given.view->own;
                    if (own.frame != core::frame())
                        own.gutter = own.widest, own.widest = 0.f, own.frame = core::frame();
                    if (needed > own.gutter && needed > own.widest) // the others follow in the next one
                        ui::animate();
                    own.widest = larger(own.widest, needed), needed = larger(needed, own.gutter);
                }
                if (!numbered || needed == gutter)
                    break;
                gutter = needed;
                area.min.x = smaller(all.min.x + gutter, area.max.x - 1.f);
            }

            const t_vec2 mouse = input::mouse_pos();
            if (pointed >= count || !core::has_keyboard(id))
                pointed = -1;
            if (count > 0 && over && area.contains(mouse) && (pointed < 0 || mouse != mouse_then))
                at = (int)clamp(std::round(shown_from + (mouse.x - area.min.x) / apart), 0.0, (double)count - 1.0), pointed = -1;
            else
                at = pointed;
            if (given.view && !core::trial) { // the other plots with the same one point there too
                double& its = given.view->at;
                if (pointed >= 0 && !keys_went && !std::isnan(its) && !std::isnan(said) && its != said) // the mouse is in one of them
                    pointed = at = -1, said = NAN;
                points_at = at;
                if (at >= 0)
                    its = said = place_of(at);
                else if (!std::isnan(said))
                    its = said = NAN;
                else if (!std::isnan(its) && count > 0)
                    at = (int)clamp(std::round(value_of(its)), -1.0, (double)count - 1.0);
            }
            else
                points_at = at;
            if (named) {
                const int had = rows;
                find_names(all, name);
                rows = smaller(rows, larger((int)((all.height() - line * 3.f) / over_it), 1));
                if (rows != had) // it's as high as it should be in the next frame
                    area.min.y = all.min.y + rows * over_it, ui::animate();
            }
            if (accessibility::active)
                describe(label);
            if (visible)
                draw(all, area);
        }
    }
    if (visible && named)
        names(all, name, label);
    seen = ui::time;
    if (before)
        static_cast<t_remembered&>(*this) = *before;
    return points_at;
}

int mira::widgets::plot(const char* label, std::span<const t_plot_line> lines, const t_plot_options& options) {
    if (core::measuring()) {
        core::layout(t_vec2(whole(core::room().x), plot_height(options)));
        return -1;
    }
    core::once_a_second([] { core::forget_oldest(remembered, 100, [](const t_plot& plot) { return plot.seen; }); });
    return remembered[core::id(label)].build(label, lines, options);
}

static const mira::ui::t_kept kept(remembered);
