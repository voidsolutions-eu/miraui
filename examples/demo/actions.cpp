#include "press.h"
#include "../../ui/sorting.h"

using namespace mira;

// ctrl+k: everything the demo can do in one list, found by typing a part of it

namespace {
	struct t_action { const char* name, * about; void (*run)(); };
}
static t_vec2 middle() { return ui::size * 0.5f; }

static constexpr t_action all[] = {
	{ "Press", "Page", [] { demo::go_to(demo::pages[0]); } },
	{ "Abyss", "Page", [] { demo::go_to(demo::pages[1]); } },
	{ "Dust", "Page", [] { demo::go_to(demo::pages[2]); } },
	{ "Index", "Page", [] { demo::go_to(demo::pages[3]); } },
	{ "Shaders", "Page", [] { demo::go_to(demo::pages[4]); } },
	{ "Look", "Page", [] { demo::go_to(demo::pages[5]); } },
	{ "Cut another sigil", "One of a million", [] { demo::cut_any(); } },
	{ "Print it again", "With fresh ink", [] { demo::go_to(demo::pages[0]); demo::press.rolled = demo::press.time; } },
	{ "Shake the table", "Everything gets inky", [] { demo::shake(middle(), 1.6f); } },
	{ "Paper", "Look", [] { demo::spill(0, middle()); } },
	{ "Ink", "Look", [] { demo::spill(1, middle()); } },
	{ "Phosphor", "Look", [] { demo::spill(2, middle()); } },
	{ "Oxide", "Look", [] { demo::spill(3, middle()); } },
	{ "Glass", "Look", [] { demo::spill(4, middle()); } },
	{ "Take the shaders off", "Whatever wears one", [] { demo::undress(); } },
	{ "From right to left, or back", "The whole window", [] { ui::right_to_left = !ui::right_to_left; } },
	{ "Full screen, or back", "Window", [] { platform::window_state() == platform::window_fullscreen ? platform::restore() : platform::fullscreen(); } },
	{ "Open the tools", "What everything here is made of", [] { tools::open(); } },
	{ "Send me a notification", "From the system", [] { platform::notify("hello", { .title = "The press is dry", .text = "Your sigil is ready. Please don't read it out loud.", .buttons = { "Too late" } }); } },
	{ "Say something nice", "", [] { widgets::toast("You have excellent handwriting", widgets::toast_success); } },
};

static struct { std::string text; int picked = 0; bool opened = false; t_vec2 mouse; t_id told = 0; } asked;
static const ui::t_kept kept(asked);
static t_id popup_id() { return hash("##actions"); }

void demo::open_actions() {
	if (core::trial)
		return;
	asked = {};
	asked.opened = true;
	core::open_popup(popup_id(), true);
}

void demo::actions() {
	if (input::shortcut("Ctrl+K"))
		open_actions();
	if (!popup::is_open(popup_id()))
		return;
	const float scale = style::scale, padding = 14.f * scale;
	if (!popup::begin_centered(popup_id(), t_vec2(padding, padding), smaller(520.f * scale, ui::size.x - 40.f * scale)))
		return;
	accessibility::begin(popup_id(), accessibility::e_role::dialog, "Do anything", {}, accessibility::place_on_top);
	accessibility::extent(core::surface()->rect());

	const bool typed = widgets::text_box("##what", &asked.text, { .hint = "What should happen?", .max_length = 60, .width = -FLT_MIN }).changed;
	accessibility::name("What should happen?");
	const t_id box = core::last.id;
	if (asked.opened)
		core::edit(box), asked.opened = false;
	if (typed)
		asked.picked = 0;

	std::string find, name;
	add_plain(find, asked.text);
	int shown[count(all)], many = 0;
	for (int i = 0; i < count(all); i++) {
		name.clear();
		add_plain(name, all[i].name);
		if (name.find(find) != name.npos)
			shown[many++] = i;
	}
	bool run = false;
	if (core::editing(box)) {
		core::take_keys();
		for (const int key : core::taken_keys())
			if (key == keys::up || key == keys::down)
				asked.picked += key == keys::down ? 1 : -1;
			else if (key == keys::enter)
				run = many > 0;
			else if (key == keys::escape)
				popup::close_current();
	}
	asked.picked = many ? (asked.picked + many) % many : 0;

	const float row = rounded(core::font_size() * 1.75f);
	const t_vec2 mouse = input::mouse_pos();
	core::layout(t_vec2(0.f, 2.f * scale));
	const style::scoped tight(style::general::spacing, t_vec2(0.f, 0.f));
	const t_id list = core::id("##list");
	accessibility::begin(list, accessibility::e_role::list, "What can happen");
	for (int i = 0; i < many; i++) {
		const t_action& action = all[shown[i]];
		const t_rect rect(core::cursor(), core::cursor() + t_vec2(core::room().x, row));
		const t_id id = core::id(action.name);
		core::layout(rect.size());
		const bool visible = core::add(rect, id, core::item_no_focus);
		accessibility::item(accessibility::e_role::option, action.name, { .help = action.about, .state = i == asked.picked ? accessibility::state_picked : 0u, .position = i + 1, .count = many });
		if (i == asked.picked && asked.told != id && !core::trial) // the keyboard stays in the text box, so readers don't know by themselves
			accessibility::announce_item(id), asked.told = id;
		if (!visible)
			continue;
		bool hovered = false, held = false;
		if (core::button(rect, id, &hovered, &held, core::item_no_focus))
			asked.picked = i, run = true;
		if (hovered && (mouse.x != asked.mouse.x || mouse.y != asked.mouse.y)) // one that rests doesn't take over from the keys
			asked.picked = i;
		const float on = animations::set(animations::key("on", id), i == asked.picked ? 1.f : 0.f, 18.f), inset = 10.f * scale;
		if (on > 0.01f)
			core::drawlist()->fill_rect(rect.min, rect.max, style::t_tone(style::tones::text).alpha(0.16f * on), (float)style::general::rounding);
		render::text::draw_aligned(core::drawlist(), rect.min + t_vec2(inset + 4.f * scale * on, 0.f), rect.max, t_vec2(0.f, 0.5f), style::tones::text, action.name);
		render::text::draw_aligned(core::drawlist(), rect.min, rect.max - t_vec2(inset, 0.f), t_vec2(1.f, 0.5f), style::t_tone(style::tones::text).alpha(0.5f), action.about);
	}
	accessibility::end();
	asked.mouse = mouse;
	if (many == 0)
		widgets::text("That one isn't in here yet");
	if (run)
		popup::close_current();
	accessibility::end();
	popup::end();
	if (run && !core::trial)
		all[shown[asked.picked]].run();
}
