#include <ui/testing/testing.h>
#include <shaders/plain.h>
#include <shaders/shared.h>

// shaders that get other code from the app while it runs, effects::rewrite(), with the compiler miraui_add_shader_compiler() brings

using namespace mira;
using testing::check;

static bool from_the_right = false;
static effects::t_fill fill; // what's drawn, from 100 to 200 on both sides of a blue window
static effects::t_mistake mistake;

static void page() {
    window::begin("page", t_vec2(0.f, 0.f), ui::size);
    core::drawlist()->fill_rect(t_vec2(0.f, 0.f), ui::size, t_color(0, 0, 255));
    effects::draw(core::drawlist(), t_vec2(100.f, 100.f), t_vec2(200.f, 200.f), fill);
    window::end();
}

struct t_page : testing::t_app {
    t_page() : t_app((accessibility::reduced_motion = accessibility::on, page)) {
        use([] {
            ui::right_to_left = from_the_right;
            style::window::noise = 0.f;
        });
        frames(3);
        accessibility::reduced_motion = accessibility::off;
    }
    ~t_page() { accessibility::reduced_motion = accessibility::on; }
    bool write(const effects::t_shader& shader, std::string_view code) {
        bool out = false;
        use([&] { out = effects::rewrite(shader, code, &mistake); });
        return out;
    }
    bool shows(int red, int green, int blue, float x = 150.f, float y = 150.f) { // in the last frame that was drawn
        if (from_the_right) // it's drawn from 600 to 700, a shader isn't mirrored
            x += 500.f;
        std::vector<unsigned char> pixels;
        use([&] { pixels = platform::capture(); });
        const size_t at = ((size_t)y * 800 + (size_t)x) * 4;
        const auto near_to = [](int a, int b) { return abs(a - b) <= 2; };
        return at + 3 < pixels.size() && near_to(pixels[at], red) && near_to(pixels[at + 1], green) && near_to(pixels[at + 2], blue);
    }
    bool rests() {
        bool out = false;
        use([&out] { out = ui::idle() && ui::wait_time() >= ui::idle_interval; });
        return out;
    }
};

static bool wrong(const char* file, int line, const char* text) {
    const bool right = mistake.file.ends_with(file) && mistake.line == line && mistake.text.find(text) != std::string::npos;
    if (!right)
        printf("---- %s, line %d: %s\n", mistake.file.c_str(), mistake.line, mistake.text.c_str());
    return right;
}

static const std::string tint = "parameter(color, tint, float4(1.0, 0.5, 0.0, 1.0))\n"; // what plain.hlsl has
static std::string returns(const char* what) { return "\nfloat4 effect_main(float2 uv, float2 pixel)\n{\n    return " + std::string(what) + ";\n}\n"; }

static void other_code() {
    const effects::t_shader& plain = shaders::plain::shader;
    fill = shaders::plain{};
    t_page app;
    app.settle();
    const bool rested = app.shows(255, 128, 0) && app.rests();
    bool right = app.write(plain, tint + returns("tint.brga"));
    check(rested && right, "a shader gets other code from the app");
    app.frames(1);
    check(app.shows(0, 255, 128), "and the next frame is drawn with it");
    app.settle();
    check(app.rests() && app.shows(0, 255, 128), "then the window rests again");

    right = app.write(plain, tint + returns("float4(1.0, 0.0, 0.0, 1.0)")) && app.write(plain, tint + returns("float4(1.0, 1.0, 1.0, 1.0)"));
    app.frames(1);
    check(right && app.shows(255, 255, 255), "the last one counts");

    std::string windows = tint + returns("tint");
    for (size_t at = 0; (at = windows.find('\n', at)) != std::string::npos; at += 2)
        windows.insert(at, 1, '\r');
    right = app.write(plain, windows);
    app.frames(1);
    check(right && app.shows(255, 128, 0), "lines can end like those of windows");
}

