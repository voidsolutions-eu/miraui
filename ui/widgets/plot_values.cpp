#include "../ui.h"
#include "../four.h"
#include "plot_values.h"

using namespace mira;
using namespace mira::widgets;

static t_reach reach_of(const float* v, int count) { // neither nan nor infinity counts
    const float from = count > 0 && std::isfinite(v[0]) ? v[0] : 0.f; // what's added up is how far they are from that one: squares of large numbers would lose what's between them
    float low = INFINITY, high = -INFINITY, sum = 0.f, squares = 0.f, of = 0.f;
    int i = 0;
#ifdef MIRAUI_SSE
    if (count >= 4) {
        __m128 lows = _mm_set1_ps(low), highs = _mm_set1_ps(high), sums = _mm_setzero_ps(), all_squares = sums, counts = sums;
        for (; i + 4 <= count; i += 4) {
            const __m128 these = _mm_loadu_ps(v + i), finite = _mm_add_ps(these, _mm_sub_ps(these, these)); // nan for those that aren't
            const __m128 some = _mm_cmpord_ps(finite, finite), aside = _mm_and_ps(_mm_sub_ps(these, _mm_set1_ps(from)), some);
            lows = _mm_min_ps(finite, lows), highs = _mm_max_ps(finite, highs); // it's the second one when the first is nan
            sums = _mm_add_ps(sums, aside), all_squares = _mm_add_ps(all_squares, _mm_mul_ps(aside, aside)), counts = _mm_add_ps(counts, _mm_and_ps(some, _mm_set1_ps(1.f)));
        }
        alignas(16) float each[5][4];
        _mm_store_ps(each[0], lows), _mm_store_ps(each[1], highs), _mm_store_ps(each[2], sums), _mm_store_ps(each[3], all_squares), _mm_store_ps(each[4], counts);
        for (int k = 0; k < 4; k++)
            low = smaller(low, each[0][k]), high = larger(high, each[1][k]), sum += each[2][k], squares += each[3][k], of += each[4][k];
    }
#endif
    for (; i < count; i++)
        if (const float aside = v[i] - from; std::isfinite(v[i]))
            low = smaller(low, v[i]), high = larger(high, v[i]), sum += aside, squares += aside * aside, of += 1.f;
    if (of == 0.f)
        return {};
    return { low, high, from + sum / of, larger(squares / of - sum / of * (sum / of), 0.f), of };
}

void t_plot_values::read(int from, int count, float* to) const {
    if (values.read)
        values.read((const unsigned char*)values.first + values.step * (size_t)from, values.step, count, to);
    else
        memcpy(to, (const float*)values.first + from, sizeof(float) * (size_t)count);
}

t_reach t_plot_values::look(int from, int count) const {
    if (!values.read)
        return reach_of((const float*)values.first + from, count);
    t_reach out;
    float some[block];
    for (int i = 0; i < count; i += block) {
        const int here = smaller(count - i, block);
        read(from + i, here, some);
        out.add(reach_of(some, here));
    }
    return out;
}

float t_plot_values::at(int i) const {
    float out = NAN;
    if (i >= 0 && i < values.count)
        read(i, 1, &out);
    return std::isfinite(out) ? out : NAN;
}

t_reach t_plot_values::of(int level, int i) const {
    const int64_t size = (int64_t)1 << level, from = (int64_t)i * size;
    if (i < 0 || from >= values.count)
        return {};
    if (level < known_from)
        return look((int)from, (int)smaller(size, (int64_t)values.count - from));
    return levels[smaller((size_t)(level - known_from), levels.size() - 1)][i]; // the last one is all of them
}

void t_plot_values::update(int from) {
    int first = from >> known_from, count = (values.count + block - 1) >> known_from;
    known = values.count;
    for (size_t level = 0; count > 0; level++) {
        if (levels.size() <= level)
            levels.emplace_back();
        std::vector<t_reach>& these = levels[level];
        these.resize((size_t)count);
        for (int i = first; i < count; i++)
            if (level == 0)
                these[i] = look(i * block, smaller(values.count - i * block, block));
            else {
                const std::vector<t_reach>& below = levels[level - 1];
                these[i] = below[(size_t)i * 2];
                if ((size_t)i * 2 + 1 < below.size())
                    these[i].add(below[(size_t)i * 2 + 1]);
            }
        if (count == 1) {
            levels.resize(level + 1);
            return;
        }
        first >>= 1, count = (count + 1) >> 1;
    }
    levels.clear();
}

void t_plot_values::follow(const t_numbers& now, uint64_t its_version, bool anew) {
    values = now;
    const int whole = smaller(known, values.count) >> known_from; // so many blocks should be what they were
    bool others = version != its_version || values.count < known || (anew && its_version == 0);
    version = its_version;
    if (!others && version == 0 && whole > 0) { // the first, the last, and some of those between them in turn
        constexpr int most = 256;
        const auto differs = [this](int i) { return !(levels[0][i] == look(i * block, block)); };
        others = differs(0) || differs(whole - 1);
        for (int i = 0; i < smaller(whole, most) && !others; i++)
            others = differs(looked_at = (looked_at + 1) % whole);
    }
    if (others)
        update(0);
    else if (values.count != known || known % block != 0)
        update(whole * block); // the last one isn't full, or wasn't
}
