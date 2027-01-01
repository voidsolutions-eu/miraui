#pragma once
#include <climits>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <optional>
#include <span>

// values over time, or whatever else has one after another at the same distance: a line through as many as there are
//   static std::vector<float> load; // a new one every second
//   widgets::plot("Load", load);
//   widgets::plot("Load", { { "cpu", cpu }, { "disk", disk } }, { .min = 0.f, .max = 100.f, .unit = " %", .newest = 60 });
// the app keeps them, they can be others in every frame and more each time. ten million cost what 1000 do: how far they go in each 64, 128
// and so on is known, and a pixel doesn't need more than that. nan is where there's none, the line has a gap there
namespace mira::widgets {
	struct t_numbers { // the app's, as they are: a std::vector, an array or a std::span of them, or a member of its structs, { samples, &t_sample::load }
		const void* first = nullptr;
		int count = 0;
		size_t step = 0; // from one to the next, in bytes
		void (*read)(const void* first, size_t step, int count, float* to) = nullptr; // null when they're floats next to each other

		t_numbers() = default;
		template<class Rows> requires requires(const Rows& rows) { std::data(rows); std::size(rows); requires std::is_arithmetic_v<std::remove_cvref_t<decltype(*std::data(rows))>>; }
		t_numbers(const Rows& rows) : t_numbers(std::data(rows), std::size(rows), sizeof(*std::data(rows))) {}
		template<class Rows, class Row, class T> requires std::is_arithmetic_v<T>
		t_numbers(const Rows& rows, T Row::* member) : t_numbers(std::size(rows) > 0 ? &(std::data(rows)->*member) : nullptr, std::size(rows), sizeof(Row)) {
			static_assert(std::is_same_v<std::remove_cvref_t<decltype(*std::data(rows))>, Row>, "the member has to be one of what's in there");
		}
	private:
		template<class T> t_numbers(const T* first, size_t count, size_t step) : first(first), count((int)(count < INT_MAX ? count : INT_MAX)), step(step) {
			if (!std::is_same_v<T, float> || step != sizeof(float))
				read = [](const void* first, size_t step, int count, float* to) {
					for (int i = 0; i < count; i++)
						to[i] = (float)*(const T*)((const unsigned char*)first + step * (size_t)i);
				};
		}
	};
	struct t_plot_line {
		const char* name;
		t_numbers values;
		std::optional<style::t_tone> color = {}; // without one the theme's next, the first is in the accent
	};
	struct t_plot_view { // the part that shows, in what .from and .step say. both 0: all of it
		double from = 0.0, to = 0.0;
		double at = std::numeric_limits<double>::quiet_NaN(); // where the user points
		struct { float gutter = 0.f, widest = 0.f; int frame = 0; } own; // plot()'s: the room for the numbers next to all plots with this one, so that the same place is under each other in them
	};
	struct t_plot_options {
		float min = 0.f, max = 0.f;   // what's at the bottom and at the top. both 0: as far as the values go that show
		const char* unit = "";        // after a value: " %"
		int newest = 0;               // only so many show, the last ones. they come in on the right
		double from = 0.0, step = 0.0; // where the first value is and how far it is to the next one, in seconds or days. with a step that's written under it
		bool time = false;            // they're seconds: 14:05 is written for those since 1970, 1:05 for others
		std::function<std::string(double value)> text = {}; // or all of what one is written as
		std::function<std::string(double at)> place = {};   // and for a place under the line
		t_plot_view* view = nullptr;  // the app's. with one the user goes closer with the wheel, moves along by dragging, and a double click shows all of it again. plots with the same one do that together
		float height = 0.f;           // at scale 1, 0 is the theme's and below 0 that far from the end of the room
		uint64_t version = 0;         // another one each time older values changed, then that shows right away. without it that's noticed, but among millions only after a while
	};
	// returns the value that the user points at, with the mouse or the keys: the how manieth it is, or -1
	int plot(const char* label, std::span<const t_plot_line> lines, const t_plot_options& options = {});
	inline int plot(const char* label, std::initializer_list<t_plot_line> lines, const t_plot_options& options = {}) { return plot(label, std::span(lines.begin(), lines.size()), options); }
	inline int plot(const char* label, const t_numbers& values, const t_plot_options& options = {}) {
		const t_plot_line line = { "", values };
		return plot(label, std::span(&line, 1), options);
	}
}
