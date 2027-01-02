#include "press.h"

using namespace mira;

// every sigil has rings in it, and in every ring is another sigil that has rings in it. it falls through them without an end,
// and the camera is always measured in the one it's in, so it never runs out of digits. they're grown when they come into view
// and forgotten when they leave it, and since one comes from the number of the one around it, all of them are still there on the way back

namespace {
	struct t_node {
		uint32_t seed = 0;
		demo::t_sigil sigil;
		bool grown = false;
		double born = 0.0, seen = 0.0;
		t_node* parent = nullptr;
		int in_portal = 0; // of the parent
		std::vector<std::unique_ptr<t_node>> inside;
	};
}
static struct {
	std::unique_ptr<t_node> top;
	t_node* here = nullptr;
	t_vec2 middle;        // what's in the middle of the window, in the units of the sigil it's in
	float size = 1.f;     // pixels a unit
	int target = 0, depth = 0;
	float speed = 0.35f, wanted = 0.35f;
	bool held = false;
	t_vec2 mouse, pressed; // where the button went down
	bool pulled = false;
	double fallen = 0.0;  // how often it got twice as large
	uint32_t from = 0;    // the number of the first one
	int to_grow = 0;      // how many more in this frame
	int drawn = 0;
	std::string told[2];
	int told_depth = -1;
	double next_told = -1.0;
} fall;
static const ui::t_kept kept(fall);

static void grow(t_node& node) {
	if (node.grown)
		return;
	demo::grow_sigil(node.sigil, node.seed, true);
	node.inside.resize(node.sigil.portals.size());
	node.born = demo::now();
	node.grown = true;
}

static t_node& inside(t_node& node, int portal) {
	std::unique_ptr<t_node>& child = node.inside[portal];
	if (!child) {
		child = std::make_unique<t_node>();
		child->seed = demo::mix(node.seed, portal + 1);
		child->parent = &node, child->in_portal = portal;
	}
	return *child;
}

static int any_portal(const t_node& node) { // the large ones more often
	float all = 0.f;
	for (const auto& portal : node.sigil.portals)
		all += portal.radius * portal.radius;
	float at = demo::roll() * all;
	for (int i = 0; i < (int)node.sigil.portals.size(); i++)
		if ((at -= node.sigil.portals[i].radius * node.sigil.portals[i].radius) <= 0.f)
			return i;
	return 0;
}

static void begin(uint32_t seed, const t_rect& sheet) {
	fall.top = std::make_unique<t_node>();
	fall.top->seed = seed;
	fall.here = fall.top.get();
	grow(*fall.here);
	fall.middle = {}, fall.size = smaller(sheet.width(), sheet.height()) / 1150.f;
	fall.depth = 0, fall.fallen = 0.0, fall.from = seed;
	fall.target = any_portal(*fall.here);
}

static void enter(int portal) { // the camera is in the one inside from here on
	const demo::t_sigil::t_portal through = fall.here->sigil.portals[portal];
	fall.here = &inside(*fall.here, portal);
	grow(*fall.here);
	fall.size *= through.inside;
	fall.middle = (fall.middle - through.pos) * (1.f / through.inside);
	fall.target = any_portal(*fall.here);
	fall.depth++;
	int above = 0;
	for (const t_node* node = fall.here; node->parent; node = node->parent)
		above++;
	if (above > 4) { // the top one is far behind
		t_node* child = fall.here;
		while (child->parent->parent)
			child = child->parent;
		std::unique_ptr<t_node> kept_one = std::move(child->parent->inside[child->in_portal]);
		kept_one->parent = nullptr;
		fall.top = std::move(kept_one);
	}
}

static void leave() {
	if (!fall.here->parent) { // it always was in something
		auto around = std::make_unique<t_node>();
		around->seed = demo::mix(fall.here->seed, 0xabc);
		grow(*around);
		around->born = -1000.0;
		int largest = 0;
		for (int i = 0; i < (int)around->sigil.portals.size(); i++)
			if (around->sigil.portals[i].radius > around->sigil.portals[largest].radius)
				largest = i;
		fall.here->parent = around.get(), fall.here->in_portal = largest;
		around->inside[largest] = std::move(fall.top);
		fall.top = std::move(around);
	}
	const int portal = fall.here->in_portal;
	fall.here = fall.here->parent;
	const demo::t_sigil::t_portal through = fall.here->sigil.portals[portal];
	fall.middle = through.pos + fall.middle * through.inside;
	fall.size /= through.inside;
	fall.target = portal;
	fall.depth--;
}

