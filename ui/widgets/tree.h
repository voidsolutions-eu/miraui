#pragma once
#include "table.h" // a row says what it shows the way one in a column does
#include <iterator>

// a tree: folders in folders, or what's in a scene. in is what's in a row, a member of the app's struct or a function that returns it, and
// show what's written on it: a text, or a function that returns nothing and adds widgets
//   struct t_file { std::string name; std::vector<t_file> files; };
//   static t_file* picked = nullptr;
//   const auto tree = widgets::tree("Files", files, &t_file::files, &t_file::name, { .picked = &picked });
//   if (tree.opened)
//       open(*tree.opened);
// only what's in the open ones is asked for, and of that only the rows that show, so a million of them cost what 30 do. the arrows go
// through the rows, open and close them, page up and down, home and end work too. a menu::context() after it is about the row that was
// clicked, which is picked then.
// rows can come, go and change from one frame to the next, but not while they're drawn: what a button in a row deletes goes after it
namespace mira::widgets {
	template<class Row> struct t_tree_options {
		Row** picked = nullptr;       // the address of a pointer to a row, null is none. when what it's in is closed, that's picked. without it a click on a row opens and closes it
		t_get<Row> key = {};          // what's another one in each of those next to each other, a path or an id, so what's open stays open when the app's rows go somewhere else. without it: what's written on it, or the row itself when the app has pointers to them or they're numbers
		t_get<Row> opens = {};        // whether there's something in it, when that's known without asking for it: a folder that's only read once it's opened
		std::function<bool&(Row&)> is_open = {}; // a bool in the app's own struct, so that can open some too and keep them. without it the tree remembers what's open
		t_get<Row> after = {};        // called after each row, for what goes with the widget before it: drags(), takes(), a tooltip()
		uint64_t version = 0;         // another one each time something changed, then all of what's open is looked at right away. without it that's noticed, but with many thousands open only after a while
		float height = 0.f;           // at scale 1, 0 is what's left of the room and below 0 that far from its end
		int max_rows = 0;             // instead of that: it's as tall as its rows, but no more than so many show
		float row_height = 0.f;       // at scale 1, 0 is for a line of text
		const char* empty = nullptr;  // what it says without any rows
	};
	template<class Row> struct t_tree_result {
		bool changed = false;  // the user picked another one, or what was picked is gone
		Row* opened = nullptr; // a double click on this one, or enter. one with something in it opens or closes by that as well
		int count = 0;         // so many show, those that are scrolled to included
		operator bool() const { return changed; }
	};

	struct t_tree_source { // the app's rows
		int (*count)(const t_tree_source& tree, void* in) = nullptr;         // how many are in that one, null is for the outermost
		void* (*row)(const t_tree_source& tree, void* in, int i) = nullptr;
		uint64_t (*number)(void* row) = nullptr;                             // what tells it apart, null when what's written on it does
		bool& (*is_open)(const t_tree_source& tree, void* row) = nullptr;
		void* rows = nullptr, * in = nullptr;
		const void* open = nullptr;
		const t_table_get* show = nullptr, * key = nullptr, * opens = nullptr, * after = nullptr; // null for those there aren't
		uint64_t version = 0;
		float height = 0.f, row_height = 0.f;
		int max_rows = 0;
		const char* empty = nullptr;
	};
	struct t_tree_done {
		void* picked = nullptr, * opened = nullptr;
		bool changed = false;
		int count = 0;
	};
	t_tree_done tree(const char* label, const t_tree_source& source, void* picked, bool picks);

	namespace trees {
		template<class T> auto* row_of(T&& one) { // what a vector of them has: a row, a number, or a pointer to one
			if constexpr (std::is_pointer_v<std::remove_cvref_t<T>> || requires { one.get(); *one; })
				return std::to_address(one);
			else {
				static_assert(std::is_lvalue_reference_v<T>, "a tree's rows have to be somewhere, in a std::vector or the like");
				return std::addressof(one);
			}
		}
		template<class Rows> using t_in = decltype(std::declval<Rows&>()[0]); // what it has in it
		template<class Rows> using t_row = std::remove_pointer_t<decltype(row_of(std::declval<t_in<Rows>>()))>;
		template<class Rows> constexpr bool stays = std::is_lvalue_reference_v<Rows> || requires(std::remove_cvref_t<Rows> rows) { rows.data(); requires std::is_trivially_destructible_v<std::remove_cvref_t<Rows>>; }; // a reference or a std::span
	}
	// rows: whatever has a size() and a [], of rows or of pointers to them. in returns the same for a row
	template<class Rows, class In> auto tree(const char* label, Rows&& rows, In in, std::type_identity_t<t_get<trees::t_row<Rows>>> show, const std::type_identity_t<t_tree_options<trees::t_row<Rows>>>& options = {}) {
		using t_rows = std::remove_reference_t<Rows>;
		using t_row = trees::t_row<Rows>;
		static_assert(std::is_invocable_v<In&, t_row&>, "what's in a row is a member of it, or a function that takes one");
		static_assert(trees::stays<std::invoke_result_t<In&, t_row&>>, "what's in a row has to be somewhere: return a reference to a std::vector, or a std::span");
		t_tree_source source;
		source.count = [](const t_tree_source& tree, void* in) { return (int)(in ? std::size(std::invoke(*(In*)tree.in, *(t_row*)in)) : std::size(*(t_rows*)tree.rows)); };
		source.row = [](const t_tree_source& tree, void* in, int i) {
			if (!in)
				return (void*)trees::row_of((*(t_rows*)tree.rows)[i]);
			auto&& those = std::invoke(*(In*)tree.in, *(t_row*)in);
			return (void*)trees::row_of(those[i]);
		};
		if constexpr (std::is_arithmetic_v<t_row> || std::is_enum_v<t_row>)
			source.number = [](void* row) { return (uint64_t)*(t_row*)row; };
		else if constexpr (!std::is_same_v<std::remove_cvref_t<trees::t_in<Rows>>, std::remove_cv_t<t_row>>)
			source.number = [](void* row) { return (uint64_t)(uintptr_t)row; };
		source.rows = (void*)std::addressof(rows), source.in = (void*)std::addressof(in);
		const auto given = [](const t_table_get& get) { return get ? &get : nullptr; };
		source.show = &show, source.key = given(options.key), source.opens = given(options.opens), source.after = given(options.after);
		if (options.is_open) {
			source.open = &options.is_open;
			source.is_open = [](const t_tree_source& tree, void* row) -> bool& { return (*(const std::function<bool&(t_row&)>*)tree.open)(*(t_row*)row); };
		}
		source.version = options.version, source.height = options.height, source.row_height = options.row_height, source.max_rows = options.max_rows, source.empty = options.empty;
		const t_tree_done done = tree(label, source, options.picked ? (void*)*options.picked : nullptr, options.picked != nullptr);
		if (options.picked)
			*options.picked = (t_row*)done.picked;
		return t_tree_result<t_row>{ done.changed, (t_row*)done.opened, done.count };
	}
}
