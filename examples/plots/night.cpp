#include "night.h"
#include <ui/ui.h>
#include <shaders/halftone.h>

#include <ctime>
#include <random>

// the night of new year's eve, made up: ten million values of someone's heart, 250 a second, and how fast it beats and they breathe.
// the plots show the same part of it. the wheel goes closer, dragging moves it along, a double click shows all of it again

using namespace mira;

constexpr int rate = 250, seconds = 40000;
static std::vector<float> heart, pulse, breaths; // the other two are one each second
static widgets::t_plot_view view;

static double began() {
	std::tm at = {};
	at.tm_year = 126, at.tm_mon = 11, at.tm_mday = 31, at.tm_hour = 22, at.tm_isdst = -1;
	return (double)std::mktime(&at);
}

static void make() {
	std::minstd_rand random(1);
	const auto some = [&random] { return (float)(random() % 2001) * 0.001f - 1.f; };
	float beat[1024]; // what one looks like
	for (int i = 0; i < count(beat); i++) {
		const auto wave = [i](float at, float wide, float high) { return high * expf(-((i / 1024.f - at) * (i / 1024.f - at)) / (wide * wide)); };
		beat[i] = wave(0.18f, 0.035f, 0.13f) + wave(0.325f, 0.008f, -0.12f) + wave(0.35f, 0.011f, 1.15f) + wave(0.378f, 0.01f, -0.28f) + wave(0.6f, 0.06f, 0.3f);
	}
	float drift = 0.f, woken = 0.f, phase = 0.f;
	for (int second = 0; second < seconds; second++) {
		const float hours = second / 3600.f, asleep = saturate(hours - 0.5f) * saturate(10.7f - hours);
		drift = drift * 0.995f + some() * 0.35f;
		woken = second == 2 * 3600 ? 1.f : random() % 5000 == 0 ? 0.4f : woken * 0.996f; // by the fireworks at midnight, or by nothing
		pulse.push_back(74.f - asleep * (16.f + 5.f * sinf(hours * 4.2f)) + drift + woken * 48.f);
		breaths.push_back(15.f - asleep * (2.5f + sinf(hours * 4.2f + 1.f)) + some() * 0.5f + woken * 7.f);
		for (int i = 0; i < rate; i++) {
			heart.push_back(beat[(int)(phase * 1024.f) % 1024] * (0.9f + 0.1f * sinf(second * 1.4f)) + some() * (0.015f + woken * 0.05f));
			phase = fmodf(phase + pulse.back() / 60.f / rate, 1.f);
		}
	}
}

static void show(double hours, double minutes) { // so much of it from there on. they glide to it
	view.from = began() + hours * 3600.0, view.to = view.from + minutes * 60.0;
}

void night() {
	if (heart.empty())
		make();
	layout::row({ layout::fit(), layout::fit(), layout::fit() }, [] {
		if (widgets::button("All of it"))
			view.from = view.to = 0.0;
	}, [] {
		if (widgets::button("Midnight"))
			show(1.9, 30.0);
	}, [] {
		if (widgets::button("A few beats"))
			show(2.0, 0.1);
	});
	const double start = began();
	{
		const style::scoped dots(style::fills::plot, shaders::halftone{});
		widgets::plot("Pulse", pulse, { .unit = " bpm", .from = start, .step = 1.0, .time = true, .view = &view, .height = 170.f });
	}
	widgets::plot("Breaths a minute", breaths, { .from = start, .step = 1.0, .time = true, .view = &view, .height = 120.f });
	widgets::plot("Heart", heart, { .unit = " mV", .from = start, .step = 1.0 / rate, .time = true, .view = &view, .height = -FLT_MIN });
}