static void move(const t_rect& sheet, float step) {
	const float speed = fall.held ? 0.f : fall.speed, wide = sqrtf(length_squared(sheet.size()));
	fall.speed += (fall.wanted - fall.speed) * (1.f - expf(-1.6f * step));
	fall.size *= expf(speed * step);
	fall.fallen += speed * step / 0.6931472f;
	const float eases = 1.f - expf(-1.1f * step);
	if (speed > 0.f)
		fall.middle = fall.middle + (fall.here->sigil.portals[fall.target].pos - fall.middle) * eases;
	else if (speed < 0.f)
		fall.middle = fall.middle - fall.middle * (eases * 0.5f);
	if (fall.here->sigil.portals[fall.target].radius * fall.size > 0.62f * wide)
		enter(fall.target);
	else if (500.f * fall.size < 0.28f * smaller(sheet.width(), sheet.height()))
		leave();
}

static void forget(t_node& node) { // what wasn't seen for a while
	for (auto& child : node.inside)
		if (child) {
			forget(*child);
			bool around = false;
			for (const t_node* here = fall.here; here && !around; here = here->parent)
				around = here == child.get();
			if (!around && demo::now() - child->seen > 3.0)
				child.reset();
		}
}

static void draw(t_node& node, const t_vec2& at, float size, float circle, int level, const t_vec2& mouse, float reach, const t_rect& sheet) {
	node.seen = demo::now();
	if (!node.grown) {
		if (fall.to_grow <= 0)
			return;
		fall.to_grow--;
		grow(node);
	}
	const bool inverted = level & 1;
	t_drawlist* const drawlist = core::drawlist();
	if (level < 7)
		for (int i = 0; i < (int)node.sigil.portals.size(); i++) {
			const demo::t_sigil::t_portal& portal = node.sigil.portals[i];
			const float radius = portal.radius * size;
			const t_vec2 center = at + portal.pos * size;
			if (radius < 2.5f || center.x + radius < sheet.min.x || center.x - radius > sheet.max.x || center.y + radius < sheet.min.y || center.y - radius > sheet.max.y)
				continue;
			if (circle > 0.f && length_squared(center - at) > circle * circle)
				continue;
			drawlist->fill_circle(center, radius, demo::on_plate(inverted ? 0.f : 1.f));
			if (radius > 12.f * style::scale)
				draw(inside(node, i), center, size * portal.inside, radius * 0.985f, level + 1, mouse, reach, sheet);
		}
	demo::draw_sigil(drawlist, node.sigil, { .at = at, .size = size, .age = demo::age_of(node.born), .mouse = mouse, .reach = reach, .smear = &demo::press.smear, .inverted = inverted, .circle = circle });
	fall.drawn++;
}

