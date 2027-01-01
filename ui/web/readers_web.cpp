#include "../ui.h"
#include "page.h"
#include "ui_web.h"
#include <emscripten.h>
#include <algorithm>
#include <charconv>

// what's in a window, for screen readers: the page has an element for each thing in it, in the same place, that nobody sees. a page can't find
// out whether there's a reader, so they're always there. where the keyboard is and what it does is told right away, and everything else a few
// times a second, or a meter that moves all the time would keep the browser busy with it. 1000 things take half a millisecond each time

using namespace mira;
using namespace mira::accessibility;

namespace {
    struct t_element {
        t_id id = 0, inside = 0, after = 0; // the one it's in, where 0 is the window, and the one in front of it in there
        int node = -1;    // in the tree. a table's names of its columns are in a row that isn't there
        size_t about = 0; // a hash of what was written about it
        t_rect rect;      // in the one it's in
        bool stays = false;
    };
}

static std::vector<t_element> elements; // what the page has of the window, by their ids
static size_t window_about = 0;
static double told_at = -FLT_MAX;       // in milliseconds
static double took = 0.0;
static bool told_all = false;           // at rest, nothing new comes until something moves
static double wanted_at = -FLT_MAX;     // when a reader put the keyboard somewhere
static t_id keyboard = 0;               // the one it was on
static t_id typed_in = 0;               // that one when it's typed into, its text field has what's around the cursor then
static t_id picked = 0;                 // in the list under it
static size_t typed = 0;                // a hash of what its text field got
static int typed_from = 0;              // where that begins in its text, in bytes

static std::vector<t_element> made; // these ones, in their order
static std::vector<t_id> last_in;   // for each node what came last into it
static std::string about;           // what's written about one: a text, then what its attributes are called and what they are, by turns
static constexpr char split = '\x1f';

static bool has(const t_node& node, unsigned int state) { return (node.state & state) != 0; }

static void write(std::string_view text) {
    for (const char c : text)
        about += c == split ? ' ' : c;
}

static void write(const char* attribute, std::string_view value) {
    about.append(1, split).append(attribute).append(1, split);
    write(value);
}

static void write_number(const char* attribute, float value) {
    char text[64];
    write(attribute, std::string_view(text, (size_t)(std::to_chars(text, text + sizeof(text), value).ptr - text)));
}

static void write_bool(const char* attribute, bool value) { write(attribute, value ? "true" : "false"); }

static bool holds(e_role role) { // readers don't look into the others. what's in those comes after them
    switch (role) {
    case e_role::window: case e_role::group: case e_role::list: case e_role::row: case e_role::choices: case e_role::tabs: case e_role::menu: case e_role::dialog: case e_role::message:
    case e_role::table: case e_role::table_row: case e_role::cell: case e_role::tree: case e_role::tree_row: case e_role::heading: case e_role::link:
        return true;
    default:
        return false;
    }
}

static int first_in(const t_tree& tree, const t_node& node) { // without what's in its name already
    int i = node.first;
    while (i >= 0 && has(tree.nodes[i], state_repeats))
        i = tree.nodes[i].next;
    return i;
}

static const char* role_of(const t_tree& tree, const t_node& node) {
    switch (node.role) {
    case e_role::window: case e_role::group: return "group";
    case e_role::text: return nullptr;
    case e_role::image: case e_role::plot: return "img";
    case e_role::button: case e_role::color: return "button";
    case e_role::checkbox: return "checkbox";
    case e_role::toggle: return "switch";
    case e_role::slider: return "slider";
    case e_role::number: return "spinbutton";
    case e_role::text_box: return "textbox";
    case e_role::progress: return "progressbar";
    case e_role::combo: return "combobox";
    case e_role::list: return first_in(tree, node) >= 0 && tree.nodes[first_in(tree, node)].role == e_role::option ? "listbox" : "list";
    case e_role::option: return "option";
    case e_role::row: return "listitem";
    case e_role::choices: return "radiogroup";
    case e_role::choice: return "radio";
    case e_role::tabs: return "tablist";
    case e_role::tab: return "tab";
    case e_role::menu: return "menu";
    case e_role::menu_item: return has(node, state_checkable) ? "menuitemcheckbox" : "menuitem";
    case e_role::dialog: return "dialog";
    case e_role::message: return "status";
    case e_role::heading: return "heading";
    case e_role::link: return "link";
    case e_role::table: return "grid";
    case e_role::column: return "columnheader";
    case e_role::table_row: return "row";
    case e_role::cell: return "gridcell";
    case e_role::tree: return "tree";
    case e_role::tree_row: return "treeitem";
    }
    return nullptr;
}

