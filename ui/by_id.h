#pragma once

#include "basics.h"
#include <utility>
#include <vector>

// small values by their ids, for what every widget looks up in every frame. an id is as good as a random number already, so its
// lowest bits say where its value is, or it's in one of the places after that when that one was taken

namespace celosia {
	template<class T> struct t_by_id {
		T* find(t_id id) { // null when there's none. good until the next one is added
			if (ids.empty())
				return nullptr;
			const size_t at = place(id);
			return ids[at] ? &values[at] : nullptr;
		}
		bool contains(t_id id) { return find(id) != nullptr; }
		std::pair<T&, bool> add(t_id id) { // the one there is, or a new one and true
			if (T* there = find(id))
				return { *there, false };
			if ((used + 1) * 2 > ids.size()) // at least every other place stays free
				make_room(ids.empty() ? 64 : ids.size() * 2);
			const size_t at = place(id);
			ids[at] = known_as(id);
			values[at] = T();
			used++;
			return { values[at], true };
		}
		template<class F> void erase_if(const F& gone) {
			for (size_t i = 0; i < ids.size(); i++)
				while (ids[i] && gone(values[i]))
					erase_at(i);
			size_t room = ids.size();
			while (room > 16384 && used * 8 < room) // less isn't worth it
				room /= 2;
			if (room < ids.size())
				make_room(room);
		}
		size_t size() const { return used; }
		void clear() { *this = {}; }
	private:
		std::vector<t_id> ids; // of the one in each place, 0 is a free one. as many as a power of 2
		std::vector<T> values;
		size_t used = 0;

		static t_id known_as(t_id id) { return id ? id : ~0u; }
		size_t place(t_id id) const { // where it is, or would be
			id = known_as(id);
			size_t at = id & (ids.size() - 1);
			while (ids[at] && ids[at] != id)
				at = (at + 1) & (ids.size() - 1);
			return at;
		}
		void erase_at(size_t i) { // the ones that were put behind it because it was there move up
			const size_t last = ids.size() - 1;
			for (size_t at = (i + 1) & last; ids[at]; at = (at + 1) & last)
				if (((at - ids[at]) & last) >= ((at - i) & last)) { // it isn't meant to be after that
					ids[i] = ids[at];
					values[i] = values[at];
					i = at;
				}
			ids[i] = 0;
			used--;
		}
		void make_room(size_t room) {
			t_by_id others;
			others.ids.resize(room);
			others.values.resize(room);
			for (size_t i = 0; i < ids.size(); i++)
				if (ids[i]) {
					const size_t at = others.place(ids[i]);
					others.ids[at] = ids[i];
					others.values[at] = values[i];
					others.used++;
				}
			*this = std::move(others);
		}
	};
}
