#include "code_area.h"
#include <algorithm>
#include <cstring>

using namespace mira;

namespace {
    struct t_words { // of one area, as far as they're known
        struct t_start { int begin; code::t_state state; };
        std::vector<t_start> starts;     // of every so many lines, so that reading can begin near to what shows
        std::vector<code::t_part> parts; // of what showed last
        int begin = -1, end = -1;        // that, and where the last one of its lines ends
        int line_end = 0;
        int language = -1;
        double last_used = 0.0;
    };
    std::unordered_map<t_id, t_words> all;
    int language = -1; // of the one that's drawn now

    const std::vector<code::t_part>& words_in(t_id id, const std::string& text, int same, int begin, int end) {
        t_words& words = all[id];
        words.last_used = ui::time;
        if (words.language != language)
            same = 0;
        while (!words.starts.empty() && words.starts.back().begin > same)
            words.starts.pop_back();
        if (begin == words.begin && end == words.end && words.line_end < same)
            return words.parts;
        words.language = language;
        words.begin = begin, words.end = end;
        words.parts.clear();
        const auto after = std::partition_point(words.starts.begin(), words.starts.end(), [begin](const t_words::t_start& start) { return start.begin <= begin; });
        t_words::t_start at = after == words.starts.begin() ? t_words::t_start{ 0, {} } : after[-1];
        static std::vector<code::t_part> before; // not asked for
        before.clear();
        for (int count = 1; at.begin <= end; count++) {
            const size_t newline = text.find('\n', (size_t)at.begin);
            words.line_end = (int)smaller(newline, text.size());
            code::read(std::string_view(text).substr(at.begin, words.line_end - at.begin), language, &at.state, at.begin, at.begin >= begin ? &words.parts : &before);
            at.begin = words.line_end + 1;
            if (newline == std::string::npos)
                break;
            if (count % 64 == 0 && (words.starts.empty() || words.starts.back().begin < at.begin))
                words.starts.push_back(at);
        }
        return words.parts;
    }

    void forget() { std::erase_if(all, [](const auto& entry) { return ui::time - entry.second.last_used > 600.0; }); }
}

widgets::t_text_result mira::widgets::code_area(const char* label, std::string* text, int lines, const t_code_options& options) {
    const char* const end = render::text::label_end(label);
    const std::string_view name = end > label ? std::string_view(label, end - label) : std::string_view(label + strspn(label, "#"));
    language = code::find(options.language ? options.language : name);
    core::once_a_second(forget);
    const style::themes::t_font& font = style::themes::active.fonts.code; // like code()'s
    const float size = larger(rounded(font.size > 0.f ? font.size : resources::fonts::size_of(core::font()) * style::themes::active.markdown.code_size), 1.f);
    return edit_code(label, text, lines, options.max_lines, { resources::fonts::get(font.name, size), rounded(style::themes::active.markdown.code_line_gap * style::scale), options.first, options.marked, options.numbers, words_in });
}

static const mira::ui::t_kept kept(all);