static std::string_view beginning(const std::string& text) { // of a long one. once it has the keyboard it's the part around the cursor
    size_t end = 4000;
    if (text.size() <= end)
        return text;
    while ((text[end] & 0xC0) == 0x80)
        end--;
    return std::string_view(text).substr(0, end);
}

static void write_help(const t_node& node, bool value) { // value: that has no other place, like a color
    if (node.role == e_role::cell || node.role == e_role::column) // that's its column, or how it's sorted
        return;
    std::string help = value ? node.value : "";
    if (!node.help.empty() && node.help != node.name)
        help.append(help.empty() ? "" : ", ").append(node.help);
    if (!help.empty())
        write("title", help);
}

static size_t write_about(const t_tree& tree, const t_node& node) { // returns a hash of it
    about.clear();
    const e_role role = node.role;
    const bool leaf = !holds(role) || first_in(tree, node) < 0;
    const bool text = role == e_role::text || role == e_role::row || role == e_role::cell, title = role == e_role::heading || role == e_role::link || role == e_role::column; // what they're called is what's in them
    const bool ranges = has_range(node), is_value = ranges || has_text(node) || role == e_role::combo || role == e_role::progress;
    if (leaf && (text || title))
        write(node.name);
    else if (role == e_role::combo || (has_text(node) && node.id != typed_in))
        write(beginning(node.value));
    if (const char* const name = role_of(tree, node))
        write("role", name);
    if (!text && !(title && leaf) && !node.name.empty())
        write("aria-label", node.name);
    write_help(node, !is_value);

    if (ranges) {
        const float part = (node.max - node.min) / 100.f;
        write_number("aria-valuenow", role == e_role::progress ? node.min + roundf((node.amount - node.min) / part) * part : node.amount); // it may be another one in every frame
        write_number("aria-valuemin", node.min);
        write_number("aria-valuemax", node.max);
    }
    if (ranges && !node.value.empty())
        write("aria-valuetext", node.value);
    if (can_toggle(node))
        write_bool("aria-checked", has(node, state_on));
    if (role == e_role::choice)
        write_bool("aria-checked", has(node, state_picked));
    else if (can_be_picked(role))
        write_bool("aria-selected", has(node, state_picked));
    if (has(node, state_opens))
        write_bool("aria-expanded", has(node, state_open));
    if (role == e_role::combo || role == e_role::color || (role == e_role::menu_item && has(node, state_opens)))
        write("aria-haspopup", role == e_role::combo ? "listbox" : role == e_role::color ? "dialog" : "menu");
    if (has(node, state_disabled))
        write_bool("aria-disabled", true);
    if (has(node, state_read_only))
        write_bool("aria-readonly", true);
    if (has_text(node))
        write_bool("aria-multiline", has(node, state_lines));
    if (has(node, state_many))
        write_bool("aria-multiselectable", true);
    if (role == e_role::dialog)
        write_bool("aria-modal", true);
    if (role == e_role::message) // it was announced
        write("aria-live", "off");
    if (role == e_role::heading && node.position > 0)
        write_number("aria-level", (float)node.position);
    if (role == e_role::tree_row)
        write_number("aria-level", (float)larger(node.depth, 1));
    if (role == e_role::column && !node.value.empty())
        write("aria-sort", node.value == words.descending ? "descending" : "ascending");

    // in a list that isn't all there
    if (role == e_role::table) {
        write_number("aria-rowcount", (float)(node.count + 1)); // with the names of the columns
        write_number("aria-colcount", (float)columns_of(tree, node));
    }
    else if (role == e_role::table_row && node.position > 0)
        write_number("aria-rowindex", (float)(node.position + 1));
    else if (role != e_role::heading && node.position > 0 && node.count > 0) {
        write_number("aria-posinset", (float)node.position);
        write_number("aria-setsize", (float)node.count);
    }

    if (has(node, state_focusable | state_focused)) // tab only goes from one to the next by this where a reader looked at something else in between
        write("tabindex", "0");
    else if (has_text(node))
        write("tabindex", "-1");
    return std::hash<std::string>()(about);
}