void demo::abyss(const t_rect& sheet) {
	const float scale = style::scale;
	if (!fall.top || fall.from != press.seed)
		begin(press.seed, sheet);
	const t_id id = core::id("##abyss");
	core::set_cursor(sheet.min);
	core::layout(sheet.size());
	const bool visible = core::add(sheet, id, core::item_no_focus);
	accessibility::item(accessibility::e_role::image, "The abyss", { .help = "The wheel makes it fall faster, or rise. A click picks the ring it goes through" });
	if (!visible)
		return;
	bool hovered = false, held = false;
	const bool clicked = core::button(sheet, id, &hovered, &held, core::item_no_focus);
	const t_vec2 mouse = input::mouse_pos();
	if (!core::trial) {
		if (core::activated(id))
			fall.pressed = mouse, fall.pulled = false;
		press.smear.move(sheet, step());
		if (held) {
			fall.pulled |= length_squared(mouse - fall.pressed) > 36.f * scale * scale;
			if (fall.pulled && length_squared(mouse - fall.mouse) > 0.f)
				press.smear.push(fall.mouse, mouse, step());
		}
		fall.mouse = mouse;
		if (hovered && input::wheel() != 0.f)
			fall.wanted = clamp(fall.wanted + input::wheel() * 0.2f, -1.6f, 2.2f), fall.held = false;
		if (input::shortcut("Space"))
			fall.held = !fall.held;
		if (clicked && !fall.pulled) { // the ring that's clicked, or the next one to it
			const t_vec2 at = (mouse - sheet.center()) * (1.f / fall.size) + fall.middle;
			float closest = FLT_MAX;
			for (int i = 0; i < (int)fall.here->sigil.portals.size(); i++) {
				const t_sigil::t_portal& portal = fall.here->sigil.portals[i];
				if (const float away = sqrtf(length_squared(portal.pos - at)) / portal.radius; away < closest)
					closest = away, fall.target = i;
			}
			fall.wanted = larger(fall.wanted, 0.8f), fall.held = false;
			if (accessibility::less_motion) { // it's there at once
				fall.fallen -= log2(fall.here->sigil.portals[fall.target].inside);
				enter(fall.target);
				fall.middle = {}, fall.size = smaller(sheet.width(), sheet.height()) / 1150.f;
			}
		}
		move(sheet, step());
		fall.to_grow = 2;
	}
	if (hovered)
		ui::cursor = ui::cursor_hand;
	const float reach = animations::set(animations::key("reach"), hovered && !accessibility::less_motion ? press.reach * scale : 0.f, 3.f);

	// from the one around it when that still shows. every level down turns ink into paper
	t_node* from = fall.here;
	t_vec2 at = sheet.center() - fall.middle * fall.size;
	float size = fall.size;
	int level = fall.depth;
	if (from->parent) {
		const t_sigil::t_portal& through = from->parent->sigil.portals[from->in_portal];
		if (through.radius * size / through.inside < sqrtf(length_squared(sheet.size())) * 0.9f) {
			size /= through.inside;
			at = at - through.pos * size;
			from = from->parent, level--;
		}
	}
	const t_rect inked = plate(sheet, level & 1);
	fall.drawn = 0;
	draw(*from, at, size, 0.f, level & 1, mouse, reach, sheet);
	t_ink ink = press.ink;
	ink.fallen = (float)(fall.fallen - floor(fall.fallen / 64.0) * 64.0) + 0.001f;
	print(inked, ink, true);
	if (!core::trial && fall.fallen > 0.0 && ((int)(now() * 2.0) & 1))
		forget(*fall.top);
	if (!fall.held || press.smear.wet())
		moves();

	// what the sheet says about itself, on a label
	if (!core::trial && (fall.told_depth != fall.depth || now() >= fall.next_told || fall.next_told > now() + 1.0)) {
		fall.next_told = now() + 0.1, fall.told_depth = fall.depth;
		char text[64];
		snprintf(text, sizeof(text), "Depth %d", fall.depth);
		fall.told[0] = text;
		snprintf(text, sizeof(text), "x10^%.1f, %d sigils", fall.fallen * 0.30103, fall.drawn);
		fall.told[1] = text;
	}
	const float speed = fall.held ? 0.f : fall.speed;
	const char* const way = speed > 0.02f ? "Falling" : speed < -0.02f ? "Rising" : "Held";
	const float tall = 126.f * scale, wide = 330.f * scale;
	begin_panel("The fall", t_rect(sheet.min.x, sheet.max.y - tall, sheet.min.x + wide, sheet.max.y));
	layout::row({ layout::grow(), layout::fixed(96.f) },
		[&] { heading(fall.told[0].c_str(), 26.f); },
		[&] {
			if (widgets::button(fall.held ? "Go on" : way, t_vec2(core::room().x, 0.f)))
				fall.held = !fall.held;
			accessibility::name("Hold or go on");
		});
	widgets::text(fall.told[1].c_str());
	faint("The wheel falls faster or rises, a click picks the next ring, space holds it.");
	end_panel();
}
