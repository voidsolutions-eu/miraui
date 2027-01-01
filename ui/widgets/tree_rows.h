#pragma once
#include "tree.h"
#include <unordered_map>

// which rows of a tree show, and where each of them is. only the open ones are known, and how many rows each has in it, which is enough to
// find the one at any place in a few steps. so there can be a million in them, and it doesn't matter how many the closed ones have. where
// a row of the app is in memory is asked for when it's needed, it may be somewhere else in the next frame. only for tree.cpp
namespace mira::widgets {
	class t_tree_rows {
	public:
		struct t_one { // a row
			void* row = nullptr; // the app's, null when there's none
			t_id id = 0, in = 0; // and that of the one it's in
			int branch = 0;      // which that is
			int index = 0;       // the how manieth in there
			int depth = 0;       // how many it's in
			int at = -1;         // from the top
			int opened = -1;     // its own branch, -1 when it's closed or has nothing in it
		};
		struct t_branch { // one that's open and has something in it. the first is what the outermost rows are in
			t_id id = 0;
			int at = -1;         // where it is, from the top
			int rows = 0;        // so many under it are in it, or in one that is
			int branches = 1;    // and so many of those are open, with itself
			int parent = -1, depth = 0;
			int index = 0;       // in its parent
			int count = 0;       // so many it has itself
			const void* inside = nullptr; // where the first of those is, that stays when it gets another name
		};

		struct t_span { int from = 0, to = 0; };
		bool follow(const t_tree_source& source, t_id tree, t_span shown, t_span cut, bool only_shows); // the app's rows, in every frame before all others. shown are on the screen, except those in cut. true when other ones show now. only_shows: nothing is found out
		void look_again() { stale = true; }     // at all of them, in the next follow()
		int count() const { return branches.empty() ? 0 : branches[0].rows; }
		const t_branch& branch(int i) const { return branches[i]; }
		t_one at(int row);                      // what's there. without a row when the app has less now, then they're all looked at in the next frame
		t_one find(t_id in, t_id id, int around); // where that one is now, around is the index it had. without a row when it's gone or what it's in was closed
		t_one find(const void* row);            // the app's
		t_one closed_over(t_id in);             // one that isn't found anymore was in there: what the app closed then, so that it doesn't show. without a row when it's really gone
		bool can_open(const t_one& one) const;  // something is in it
		bool is_open(const t_one& one) const;
		void open(const t_one& one, bool on);   // others are somewhere else then. one that's closed stays where it is up to closed(), it's still on its way
		void closed();

	private:
		struct t_known { t_id id; int index; };
		t_id id_of(void* row, t_id in, int index) const;
		bool is_open(t_id in, t_known one, void* row) const;
		t_one one_of(int branch, int index, void* row) const;
		void* where(int branch);
		bool changed(int branch);
		bool changed(const t_one& one);
		void renew();
		void add(t_id id, int parent, int index, int at, void* row);
		void locate(std::vector<t_known>* those, t_id in, void* row, int count) const;
		void find_again(std::vector<t_known>* those, t_id was, t_id in, void* row);
		void forget(t_id id);

		const t_tree_source* source = nullptr;
		t_id id = 0;
		std::vector<t_branch> branches, before; // from the top to the bottom, and how that was the last time
		std::unordered_map<t_id, std::vector<t_known>> opened; // what's open in which one, when the app doesn't keep that itself
		struct { t_id in = 0; t_known one = {}; } closing;
		struct t_step { int branch; void* row; };
		std::vector<t_step> way;               // to the branch that was asked for last, good for a frame
		uint64_t version = 0;
		int looked_at = 0, row_looked_at = 0;  // up to there, for changes
		bool stale = true;
	};
}
