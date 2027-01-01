#pragma once
#include "plot.h"
#include <cmath>
#include <vector>

// how far the values of a plot go, for plot.cpp. it asks for 2^level of them that begin at a multiple of that, which is what one pixel shows:
// the same ones are together then however far the plot has moved, so it doesn't flicker on its way
namespace mira::widgets {
	struct t_reach {
		float low = INFINITY, high = -INFINITY;
		float mean = 0.f, spread = 0.f; // most of them are that close to it, squared
		float count = 0.f;              // of those that are numbers
		bool empty() const { return low > high; }
		void add(const t_reach& other) {
			if (other.low < low) low = other.low;
			if (other.high > high) high = other.high;
			if (other.count > 0.f) {
				const float aside = other.mean - mean, part = other.count / (count + other.count);
				spread += (other.spread - spread) * part + aside * aside * part * (1.f - part);
				mean += aside * part, count += other.count;
			}
		}
		bool operator==(const t_reach&) const = default;
	};
	class t_plot_values {
	public:
		void follow(const t_numbers& values, uint64_t version, bool anew); // the app's, in every frame before all others. anew: it wasn't there in the last one
		int count() const { return values.count; }
		float at(int i) const; // nan when there's none
		void read(int from, int count, float* to) const;
		t_reach of(int level, int i) const; // 2^level of them from i * 2^level on
	private:
		static constexpr int known_from = 6; // the level. looking at 64 is quicker than finding out what's known of them
		static constexpr int block = 1 << known_from;
		t_reach look(int from, int count) const;
		void update(int from); // from that value on

		t_numbers values;
		std::vector<std::vector<t_reach>> levels; // from known_from on
		uint64_t version = 0;
		int known = 0;     // so many values are in there
		int looked_at = 0; // the block up to which older ones were looked at again
	};
}
