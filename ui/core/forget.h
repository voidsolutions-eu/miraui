#pragma once
#include <algorithm>
#include <cmath>

// what something remembers by its id stays when it isn't there anymore, it may come back: where it was scrolled to, what was open. an app
// that makes its names out of something new every time would never stop needing more memory for that, so of many only the last ones stay
namespace celosia::core {
	template<class T, class F> void forget_oldest(std::unordered_map<t_id, T>& all, size_t most, const F& used) { // used: ui::time when one was there last
		if (all.size() < most * 2) // now and then, not one for every new one
			return;
		static std::vector<double> times;
		times.clear();
		for (const auto& entry : all)
			times.push_back(used(entry.second));
		std::nth_element(times.begin(), times.end() - most, times.end());
		double since = smaller(*(times.end() - most), ui::time - animations::forget_after); // what was there a moment ago may still be on its way out
		if (std::count_if(times.begin(), times.end(), [since](double time) { return time >= since; }) >= (ptrdiff_t)most * 2) // so many were there last at the same time, they go together
			since = std::nextafter(since, DBL_MAX);
		std::erase_if(all, [&](const auto& entry) { return used(entry.second) < since; });
	}
}
