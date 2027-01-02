#include "press.h"
#include "shader_text.h"
#include <ui/testing/testing.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <thread>

using namespace mira;
using testing::check;

static std::string without_returns(std::string text) { // git may write files with \r\n on windows
	std::erase(text, '\r');
	return text;
}

int main() {
	if (!testing::start({ 1240.f, 780.f }))
		return 1;
	{ // all of a sigil comes from the number alone
		check(demo::name_of(1) == "Ythirax the Sharp" && demo::seed_of("Mira") == demo::seed_of("mira") && demo::seed_of("77777") == 77777, "a word or a number is always the same sigil");
		demo::t_sigil one, again;
		bool fine = true;
		for (uint32_t seed = 1; seed <= (uint32_t)demo::sigil_count; seed += 9973) {
			demo::grow_sigil(one, seed, seed & 1);
			fine &= !one.strokes.empty() && one.done > 0.f && one.done < 20.f && one.portals.empty() == !(seed & 1);
			for (const auto& stroke : one.strokes)
				fine &= stroke.count >= 2 && stroke.first >= 0 && stroke.first + stroke.count <= (int)one.points.size();
			for (const auto& point : one.points)
				fine &= fabsf(point.pos.x) < 3000.f && fabsf(point.pos.y) < 3000.f && point.left >= 0.f && point.right >= 0.f;
		}
		check(fine, "every number grows something");
		demo::grow_sigil(one, 77777), demo::grow_sigil(again, 77777);
		check(one.points.size() == again.points.size() && one.points.back().pos.x == again.points.back().pos.x, "and the same thing again");
	}
	{ // what the page Shaders shows is what's really compiled
		const std::filesystem::path folder = std::filesystem::path(__FILE__).parent_path() / "shaders";
		const std::pair<const char*, std::string_view> all[] = {
			{ "cells", demo::shader_text::cells }, { "fire", demo::shader_text::fire }, { "foil", demo::shader_text::foil },
			{ "hole", demo::shader_text::hole }, { "horizon", demo::shader_text::horizon }, { "rain", demo::shader_text::rain }, { "sheet", demo::shader_text::sheet }, { "silk", demo::shader_text::silk },
		};
		for (const auto& [name, text] : all) {
			std::ifstream file(folder / (std::string(name) + ".hlsl"), std::ios::binary);
			const std::string code((std::istreambuf_iterator<char>(file)), {});
			check(code.empty() || without_returns(code) == without_returns(std::string(text)), "shader_text.cpp has the shaders as they are, if not run cmake -P ui/resources/embed_resources.cmake");
		}
	}

	testing::t_app app(demo::window);
	app.use([] {
		demo::looks();
		demo::images();
		accessibility::reduced_motion = accessibility::on;
	});
	app.frames(3);
	check(app.has("No. 1") && app.has("Ythirax the Sharp"), "it opens with the first sigil");
	app.fill("A word or a number", "merope");
	app.use([] { check(demo::press.name == "merope" && demo::press.seed == demo::seed_of("merope"), "a word becomes one"); });
	app.fill("A word or a number", "42");
	check(app.has("No. 42"), "and so does a number");
	app.click("Another");
	check(!app.has("No. 42"), "another one is cut");
	check(app.disabled("Print") && app.disabled("Clean"), "no roller for who wants less motion, and nothing to clean yet");
	std::string name;
	app.use([&] { name = demo::press.name; });
	app.click(name.c_str());
	check(!app.disabled("Clean"), "a click on the sheet stamps it");
	app.click("Clean");
	check(app.settle(), "and nothing moves then");

	const auto open = [&](const char* page) { return app.click({ page, accessibility::e_role::tab }) && app.on({ page, accessibility::e_role::tab }); }; // some of the names are on the pages too
	for (const char* const page : demo::pages)
		check(open(page), "each tab opens its page");

	open("Index");
#ifdef NDEBUG // a million names are read a bit in each frame, that takes minutes in a debug build
	app.fill("Find a sigil", "joraevane the unpaid");
	for (int i = 0; i < 1000 && app.has("Ythirax the Sharp"); i++) {
		app.frames(5);
		std::this_thread::sleep_for(std::chrono::milliseconds(1)); // another thread searches them
	}
#endif
	app.click("Joraevane the Unpaid");
	app.click("Put it on the press");
	check(app.on({ "Press", accessibility::e_role::tab }) && app.has("No. 2"), "a sigil from the list goes on the press");

	app.press("Ctrl+K");
	app.press("Down");
	app.use([] { check(accessibility::announced.find("Abyss") != std::string::npos, "readers hear which one the arrows are at"); });
	app.type("abyss\n");
	check(app.on({ "Abyss", accessibility::e_role::tab }), "ctrl+k opens a page");
	check(app.has("Depth 0"), "the fall begins at the top");
	app.click("The abyss");
	check(app.has("Depth 1"), "a click goes through a ring, at once for who wants less motion");

	open("Shaders");
	app.click("Rain");
	check(app.has("drops"), "a shader's sliders come from its own code");
	app.set("drops", 80.0);
	check(app.everything().find("drops = 80") != std::string::npos, "and the code that draws it follows them");
	app.click("Buttons");
	app.use([] { check((bool)style::fills::button, "the buttons wear it"); });
	app.click("Buttons");
	app.use([] { check(!style::fills::button, "and take it off"); });

	open("Look");
	app.click("Phosphor");
	app.use([] { check(style::themes::chosen().name == "phosphor" && demo::press.ink.glow > 0.f, "a card has a theme and its ink"); });
	open("Press");
	app.click("Another");
	check(app.settle(), "a tube rests once the light of the last sigil is gone");
	open("Look");
	app.click("Glass");
	app.click("Paper");
	app.click("From right to left");
	app.use([] { check(ui::right_to_left, "the window is mirrored"); });
	app.click("From right to left");

	app.use([] { accessibility::reduced_motion = accessibility::off; });
	open("Press");
	app.click("Print");
	app.wait(0.5);
	app.use([] { check(demo::press.rolled >= 0.0, "the roller is on its way"); });
	app.wait(6.0);
	app.use([] { check(demo::press.rolled < 0.0, "and it gets to the end"); });
	check(app.settle(), "the window rests when the ink is dry");
	open("Look");
	app.wait(0.2);
	app.click("Phosphor");
	app.use([] { check(style::themes::chosen().name == "phosphor", "a sheet that's spilled over the last one is there at once"); });
	check(app.settle(), "and it rests when it's soaked through");
	app.click("Paper");
	open("Abyss");
	for (int i = 0; i < 24 && (app.has("Depth 0") || app.has("Depth 1")); i++)
		app.wait(0.5);
	check(!app.has("Depth 0") && !app.has("Depth 1"), "it falls by itself");
	open("Dust");
	app.fill("What they form", "");
	app.fill("What they form", "yes");
	app.wait(1.0);
	check(app.value("What they form") == "yes", "specks form what's typed, and nothing at all isn't a problem");
	return testing::finish();
}
