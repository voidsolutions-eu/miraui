#include "ui_web.h"
#include "page.h"
#include "../system/given.h"
#include "../system/saved.h"
#include <emscripten.h>
#include <emscripten/html5.h>
#include <utility>

// mira::platform in a page. an app can't wait for anything there, the browser calls it: for a frame when the next one is due and the display
// is ready (miraui_turn()), and for what happens in between, which the next frame gets

using namespace mira;
using namespace mira_web;

// the window that's worked with, in the display's pixels. the page is the screen it's on
static ui::t_state* self = nullptr; // what page.js calls it
static t_vec2 window_pos, window_size;
static bool own = true;             // it has a place of its own in front of the page. only the first one may be in the page itself, which says where
static t_rect normal_rect;          // what it goes back to from being maximized
static bool maximized = false, full = false;
static float fitting_scale = 1.f;   // that it's drawn at, unless it has a zoom of its own: see fit()
static t_vec2 blurred(-1.f, 0.f);   // the page behind it, how far and how round the window's corners are. as it was told last
static bool takes_text = false;     // the last set_text_input()
static t_rect text_cursor;

static bool there = false;          // there's a page. off-screen there's none
static float content_scale = 1.f;   // the display's pixels for one of the page's
static t_vec2 page_size;
static t_vec2 mouse;                // in the page
static bool blur = false;         // set_blur()
static bool can_blur = false;
static std::array<bool, 256> held;   // keys and buttons
static std::string in_clipboard;     // what was copied in the app last, or what the browser gave it with a paste
static platform::t_preferences wishes;
static void (*draws)() = nullptr;    // the first window

static void put(const t_rect& rect) { // the window, there
    window_pos = rect.min;
    window_size = rect.size();
    if (own)
        miraui_place(self, window_pos.x, window_pos.y, window_size.x, window_size.y);
}

static t_rect on_page(const t_rect& rect) { // as much of it as fits, and at least the titlebar can be reached
    const t_vec2 size = smaller(rect.size(), page_size), half = whole(size * 0.5f);
    const t_vec2 min = clamp(rect.min, t_vec2(-half.x, 0.f), larger(page_size - t_vec2(half.x, style::titlebar::height), t_vec2()));
    return t_rect(min, min + size);
}

static t_rect whole_page() { return t_rect(t_vec2(), page_size); }

static float fit() { // the page's scale, or less where that's smaller than platform::min_size, like a phone: all of the app is there then. returns the last one
    const t_vec2 room = own ? page_size : window_size, needs = larger(platform::min_size * content_scale, t_vec2(1.f, 1.f));
    return std::exchange(fitting_scale, content_scale * smaller(1.f, larger(smaller(room.x / needs.x, room.y / needs.y), 0.1f)));
}

static bool create_renderer() { return renderer::create() && effect_renderer::create(); } // for all windows

bool mira::platform::create(const char* title, t_vec2 pos, t_vec2 size) {
    windows::start();
    opened_as = title;
    if (variables::title.name.empty() && variables::title.accent.empty())
        variables::title.name = title;
    style::titlebar::buttons = minimizes = false; // the browser has them
    effects::while_unfocused = true;  // it doesn't ask for frames of a page that nobody sees

    const bool was_maximized = windows::put_back("", resizable, &pos, &size);
    own = miraui_open_page(); // miraui_page_is() knows after that how big everything is
    there = true;
    ui::size = size * style::scale;
    fit();
    style::set_scale(fitting_scale);
    if (own) {
        const t_vec2 fits = smaller(ui::size, page_size);
        if (pos.x == FLT_MAX)
            pos = whole((page_size - fits) * 0.5f);
        put(on_page(t_rect(pos, pos + fits)));
    }
    miraui_set_title(title);
    normal_rect = window_rect();
    if (!webgl::create_device(true) || !webgl::create_frames(window_size) || !create_renderer()) {
        destroy();
        return false;
    }
    can_blur = miraui_blurs();
    if (!can_blur)
        style::window::background = style::window::shader;
    set_blur(style::window::background == style::window::blur);
    if (was_maximized)
        maximize();
    return true;
}

bool mira::platform::create_offscreen(t_vec2 size) {
    window_size = ui::size = size;
    style::window::background = style::window::shader;
    if (!webgl::create_device(false) || !webgl::create_frames(size) || !create_renderer()) {
        destroy();
        return false;
    }
    return true;
}

bool mira::platform::resize_offscreen(t_vec2 size) {
    if (there || size.x < 1.f || size.y < 1.f)
        return false;
    if (size.x == window_size.x && size.y == window_size.y)
        return true;
    window_size = size;
    return webgl::create_frames(size);
}