static void mistakes() {
    const effects::t_shader& plain = shaders::plain::shader;
    fill = shaders::plain{};
    t_page app;
    bool right = app.write(plain, tint + returns("tint.grba"));
    app.frames(1);
    right &= app.shows(128, 255, 0);
    check(right && !app.write(plain, tint + returns("tnt")) && wrong("plain.hlsl", 5, "tnt"), "a mistake is found, with the line it's in");
    app.frames(3);
    check(app.shows(128, 255, 0), "and the last version that worked stays");
    check(!app.write(plain, tint + returns("float4(1.0, 0.0,")) && wrong("plain.hlsl", 5, ""), "one that isn't finished yet has one");
    check(!app.write(plain, tint + returns("tint; } float4 more() { return tint;\n\n    if (true) {")) && wrong("plain.hlsl", 0, "may not be closed"), "a missing bracket is only found after the end");
    check(!app.write(plain, "parameter(colour, tint, accent)\n" + returns("tint")) && wrong("plain.hlsl", 1, "tint can't be a colour"), "a parameter of a wrong type is one as well");
    check(!app.write(plain, "") && wrong("plain.hlsl", 1, "there's no float4 effect_main"), "and nothing at all");
    check(!app.write(plain, "#include \"nowhere.hlsli\"\n" + returns("1.0")) && wrong("", mistake.line, "nowhere.hlsli"), "a file that isn't there is said to be missing");
    check(!app.write(plain, "#include \"plain.hlsl\"\n" + tint + returns("tint")) && wrong("plain.hlsl", 1, ""), "nor can it include itself");
    check(!app.write(plain, "#include \"\"\n" + tint + returns("tint")) && wrong("plain.hlsl", 1, ""), "or a folder");
    check(!app.write(*effects::find("gradient"), returns("1.0")) && wrong("", 0, "main()"), "one of the library's own can't be changed");
    app.frames(3);
    check(app.shows(128, 255, 0), "none of these is drawn");
#ifdef __EMSCRIPTEN__
    right = app.write(plain, "static float4 many[9000000];\nfloat4 effect_main(float2 uv, float2 pixel)\n{\n    many[int(uv.x * 9.0)] = uv.xyxy;\n    return many[int(uv.y * 9.0)];\n}\n"); // 144 mb for a pixel
    app.frames(3);
    check(right && app.shows(128, 255, 0), "one that can be compiled but the browser refuses isn't drawn either");
    check(effects::mistakes.size() == 1 && effects::mistakes[0].shader == &plain && effects::mistakes[0].text.starts_with("the graphics card's driver doesn't take it: "), "and says what the browser says");
#endif
    right = app.write(plain, tint + returns("tint")) && mistake.text.empty() && mistake.line == 0;
    app.frames(1);
    check(right && app.shows(255, 128, 0), "without one there's nothing in it");
}

static void other_parameters() {
    const effects::t_shader& plain = shaders::plain::shader;
    fill = shaders::plain{ .tint = t_color(0, 255, 0) };
    t_page app;
    const auto value = [&](const char* name) {
        std::string out;
        app.use([&] { out = effects::value(fill, name); });
        return out;
    };
    const auto set = [&](const char* name, const char* to) {
        bool out = false;
        app.use([&] { out = effects::set_value(fill, name, to); });
        return out;
    };
    bool right = app.write(plain, "parameter(float, red, 0.5) // how much red\n" + tint + returns("float4(red, tint.g, 0.0, 1.0)"));
    app.frames(1);
    check(right && app.shows(128, 255, 0) && value("red") == "0.5" && plain.parameters.size() == 2 && !strcmp(plain.parameters[0].comment, "how much red"), "other code can have other parameters");
    right = set("red", "1");
    app.frames(1);
    check(right && app.shows(255, 255, 0), "which can be changed like any other");
    right = app.write(plain, "parameter(float, red, 0.25) // how much red\n" + tint + "parameter(float2, rest, float2(0.0, 1.0))\n" + returns("float4(red, rest.x, rest.y * tint.g, 1.0)"));
    app.frames(1);
    check(right && app.shows(255, 0, 255) && value("rest") == "0 1" && value("tint") == "#00FF00", "what was changed stays while the code goes on changing");
    for (int i = 0; i < 20; i++) // most changes are of this kind
        right &= app.write(plain, "parameter(float, red, 0.25) // how much red\n" + tint + "parameter(float2, rest, float2(0.0, 1.0))\n" + returns(i % 2 ? "float4(0.0, red, rest.y, 1.0)" : "float4(0.0, 0.0, red, 1.0)")), app.frames(1);
    check(right && app.shows(0, 255, 255) && value("red") == "1", "also many times");
    right = app.write(plain, tint + returns("tint"));
    app.frames(1);
    check(right && app.shows(0, 255, 0) && value("red").empty(), "and everything goes back to how it was");
}

