#pragma once
#include "../ui.h"
#include <deque>

// what a shader's code says while the app runs, read in the same way as cmake/shader_parameters.cmake does for the build. see rewrite.cpp
// and reload.cpp
namespace mira::effects {
	struct t_source {
		std::vector<std::string> files;      // the shader's own first, then what it includes
		std::vector<t_parameter> parameters; // one that's in the c++ struct is where the struct has it in t_fill::look, the others come after that
		std::vector<int> constants;          // where each of them is in the shader's, -1 for one that's only for c++
		std::deque<std::string> texts;       // the names and comments
		int uses = 0;                        // e_uses
		std::string main;                    // what gets compiled, the parameters, the shader and the entry point together
		t_fill usual;                        // with the defaults
	};
	// built is what the program was built with. false when there's a mistake in it. code: what the file says, it doesn't have to be there then
	bool read_source(const std::string& file, const t_source& built, t_source* out, t_mistake* mistake, const std::string* code = nullptr);

	const t_source& built(const t_shader& shader); // not of one with its own main()
	bool replace(const t_shader& shader, std::shared_ptr<t_source> source, std::vector<char> code, std::string* refused); // it's drawn with that from now on, between two frames. false when the renderer can't, and why. no source: it has its own main()
	void tell(t_mistake mistake); // in one that was saved: a toast, and into mistakes with the lines around it. only in debug builds, see reload.cpp
	void find_mistake(const std::string& printed, const std::vector<std::string>& files, t_mistake& out); // the first one, what comes after it is often only because of that

	// from miraui_add_shader_compiler(): source.main to what the renderer takes, where the shader's own file has code in it. false with what's printed then
	inline bool (*compiler)(const t_source& source, const std::string& code, std::vector<char>* out, std::string* printed) = nullptr;
}
