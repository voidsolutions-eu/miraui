#pragma once
#include "../ui.h"
#include "../code/code.h"

// what's different in a text area with code, for text_box.cpp. an app without a code_area() has nothing of the languages in it
namespace mira::widgets {
	struct t_code_area {
		t_typeface* font;
		float gap;    // between two lines
		int first, marked; // numbers of lines, see t_code_options
		bool numbers;
		// what the words in text are, from the beginning of one line to the end of another. same: how much of it at its start is what it was the last time
		const std::vector<code::t_part>& (*words)(t_id id, const std::string& text, int same, int begin, int end);
	};
	t_text_result edit_code(const char* label, std::string* text, int lines, int max_lines, const t_code_area& code);
}