bool mira::platform::open_window(const char*, t_vec2 pos, t_vec2 size, float zoom, bool apart, ui::t_state* state) {
    if (device_lost) // the first one's next frame makes it again, this one is tried again after it
        return false;
    if (there) {
        fit();
        style::set_scale(zoom * fitting_scale);
    }
    window_size = ui::size = t_vec2(rounded(size.x * style::scale), rounded(size.y * style::scale));
    if (!webgl::create_frames(ui::size))
        return false;
    if (there) {
        self = state;
        miraui_open_window(self, apart);
        put(on_page(t_rect(pos, pos + ui::size)));
        normal_rect = window_rect();
        miraui_focus(self);
    }
    return true;
}

static void destroy_frames() { // the window's that's worked with
    effect_renderer::destroy_window();
    webgl::destroy_frames();
}

void mira::platform::close_window() {
    destroy_frames();
    if (self)
        miraui_close_window(std::exchange(self, nullptr));
}

static void destroy_device() { // what's on it
    if (!webgl::context) // there never was one
        return;
    windows::each(destroy_frames);
    effect_renderer::destroy();
    renderer::destroy();
}

bool mira::platform::renew_device() {
    destroy_device();
    bool made = true;
    windows::each([&made] { made = made && webgl::create_frames(window_size); });
    return made && create_renderer();
}

void mira::platform::destroy() { // also cleans up after a create() that failed partway
    end_parts();
    windows::destroy();
    resources::images::clear();
    resources::fonts::release();
    destroy_textures();
    destroy_device();
    webgl::destroy_device();
    device_lost = false;
    if (std::exchange(there, false))
        miraui_close_page();
}

void mira::platform::set_title(const char* title) {
    if (there && windows::is_first())
        miraui_set_title(title);
}

ui::t_state* mira_web::current_window() { return self; }
bool mira::platform::on_screen() { return there; }
bool mira::platform::ready(float) { return true; } // the browser asked for the frame
void mira::platform::handle_events(float) {}       // they came already
float mira::platform::zoom() { return style::scale / fitting_scale; }

static float shows_for = 1.f / 60.f; // a frame, on the display it's on
float mira::platform::frame_time() { return shows_for; }

void mira::platform::wake() {
    if (there)
        miraui_wake();
}

void mira::platform::new_frame() {
    if (window_state() == window_normal)
        normal_rect = window_rect();
    const t_picture& canvas = webgl::canvas;
    if (!device_lost && window_size.x > 0.f && window_size.y > 0.f && (canvas.width != (int)window_size.x || canvas.height != (int)window_size.y)) {
        webgl::create_frames(window_size);
        ui::redraw();
    }
    effect_renderer::update_backdrop();
    const t_vec2 now(blur && can_blur ? style::themes::active.effects.glass * 24.f * content_scale : 0.f, style::window::rounding());
    if (there && own && (now.x != blurred.x || now.y != blurred.y)) {
        blurred = now;
        miraui_blur(self, now.x, now.y);
    }
}

t_vec2 mira::platform::display_size() { return hidden() ? t_vec2() : window_size; }
t_vec2 mira::platform::framebuffer_scale() { return t_vec2(1.f, 1.f); }

void mira::platform::present() {
    if (device_lost)
        return;
    resources::fonts::upload();
    const t_draw_data* const data = core::draw_data();
    finish_textures(data);
    if (data->size.x <= 0.f || data->size.y <= 0.f)
        return;
    frame_stats.copied_pixels = 0;
    if (measure_gpu)
        webgl::begin_timer();
    webgl::begin_frame();
    renderer::draw(*data);
    if (measure_gpu)
        webgl::end_timer();
    if (there)
        webgl::show(self);
}

// the loop: windows::turn() builds what's due

void mira_web::run(void (*window)()) {
    draws = window;
    miraui_start();
    emscripten_exit_with_live_runtime(); // main() never goes on
}

#define CALLED extern "C" EMSCRIPTEN_KEEPALIVE // by page.js

CALLED float miraui_turn() { // builds the frames that are due, returns in how many seconds the next one is. below 0 when the app has ended
    const double now = emscripten_get_now();
    static double last = 0.0;
    if (const float since = (float)(now - std::exchange(last, now)) * 0.001f; since > 0.002f && since < 0.05f) // a frame that came late says nothing about the display
        shows_for += (since - shows_for) * (since < shows_for ? 0.2f : 0.02f);
    const float wait = windows::turn(draws);
    if (wait >= 0.f)
        return wait;
    platform::destroy();
    initialize::destroy();
    return wait;
}

