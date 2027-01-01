#include "demo.h"

int main() {
    demo::looks();
    demo::images(); // they're made while the window is
    mira::platform::resizable = true;
    mira::platform::min_size = mira::t_vec2(900.f, 600.f);
    return mira::ui::run("Mira UI", demo::window);
}