static t_element* find(t_id id) {
    const auto at = std::lower_bound(elements.begin(), elements.end(), id, [](const t_element& one, t_id id) { return one.id < id; });
    return at != elements.end() && at->id == id ? &*at : nullptr;
}

static void add(t_id id, int node, t_id inside, t_id* last, t_rect rect, t_vec2 corner) {
    rect.move(t_vec2(0.f, 0.f) - corner);
    made.push_back({ .id = id, .inside = inside, .after = *last, .node = node, .rect = rect });
    *last = id;
}

static void tell(const t_tree& tree) { // what came, went or changed
    ui::t_state* const window = mira_web::current_window();
    if (const size_t now = write_about(tree, tree.nodes[0]); now != std::exchange(window_about, now))
        miraui_describe(window, 0, 0, 0, about.c_str());

    made.clear();
    last_in.assign((size_t)tree.count, 0);
    int table = -1;      // the last one
    t_id columns = 0, last_column = 0; // the row with the names of its columns
    for (int i = 1; i < tree.count; i++) {
        const t_node& node = tree.nodes[i];
        if (has(node, state_repeats))
            continue;
        int in = node.parent;
        while (!holds(tree.nodes[in].role))
            in = tree.nodes[in].parent;
        const t_node& around = tree.nodes[in];
        const t_id inside = in == 0 ? 0 : around.id;
        if (node.role != e_role::column || around.role != e_role::table) {
            add(node.id, i, inside, &last_in[in], node.rect, around.rect.min);
            continue;
        }
        if (std::exchange(table, in) != in) {
            columns = hash_of(1, around.id);
            last_column = 0;
            add(columns, -1, inside, &last_in[in], t_rect(around.rect.min.x, node.rect.min.y, around.rect.max.x, node.rect.max.y), around.rect.min);
        }
        add(node.id, i, columns, &last_column, node.rect, t_vec2(around.rect.min.x, node.rect.min.y));
    }

    for (t_element& one : elements)
        one.stays = false;
    for (const t_element& one : made)
        if (t_element* const old = find(one.id))
            old->stays = true;
    for (const t_element& one : elements)
        if (!one.stays)
            miraui_forget(window, one.id);
    for (t_element& one : made) {
        if (one.node >= 0)
            one.about = write_about(tree, tree.nodes[one.node]);
        else {
            about.clear();
            write("role", "row");
            write("aria-rowindex", "1");
        }
        const t_element* const old = find(one.id);
        if (!old || old->inside != one.inside || old->after != one.after || old->about != one.about)
            miraui_describe(window, one.id, one.inside, one.after, about.c_str());
        if (one.node >= 0 && tree.nodes[one.node].cursor >= 0)
            one.rect = t_rect(); // it's where its cursor is, see platform::set_text_input()
        else if (!old || old->rect.min != one.rect.min || old->rect.max != one.rect.max)
            miraui_describe_place(window, one.id, one.rect.min.x, one.rect.min.y, one.rect.width(), one.rect.height());
    }
    std::sort(made.begin(), made.end(), [](const t_element& a, const t_element& b) { return a.id < b.id; });
    std::swap(elements, made);
}

static std::pair<int, int> part_around(const std::string& text, int cursor) { // of a long one. it's another one only now and then while the cursor moves
    constexpr int block = 4000;
    const auto letter = [&text](int at) {
        at = clamp(at, 0, (int)text.size());
        while (at > 0 && at < (int)text.size() && (text[at] & 0xC0) == 0x80)
            at--;
        return at;
    };
    return { letter((cursor / block - 1) * block), letter((cursor / block + 2) * block) };
}

static void tell_one(const t_tree& tree, const t_node& node) {
    const size_t now = write_about(tree, node);
    if (t_element* const one = find(node.id); one && now != std::exchange(one->about, now))
        miraui_describe(mira_web::current_window(), one->id, one->inside, one->after, about.c_str());
}