CALLED void miraui_page_is(float scale, float width, float height, float x, float y, float canvas_width, float canvas_height) { // the canvas of the first window, without a size when it has its own place
    page_size = t_vec2(width, height);
    content_scale = scale;
    if (canvas_width > 0.f) {
        const ui::meanwhile in(nullptr);
        window_pos = t_vec2(x, y);
        window_size = t_vec2(canvas_width, canvas_height);
    }
    if (!there) // it comes up right now
        return;
    windows::each([] {
        if (const float last = fit(); last != fitting_scale)
            style::set_scale(style::scale * fitting_scale / last); // ui::size too, the window follows
        if (own)
            put(maximized || full ? whole_page() : on_page(platform::window_rect()));
        windows::happened();
    });
}

struct t_event { // came in for that window, which is the one that's worked with then
    const ui::meanwhile in;
    explicit t_event(ui::t_state* window) : in(window) { windows::happened(); }
};

CALLED void miraui_mouse(ui::t_state* window, float x, float y, float page_x, float page_y) {
    const t_event event(window);
    mouse = t_vec2(page_x, page_y);
    input::add_mouse_pos(t_vec2(x, y));
}

CALLED void miraui_mouse_left(ui::t_state* window) {
    const t_event event(window);
    input::add_mouse_pos(t_vec2(-FLT_MAX, -FLT_MAX));
}

CALLED void miraui_button(ui::t_state* window, int button, bool down) { // counted like the browser does
    const t_event event(window);
    const int ours[] = { input::left, input::middle, input::right }, keys[] = { keys::mouse_left, keys::mouse_middle, keys::mouse_right };
    if (button < 0 || button >= count(ours))
        return;
    held[keys[button]] = down;
    input::add_mouse_button(ours[button], down);
}

static t_vec2 in_notches(t_vec2 pixels) { return pixels / larger(core::wheel_step(FLT_MAX), 1.f); } // what's scrolled goes as far as the fingers do

CALLED void miraui_wheel(ui::t_state* window, float up, float to_side, bool fingers) { // notches, or pixels of a touchpad
    const t_event event(window);
    if (fingers) {
        const t_vec2 notches = in_notches(t_vec2(to_side, up));
        input::add_fingers(notches.y, notches.x);
    }
    else
        input::add_wheel(up, to_side);
}

// a finger on the screen is a mouse that presses what it touches. when it moves on before it's lifted it scrolls, unless what it's on goes
// along with it: a slider, text that's selected, the window's titlebar. one that rested for a while drags, or opens the menu that the right
// button does
static struct {
    t_vec2 from, last;
    bool down = false, decided = false, scrolls = false;
    double since = 0.0, moved = 0.0; // in seconds
    t_vec2 speed;                    // in pixels a second
} finger;
static constexpr double rests = 0.45;

enum { touched, moved_on, lifted, gone }; // page.js counts them

CALLED bool miraui_touch(ui::t_state* window, int what, float x, float y, double now) { // now is when the finger did that, a busy page hears of it later. true when that was a tap
    const t_event event(window);
    const t_vec2 pos(x, y);
    if (what == touched) {
        finger = { .from = pos, .last = pos, .down = true, .since = now, .moved = now };
        input::stop_wheel(); // what still goes on by itself
        input::add_mouse_button(input::left, true);
    }
    else if (!finger.down)
        return false;
    const t_vec2 way = pos - finger.last;
    if (what == moved_on && !finger.decided && length_squared(pos - finger.from) > 64.f * content_scale * content_scale && input::mouse_down(input::left)) {
        finger.decided = true;
        finger.scrolls = core::only_pressed() && now - finger.since < rests && !(own && !maximized && !full && finger.from.y < style::titlebar::height);
        if (finger.scrolls)
            core::let_go();
    }
    if (what == moved_on && finger.scrolls) {
        const t_vec2 notches = in_notches(way);
        input::add_fingers(notches.y, notches.x);
        const float part = saturate((float)(now - finger.moved) * 15.f);
        finger.speed += (way / larger((float)(now - finger.moved), 0.001f) - finger.speed) * part;
        finger.moved = now;
        finger.last = pos;
    }
    else if (what == moved_on && finger.decided)
        input::add_mouse_pos(pos);
    if (what == lifted || what == gone) {
        finger.down = false;
        const bool rested = !finger.decided && now - finger.since >= rests;
        if (finger.scrolls && now - finger.moved < 0.1) {
            const t_vec2 notches = in_notches(finger.speed);
            input::add_fingers_up(notches.y, notches.x);
        }
        if (what == gone || rested)
            core::let_go();
        input::add_mouse_button(input::left, false);
        if (what == lifted && rested) {
            input::add_mouse_button(input::right, true);
            input::add_mouse_button(input::right, false);
        }
        input::add_mouse_pos(t_vec2(-FLT_MAX, -FLT_MAX)); // it isn't over anything anymore
        return what == lifted && !finger.decided && !rested;
    }
    return false;
}

