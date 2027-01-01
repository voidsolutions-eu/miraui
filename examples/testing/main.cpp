#include "signup.h"
#include <ui/ui.h>

int main() {
    mira::ui::size = mira::t_vec2(420.f, 360.f);
    return mira::ui::run("Sign up", mira::window::page<signup>);
}