static void everything_it_can() {
    const effects::t_shader& plain = shaders::plain::shader, & shared = shaders::shared::shader;
    fill = shaders::plain{};
    t_page app;
    bool right = app.write(plain, tint + returns("float4(behind(uv).b, tint.g, 0.0, 1.0)"));
    app.frames(2);
    check(right && app.shows(255, 128, 0) && plain.uses == effects::uses_backdrop, "it can change what's behind it");
    right = app.write(plain, tint + returns("float4(frac(time * 0.0), 1.0, 0.0, 1.0)"));
    app.frames(2);
    check(right && app.shows(0, 255, 0) && plain.uses == effects::uses_time && !app.rests(), "use the time");
    right = app.write(plain, tint + returns("float4(min(memory(uv).r + 0.25, 1.0), 0.0, 0.0, 1.0)"));
    app.frames(20);
    right &= app.shows(255, 0, 0) && plain.uses == effects::uses_memory;
    app.settle();
    check(right && app.rests(), "remember what it returned");
    right = app.write(plain, tint + returns("float4(0.0, memory(uv).g > 0.5 ? 0.0 : 1.0, 1.0, 1.0)"));
    app.frames(3);
    right &= app.shows(0, 255, 255) || app.shows(0, 0, 255);
    check(right && !app.rests(), "remember something else with other code");
    right = app.write(plain, tint + "float4 effect_memory(float2 uv, float2 pixel) { return float4(memory(uv).x + 1.0, 0.0, 0.0, 0.0); }\n" + returns("float4(0.0, 0.0, memory(uv).x > 4.0 ? 0.5 : 0.0, 1.0)"));
    app.frames(20);
    check(right && app.shows(0, 0, 128), "or numbers of its own");
    right = app.write(plain, "parameter(pixels, outside, 20)\n" + tint + returns("float4(1.0, 1.0, 1.0, 1.0)"));
    app.frames(2);
    check(right && app.shows(255, 255, 255, 190.f, 150.f) && app.shows(255, 255, 255, 210.f, 150.f) && app.shows(0, 0, 255, 230.f, 150.f), "or draw around its shape");
    right = app.write(plain, tint + returns("tint"));
    app.frames(2);
    check(right && app.shows(255, 128, 0) && plain.uses == 0, "until it's what it was");

    fill = shaders::shared{};
    right = app.write(shared, returns("float4(1.0, 0.0, 0.0, 1.0)"));
    app.frames(2);
    check(right && app.shows(255, 0, 0), "another one is changed on its own");
    fill = shaders::plain{};
    app.frames(2);
    check(app.shows(255, 128, 0), "without the first one noticing");
}

static void lost_device() {
    const effects::t_shader& plain = shaders::plain::shader;
    fill = shaders::plain{};
    t_page app;
    bool right = app.write(plain, tint + "parameter(float, more, 1.0)\n" + returns("float4(0.0, tint.g, more, 1.0)"));
    app.frames(1);
    right &= app.shows(0, 128, 255);
    app.wait(20.0);
    const auto lose = [&] {
        app.use([] { platform::lose_device("a check"); });
        app.frames(3);
    };
    lose();
    check(right && app.shows(0, 128, 255) && effects::mistakes.empty(), "it's drawn with that on a new graphics device too");
    right = app.write(plain, tint + returns("tint"));
    app.frames(1);
    check(right && app.shows(255, 128, 0), "and can be changed there");

    // one that never ends takes the device away
    right = app.write(plain, tint + returns("float4(0.0, 0.0, 1.0, 1.0)"));
    app.frames(1);
    right &= app.shows(0, 0, 255);
    lose();
    check(right && app.shows(255, 128, 0), "when that's right after a change it goes back to what it was");
    check(effects::mistakes.size() == 1 && effects::mistakes[0].shader == &plain && effects::mistakes[0].text.find("graphics card") != std::string::npos, "and says so");
    lose();
    std::string more;
    app.use([&] { more = effects::value(fill, "more"); });
    check(app.shows(0, 128, 255) && more == "1" && effects::mistakes.size() == 1, "and further back when that didn't help");
    right = app.write(plain, tint + returns("float4(0.0, 0.0, 1.0, 1.0)"));
    app.frames(1);
    check(right && app.shows(0, 0, 255) && effects::mistakes.empty(), "the same one can be tried again");
    app.wait(20.0);
    lose();
    check(app.shows(0, 0, 255), "later on it isn't because of that");
    for (int i = 0; i < 30; i++) // more than are remembered
        app.write(plain, tint + returns(i % 2 ? "tint" : "float4(1.0, 1.0, 1.0, 1.0)")), app.frames(1);
    for (int i = 0; i < 20; i++)
        lose();
    check(app.shows(255, 255, 255) || app.shows(255, 128, 0), "it's never without any code");
    app.wait(20.0);
    app.write(plain, tint + returns("tint"));
    app.frames(1);
}

int main(int argc, char** argv) {
    if (!testing::start())
        return 1;
    from_the_right = argc > 1 && !strcmp(argv[1], "--from-the-right");
    other_code();
    mistakes();
    other_parameters();
    everything_it_can();
    lost_device();
    return testing::finish();
}
