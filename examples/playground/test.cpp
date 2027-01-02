#include "playground.h"
#include <ui/testing/testing.h>

using namespace mira;
using testing::check;

static bool started = false;
static void page() { // once it's known what was there the last time
	if (started)
		playground();
}

static bool shows(testing::t_app& app, const char* what) { return app.everything().find(what) != std::string::npos; }

static t_color on_large_button(testing::t_app& app) { // its middle
	const accessibility::t_node* const button = app.find("A large button");
	const t_vec2 at = button ? button->rect.center() : t_vec2();
	const std::vector<unsigned char> pixels = app.picture();
	const unsigned char* const pixel = pixels.data() + ((size_t)at.y * (size_t)ui::size.x + (size_t)at.x) * 4;
	return t_color((int)pixel[0], (int)pixel[1], (int)pixel[2]);
}

int main(int argc, char** argv) { // with the name of a folder it puts a picture of each sample there
	if (!testing::start({ 1080.f, 720.f }))
		return 1;
	testing::t_app app(page);
	app.settings("yours.hlsl = \"float4 effect_main(float2 uv, float2 pixel) { return 1.0; }\"\nuntried = \"float4 effect_main(float2 uv, float2 pixel) { return 1.0; }\"\n");
	started = true;
	app.wait(3.0);
	check(!shows(app, "\"Compiled, ") && app.settings().find("untried = ") != std::string::npos && on_large_button(app).value.y < 0.95f, "the last one isn't drawn again when the app was closed before the graphics card was seen to get done with it");
	app.click("Start over");

	for (const char* const sample : { "yours", "aurora", "dots", "lens", "life", "neon", "relief", "ripple", "shine", "smoke", "spotlight", "stripes", "trail", "water" }) {
		app.click("Shader");
		app.click({ std::string(sample) + ".hlsl", accessibility::e_role::option });
		app.hover("A large button");
		app.wait(0.5);
		check(shows(app, "\"Compiled, ") && shows(app, (std::string("shaders::") + sample + "{").c_str()), sample);
		if (argc > 1)
			app.save(std::string(argv[1]) + "/" + sample + ".png");
	}

	app.fill("Code", "#include \"effect.hlsli\"\n\nparameter(float, bright, 0.5) // 0 to 1\n\nfloat4 effect_main(float2 uv, float2 pixel)\n{\nreturn float4(bright, 0.0, 0.0, 1.0);\n");
	app.wait(0.5);
	check(!shows(app, "\"Compiled, ") && !app.has("bright") && app.has("grid"), "while there's a mistake in it, it's drawn with what there was before");
	if (argc > 1)
		app.save(std::string(argv[1]) + "/mistake.png");
	app.type("}");
	app.wait(0.5);
	check(shows(app, "\"Compiled, ") && on_large_button(app).value.x > 0.4f && on_large_button(app).value.x < 0.6f, "once it's right again it's drawn with it");
	app.set("bright", 1.0);
	check(on_large_button(app).value.x > 0.95f && shows(app, "shaders::water{ .bright = 1.f }"), "a parameter of it can be changed right away");
	app.wait(2.0);
	check(app.settings().find("bright") != std::string::npos, "the next time it's still there");

	app.fill("Code", "float4 effect_main(float2 uv, float2 pixel) { return 0.0; }");
	app.wait(0.5);
	const bool dark = on_large_button(app).value.x < 0.3f;
	app.use([] { platform::lose_device("a check"); });
	app.wait(3.0);
	check(dark && !shows(app, "\"Compiled, ") && on_large_button(app).value.x > 0.4f && app.settings().find("untried = ") != std::string::npos, "one that stops the graphics card isn't drawn anymore");

	app.click("Start over");
	app.wait(0.5);
	check(app.has("grid") && !app.has("bright"), "unless it's started over");
	return testing::finish();
}