CALLED void miraui_key(ui::t_state* window, int key, bool down) { // 0: all that are held came up
    const t_event event(window);
    if (key != 0) {
        held[key & 0xFF] = down;
        input::add_key(key, down);
    }
    for (int i = keys::backspace; i < (int)held.size() && key == 0; i++)
        if (std::exchange(held[i], false))
            input::add_key(i, false);
}

CALLED void miraui_holds(ui::t_state* window, bool shift, bool control, bool alt, bool super) { // before each key
    const t_event event(window);
    const std::pair<int, bool> all[] = { { keys::shift, shift }, { keys::control, control }, { keys::alt, alt }, { keys::super, super } };
    for (const auto& [key, down] : all)
        if (std::exchange(held[key], down) != down)
            input::add_key(key, down);
}

CALLED void miraui_text(ui::t_state* window, const char* typed) {
    const t_event event(window);
    if (strpbrk(typed, "\r\n")) { // lines that come at once, from the clipboard of a phone's keyboard for one. an enter between them would send the first one
        widgets::type(core::edited(), typed);
        return;
    }
    unsigned int character;
    for (const char* at = typed, * const end = typed + strlen(typed); at < end; input::add_char(character))
        at += read_character(&character, at, end);
}

CALLED void miraui_composing(ui::t_state* window, const char* text) {
    const t_event event(window);
    input::add_composition(text, (int)strlen(text));
}

CALLED void miraui_pasted(ui::t_state* window, const char* text) { // the keys for it were pressed, and that's what is in the clipboard
    const t_event event(window);
    in_clipboard = text;
    input::add_key(keys::control, true);
    input::add_key('V', true);
    input::add_key('V', false);
    input::add_key(keys::control, held[keys::control]);
}

CALLED void miraui_focused(ui::t_state* window, bool now) {
    const t_event event(window);
    if (!now)
        held = {};
    input::add_focus(now);
}

CALLED void miraui_preferences(bool less_motion, bool more_contrast) {
    wishes.reduced_motion = less_motion;
    wishes.high_contrast = more_contrast;
    windows::each(windows::happened);
}

CALLED void miraui_fullscreen_is(ui::t_state* window, bool now) {
    const t_event event(window);
    if (now == full)
        return;
    full = now;
    if (!now && own)
        put(maximized ? whole_page() : on_page(normal_rect));
}

CALLED void miraui_restored() { platform::lose_device("the browser took it away"); } // it's back, and everything on it has to be made again

CALLED bool miraui_stays() { // something would be lost, see platform::stay_open()
    bool stays = false;
    windows::each([&stays] { stays = stays || platform::stays(); });
    return stays;
}

CALLED void miraui_leaves() { // the page may be closed
    windows::each(windows::note_place);
    saved::write_now();
}

bool mira::platform::key_held(int key) { return held[key & 0xFF]; }

// the window in the page

t_vec2 mira::platform::cursor_pos() { return there ? mouse : t_vec2(-FLT_MAX, -FLT_MAX); }
t_rect mira::platform::window_rect() { return t_rect(window_pos, window_pos + window_size); }
t_vec2 mira::platform::screen_size() { return page_size; }
mira::platform::t_screen mira::platform::screen_at(t_vec2) { return { .all = whole_page(), .work = whole_page() }; }
t_vec2 mira::platform::size_before_snap() { return t_vec2(); }
bool mira::platform::drag(int, t_vec2) { return false; }

void mira::platform::move(t_vec2 pos) { set_window_rect(t_rect(pos, pos + window_size)); }

void mira::platform::resize(t_vec2 size) {
    if (window_state() == window_normal)
        set_window_rect(t_rect(window_pos, window_pos + t_vec2(rounded(size.x), rounded(size.y))));
}

void mira::platform::set_window_rect(t_rect rect) {
    if (there && own && !full)
        put(rect);
}

mira::platform::e_window_state mira::platform::window_state() { return full ? window_fullscreen : there && !own ? window_in_page : maximized ? window_maximized : window_normal; }

void mira::platform::maximize() {
    if (!there || window_state() != window_normal)
        return;
    normal_rect = window_rect();
    maximized = true;
    put(whole_page());
}

void mira::platform::fullscreen() {
    if (there && !full)
        miraui_fullscreen(self, true); // miraui_fullscreen_is() hears when it is. a browser only does it right after a click or a key
}

