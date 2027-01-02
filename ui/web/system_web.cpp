#include "ui_web.h"
#include "page.h"
#include "../system/starts.h"
#include <cstdlib>

// what other systems have around the window, and a page has in another way or not at all

using namespace mira;

// the app's window shows what the system would
void mira::platform::show_notice(const std::shared_ptr<t_shown>& shown) { miss(shown); }
void mira::platform::hide_notice(std::string_view) {}

void mira::platform::show_tray(const std::shared_ptr<const t_tray_look>&) { tray_there(false); }

void mira::platform::take_keys(const std::vector<t_asked_keys>& all, bool) { // the page only hears of keys while it has the focus
    for (const t_asked_keys& keys : all)
        hotkey_works(keys.id, false);
}

std::vector<std::string> mira::starts::arguments() { // what the page has for the app, in Module.arguments
    std::vector<std::string> out;
    while (char* const text = miraui_argument((int)out.size())) {
        out.push_back(text);
        free(text);
    }
    return out;
}

bool mira::starts::tell(const std::string&, const std::function<std::string()>&) { return false; } // every page is an app of its own
std::string mira::starts::from_the_user() { return {}; }
void mira::starts::to_front(const std::string&) {}