static void tell_typed(const t_tree& tree, const t_node& box, const t_node* row) { // what's in the text box that's typed into, where the cursor is, and what's picked in a list under it
    const auto [from, to] = part_around(box.value, box.cursor);
    const int cursor = box.cursor - from, anchor = clamp(box.anchor - from, 0, to - from);
    about.assign(box.value, (size_t)from, (size_t)(to - from));
    const size_t now = hash_of(cursor, hash_of(anchor, hash_of(row ? row->id : 0, std::hash<std::string>()(about))));
    if (now == std::exchange(typed, now) && typed_in == box.id)
        return;
    typed_in = box.id;
    typed_from = from;
    miraui_types_in(mira_web::current_window(), box.id, about.c_str(), anchor, cursor, row ? tree.nodes[row->parent].id : 0, row ? row->id : 0);
}

void mira_web::forget_typed() { typed = 0; }

void mira::platform::describe(const t_tree&, const t_tree& now) {
    if (!on_screen())
        return;
    ui::t_state* const window = mira_web::current_window();
    const t_node* const at = now.focused(), * const row = suggested(now);
    const t_id id = at ? at->id : 0, row_id = row ? row->id : 0;
    const bool into = at && at->cursor >= 0, moved = id != keyboard || into != (typed_in != 0);
    const double time = emscripten_get_now();
    if (moved && std::exchange(typed_in, 0))
        miraui_types_in(window, 0, nullptr, 0, 0, 0, 0);
    const bool rests = ui::idle();
    if (moved || row_id != picked || time - told_at > larger(rests && told_all ? 2000.0 : 200.0, took * 50.0)) {
        tell(now);
        told_at = time;
        took = emscripten_get_now() - time;
        told_all = rests;
    }
    else if (at)
        tell_one(now, *at);
    if (into)
        tell_typed(now, *at, row);
    if (moved)
        miraui_keyboard_on(window, find(id) ? id : 0);
    if (moved || time - wanted_at > 500.0) // it stays where a reader put it until the app has it there
        miraui_place_keyboard(window);
    keyboard = id;
    picked = row_id;
}

void mira::platform::announce(const char* text, bool now) {
    if (on_screen())
        miraui_announce(text, now);
}

// what readers do, called by page.js

enum { pressed, focused, more, less };

extern "C" EMSCRIPTEN_KEEPALIVE void miraui_used(ui::t_state* window, t_id id, int how) {
    const ui::meanwhile in(window);
    windows::happened();
    const t_node* const node = tree().find(id);
    if (!node)
        return;
    if (how == focused || (how == pressed && has_text(*node))) {
        perform({ .what = e_action::focus, .id = id });
        wanted_at = emscripten_get_now();
    }
    else if (how == pressed) {
        const bool opens = has(*node, state_opens) && !can_toggle(*node) && !can_press(*node) && (node->role != e_role::tree_row || has(*node, state_picked));
        perform({ .what = !opens ? e_action::press : has(*node, state_open) ? e_action::close : e_action::open, .id = id });
    }
    else if (has_range(*node))
        perform({ .what = e_action::set_number, .id = id, .number = clamp(node->amount + (how == more ? node->step : -node->step), node->min, node->max) });
}

extern "C" EMSCRIPTEN_KEEPALIVE void miraui_selected(ui::t_state* window, int from, int to) { // in the text box that's typed into, in bytes of what its text field has
    const ui::meanwhile in(window);
    windows::happened();
    perform({ .what = e_action::select, .id = keyboard, .from = typed_from + from, .to = typed_from + to });
}

extern "C" EMSCRIPTEN_KEEPALIVE void miraui_given_text(ui::t_state* window, t_id id, const char* text) { // to another one
    const ui::meanwhile in(window);
    windows::happened();
    if (const t_node* const node = tree().find(id); node && has_text(*node) && beginning(node->value).size() == node->value.size()) // it had all of it
        perform({ .what = e_action::set_text, .id = id, .text = text });
}

static const ui::t_kept kept(ui::of_window, elements, window_about, told_at, took, told_all, wanted_at, keyboard, typed_in, picked, typed, typed_from);