void mira::platform::restore() {
    if (full)
        miraui_fullscreen(self, false);
    else if (std::exchange(maximized, false))
        put(on_page(normal_rect));
}

void mira::platform::minimize() {}

void mira::platform::focus() {
    if (hidden())
        show();
    else if (there)
        miraui_focus(self);
}

void mira::platform::set_shown(bool shown) {
    if (there)
        miraui_show(self, shown);
}

void mira::platform::attention() {}
void mira::platform::bring_to_top() {}
void* mira::platform::native_window() { return there ? webgl::context : nullptr; }

static std::string in_css(t_rgba color) {
    char out[10];
    snprintf(out, sizeof(out), "#%02x%02x%02x%02x", color & 0xFF, color >> 8 & 0xFF, color >> 16 & 0xFF, color >> 24);
    return out;
}

void mira::platform::show_preview(const t_preview& preview) {
    if (there)
        miraui_preview(self, preview.rect.min.x, preview.rect.min.y, preview.rect.width(), preview.rect.height(), preview.border_size, preview.rounding, in_css(preview.fill).c_str(), in_css(preview.border).c_str(), preview.opacity);
}

void mira::platform::set_cursor(ui::e_cursor cursor) {
    const char* const names[] = { "default", "text", "ew-resize", "ns-resize", "nwse-resize", "nesw-resize", "pointer" };
    static_assert(std::size(names) == ui::cursor_count);
    if (there)
        miraui_set_cursor(self, names[cursor]);
}

bool mira::platform::blur_supported() { return can_blur; }
void mira::platform::set_blur(bool enabled) { blur = enabled; }

// what's typed and copied

void mira::platform::set_text_input(const t_rect* cursor) {
    if (!there || (cursor ? takes_text && text_cursor == *cursor : !takes_text))
        return;
    takes_text = cursor != nullptr;
    text_cursor = cursor ? *cursor : t_rect();
    miraui_take_text(self, takes_text, text_cursor.min.x, text_cursor.min.y, text_cursor.width(), text_cursor.height());
}

void mira::platform::end_composition() {
    if (there)
        miraui_drop_composition(self);
}

std::string mira::platform::clipboard() { return in_clipboard; }

void mira::platform::set_clipboard(const std::string& text) {
    in_clipboard = text;
    given::offscreen = { .text = true };
    if (there)
        miraui_copy(self, text.c_str());
}

static std::string selected_text; // the system has no place for it, but in the app the middle button types it
std::string mira::platform::selected() { return selected_text; }
void mira::platform::set_selected(const std::string& text) { selected_text = text; }

// on a keyboard like the american one, a browser doesn't say which one it is. the keys' codes are windows'
static constexpr struct { int key; char plain, with_shift; } signs[] = { { 0xBA, ';', ':' }, { 0xBB, '=', '+' }, { 0xBC, ',', '<' }, { 0xBD, '-', '_' }, { 0xBE, '.', '>' }, { 0xBF, '/', '?' }, { 0xC0, '`', '~' },
    { 0xDB, '[', '{' }, { 0xDC, '\\', '|' }, { 0xDD, ']', '}' }, { 0xDE, '\'', '"' }, { '1', '1', '!' }, { '2', '2', '@' }, { '3', '3', '#' }, { '4', '4', '$' }, { '5', '5', '%' }, { '6', '6', '^' }, { '7', '7', '&' },
    { '8', '8', '*' }, { '9', '9', '(' }, { '0', '0', ')' } };

int mira::platform::key_with(unsigned int sign, bool* shift) {
    *shift = false;
    if (sign >= 'a' && sign <= 'z')
        return (int)sign - 'a' + 'A';
    for (const auto& one : signs)
        if (sign == (unsigned int)one.plain || sign == (unsigned int)one.with_shift) {
            *shift = sign != (unsigned int)one.plain;
            return one.key;
        }
    return 0;
}

unsigned int mira::platform::sign_on(int key) {
    if (key >= 'A' && key <= 'Z')
        return (unsigned int)key - 'A' + 'a';
    for (const auto& one : signs)
        if (one.key == key)
            return (unsigned int)one.plain;
    return 0;
}

const mira::platform::t_preferences& mira::platform::preferences() { return wishes; }
void mira::platform::describe(const accessibility::t_tree&, const accessibility::t_tree&) {}

void mira::platform::announce(const char* text, bool now) {
    if (there)
        miraui_announce(text, now);
}

static const ui::t_kept kept(ui::of_window, self, window_pos, window_size, own, normal_rect, maximized, full, fitting_scale, blurred, takes_text, text_cursor);
