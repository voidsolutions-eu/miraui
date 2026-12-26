#include "cards.h"
#include <ui/ui.h>
#include <ui/sorting.h>
#include <algorithm>
#include <random>

// colors on cards that are looked for, sorted, dragged to another place and laid out in another way. that they go there instead of just
// being somewhere else is layout::glides() around each of them, nothing here knows where they were

using namespace celosia;

struct t_card {
	std::string name;
	float hue; // 0 to 1
};
static std::vector<t_card> cards = {
	{ "Lagoon", 0.52f }, { "Ember", 0.04f }, { "Moss", 0.29f }, { "Plum", 0.81f }, { "Honey", 0.12f }, { "Iris", 0.70f }, { "Rose", 0.93f }, { "Mint", 0.43f },
	{ "Dusk", 0.75f }, { "Coral", 0.00f }, { "Frost", 0.57f }, { "Lime", 0.21f }, { "Denim", 0.62f }, { "Sage", 0.36f }, { "Orchid", 0.86f }, { "Teal", 0.48f },
};

struct t_place { int card; }; // what's dragged: one of the cards
static void put(int from, int to) { // in front of the one that's there
	const t_card card = cards[from];
	cards.erase(cards.begin() + from);
	cards.insert(cards.begin() + to - (to > from), card);
}

static void show(const t_card& card, bool small) {
	const widgets::t_custom w = widgets::custom(card.name.c_str(), { .size = { small ? 104.f : 0.f, small ? 32.f : 96.f }, .label = false });
	if (w.pressed) // it's the app's color from now on
		style::general::main_color = t_color::hsv(card.hue, 0.65f, 1.f);
	if (!w.visible)
		return;
	const float rounding = 10.f * style::scale;
	const t_color light = t_color::hsv(card.hue, 0.6f, 1.f), dark = t_color::hsv(fmodf(card.hue + 0.93f, 1.f), 0.8f, 0.75f);
	effects::gradient(w.drawlist, w.frame.min, w.frame.max, light, dark, rounding, 0.8f);
	w.drawlist->rect(w.frame.min, w.frame.max, t_color(1.f, 1.f, 1.f, 0.5f * w.hovered), rounding, 1.5f * style::scale);
	const t_vec2 edge = t_vec2(12.f, 8.f) * style::scale;
	render::text::draw_aligned(w.drawlist, w.frame.min + edge, w.frame.max - edge, small ? t_vec2(0.5f, 0.5f) : t_vec2(0.f, 1.f), t_color(255, 255, 255), card.name.c_str());
}

void cards_page() {
	static const char* const views[] = { "Cards", "Tags" };
	static std::string search;
	static int view = 0;
	window::begin("cards", t_vec2(0.f, 0.f), ui::size);
	render::background();
	render::titlebar();
	render::groupbox::area(t_rect(t_vec2(0.f, style::titlebar::height), ui::size));
	render::groupbox::begin("Colors", "Search them, sort them, drag one somewhere else", render::groupbox::fullscreen);
	layout::row({ layout::grow(), layout::fit(), layout::fit(), layout::fit(), layout::fixed(140.f) },
		[] { widgets::text_box("##search", &search, { .hint = "Search" }); },
		[] { if (widgets::button("By color")) std::sort(cards.begin(), cards.end(), [](const t_card& a, const t_card& b) { return a.hue < b.hue; }); },
		[] { if (widgets::button("By name")) std::sort(cards.begin(), cards.end(), [](const t_card& a, const t_card& b) { return a.name < b.name; }); },
		[] { if (widgets::button("Shuffle")) std::shuffle(cards.begin(), cards.end(), std::random_device()); },
		[] { widgets::segmented("##view", &view, views, 2); });

	std::vector<int> found;
	for (int i = 0; i < (int)cards.size(); i++) {
		std::string plain;
		add_plain(plain, cards[i].name);
		if (has_words(plain, plain_words(search)))
			found.push_back(i);
	}
	int from = -1, to = -1;
	const auto card = [&](int i) {
		layout::glides(cards[found[i]].name.c_str(), [&] {
			show(cards[found[i]], view == 1);
			widgets::drags(t_place{ found[i] });
			if (const auto dropped = widgets::takes<t_place>(widgets::takes_beside))
				from = dropped->card, to = found[i] + dropped.after;
		});
	};
	if (view == 0)
		layout::grid(130.f, (int)found.size(), card);
	else
		layout::flow((int)found.size(), card);
	if (from >= 0)
		put(from, to);
	render::groupbox::end();
	window::end();
}
