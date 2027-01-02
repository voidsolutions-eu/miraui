#pragma once
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

// what the compilers that an app can bring have in common, see miraui_add_shader_compiler()

extern const unsigned char* const miraui_effect, * const miraui_effect_main; // effect.hlsli and effect_main.hlsli, which every shader includes
extern const int miraui_effect_size, miraui_effect_main_size;

namespace mira::effects {
	// main is what gets compiled and includes the file, code is what that has in it. false with what's printed when there's a mistake
	bool compile_shader(const std::string& main, const std::string& file, const std::string& code, std::vector<char>* out, std::string* printed);

	class t_included { // what an #include gets
	public:
		t_included(const std::string& file, const std::string& code) : file(file), code(code) {}

		bool find(const char* name, std::string_view* text) { // good up to the end of this
			if (++asked > 200) // one that includes itself, without an end
				return false;
			const auto known = [](const unsigned char* data, int size) { return std::string_view((const char*)data, (size_t)size); };
			if (file.filename() == name)
				*text = code;
			else if (!strcmp(name, "effect.hlsli"))
				*text = known(miraui_effect, miraui_effect_size);
			else if (!strcmp(name, "effect_main.hlsli"))
				*text = known(miraui_effect_main, miraui_effect_main_size);
#ifndef __EMSCRIPTEN__ // a page has no other files
			else if (std::error_code error; std::filesystem::is_regular_file(file.parent_path() / name, error)) {
				std::ifstream other(file.parent_path() / name, std::ios::binary);
				*text = read.emplace_back((std::istreambuf_iterator<char>(other)), std::istreambuf_iterator<char>());
			}
#endif
			else
				return false;
			return true;
		}
	private:
		const std::filesystem::path file;
		const std::string& code;
		std::deque<std::string> read;
		int asked = 0;
	};
}
