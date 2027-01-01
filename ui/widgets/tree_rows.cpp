#include "../ui.h"
#include "tree_rows.h"
#include <algorithm>
#include <bit>
#include <utility>

using namespace mira;
using namespace mira::widgets;

static constexpr int deepest = 1000; // as many can be open in each other

t_id t_tree_rows::id_of(void* row, t_id in, int index) const {
    static t_table_value value;
    const t_table_get* const key = source->key ? source->key : source->number || source->show->kind == t_table_value::nothing ? nullptr : source->show;
    if (!key)
        return hash_of(source->number ? (int64_t)source->number(row) : (int64_t)index, in);
    (*key)(row, &value);
    if (value.kind == t_table_value::text)
        return hash_bytes(value.shown.data(), value.shown.size(), in);
    return hash_of(value.type >= t_table_value::single_precision ? std::bit_cast<int64_t>(value.fraction) : value.integer, in);
}

bool t_tree_rows::is_open(t_id in, t_known one, void* row) const { // whether it's meant to be
    if (source->is_open)
        return source->is_open(*source, row);
    const auto here = opened.find(in);
    return here != opened.end() && std::any_of(here->second.begin(), here->second.end(), [one](const t_known& it) { return it.id == one.id && it.index == one.index; });
}

bool t_tree_rows::is_open(const t_one& one) const { return can_open(one) && is_open(one.in, { one.id, one.index }, one.row); }

bool t_tree_rows::can_open(const t_one& one) const {
    if (one.opened >= 0 || one.depth >= deepest)
        return one.opened >= 0;
    if (!source->opens)
        return source->count(*source, one.row) > 0;
    static t_table_value value;
    (*source->opens)(one.row, &value);
    return value.integer != 0;
}

void* t_tree_rows::where(int branch) { // the app's row that it is, null for the first one and when it's gone
    static std::vector<int> down;
    down.clear();
    int from = branch;
    for (; from > 0; from = branches[from].parent) {
        while (!way.empty() && way.back().branch > from)
            way.pop_back();
        if (!way.empty() && way.back().branch == from)
            break;
        down.push_back(from);
    }
    void* row = from > 0 ? way.back().row : nullptr;
    for (size_t i = down.size(); i-- > 0;) {
        const int index = branches[down[i]].index;
        if (index >= source->count(*source, row)) {
            stale = true;
            return nullptr;
        }
        row = source->row(*source, row, index);
        way.push_back({ down[i], row });
    }
    return row;
}

t_tree_rows::t_one t_tree_rows::one_of(int branch, int index, void* row) const {
    const t_branch& in = branches[branch];
    t_one out = { .row = row, .in = in.id, .branch = branch, .index = index, .depth = in.depth, .at = in.at + 1 + index };
    out.id = id_of(row, in.id, index);
    for (int i = branch + 1; i < branch + in.branches && branches[i].index <= index; i += branches[i].branches) {
        if (branches[i].index == index)
            out.opened = i;
        else
            out.at += branches[i].rows;
    }
    return out;
}

t_tree_rows::t_one t_tree_rows::at(int at) {
    if (at < 0 || at >= count())
        return {};
    const auto next = std::partition_point(branches.begin(), branches.end(), [at](const t_branch& one) { return one.at < at; });
    int in = (int)(next - branches.begin()) - 1, before = -1; // the last open one over it, or what that's in
    for (; at > branches[in].at + branches[in].rows; in = branches[in].parent)
        before = in;
    const int index = before < 0 ? at - branches[in].at - 1 : branches[before].index + at - branches[before].at - branches[before].rows;
    void* const inside = where(in);
    if ((in > 0 && !inside) || index >= source->count(*source, inside)) {
        stale = true;
        return {};
    }
    void* const row = source->row(*source, inside, index);
    return { .row = row, .id = id_of(row, branches[in].id, index), .in = branches[in].id, .branch = in, .index = index, .depth = branches[in].depth, .at = at,
        .opened = next != branches.end() && next->at == at ? (int)(next - branches.begin()) : -1 };
}

t_tree_rows::t_one t_tree_rows::find(t_id in, t_id one, int around) {
    const auto it = std::find_if(branches.begin(), branches.end(), [in](const t_branch& branch) { return branch.id == in; });
    if (it == branches.end())
        return {};
    const int branch = (int)(it - branches.begin());
    void* const inside = where(branch);
    if (branch > 0 && !inside)
        return {};
    std::vector<t_known> those = { { one, around } };
    locate(&those, in, inside, source->count(*source, inside));
    const int index = those[0].index;
    return index < 0 ? t_one() : one_of(branch, index, source->row(*source, inside, index));
}

t_tree_rows::t_one t_tree_rows::find(const void* row) {
    for (int i = 0; i < (int)branches.size(); i++) {
        void* const inside = where(i);
        const int all = i > 0 && !inside ? 0 : source->count(*source, inside);
        for (int k = 0; k < all; k++)
            if (source->row(*source, inside, k) == row)
                return one_of(i, k, (void*)row);
    }
    return {};
}

t_tree_rows::t_one t_tree_rows::closed_over(t_id in) {
    const auto it = std::find_if(before.begin(), before.end(), [in](const t_branch& branch) { return branch.id == in; });
    for (int i = (int)(it - before.begin()); i > 0 && i < (int)before.size(); i = before[i].parent)
        if (const t_one one = find(before[before[i].parent].id, before[i].id, before[i].index); one.row)
            return one.opened < 0 && can_open(one) ? one : t_one();
    return {};
}

void t_tree_rows::locate(std::vector<t_known>* those, t_id in, void* row, int count) const { // finds out where they are now, -1 is for those that are gone
    const auto is_at = [&](int index, t_id one) { return index >= 0 && index < count && id_of(source->row(*source, row, index), in, index) == one; };
    std::unordered_map<t_id, t_known*> lost;
    int from = count;
    for (t_known& one : *those)
        if (!is_at(one.index, one.id)) {
            from = clamp(one.index, 0, from);
            one.index = -1;
            lost[one.id] = &one;
        }
    for (int away = 0; !lost.empty() && (from + away < count || from - away >= 0); away++) // mostly there are some more before them now, or less
        for (const int index : { from + away, from - away })
            if (index >= 0 && index < count)
                if (const auto it = lost.find(id_of(source->row(*source, row, index), in, index)); it != lost.end()) {
                    it->second->index = index;
                    lost.erase(it);
                }
}

void t_tree_rows::find_again(std::vector<t_known>* those, t_id was, t_id in, void* row) { // some in this row, whose id was that when they were found the last time and is in now
    const int count = source->count(*source, row);
    locate(those, was, row, count);
    for (t_known& one : *those) {
        if (one.index < 0 && !source->opens) { // it has another name when what's in it is where it was. with opens those that are closed can't be asked for that
            const auto it = std::find_if(before.begin(), before.end(), [&](const t_branch& branch) { return branch.id == one.id; });
            const void* const inside = it != before.end() ? it->inside : nullptr;
            for (int i = 0; i < count && inside && one.index < 0; i++)
                if (void* const other = source->row(*source, row, i); source->count(*source, other) > 0 && source->row(*source, other, 0) == inside)
                    one.index = i;
        }
        if (one.index < 0) {
            forget(one.id);
            continue;
        }
        void* const it = source->row(*source, row, one.index);
        const t_id old = std::exchange(one.id, id_of(it, in, one.index));
        const auto here = one.id != old ? opened.find(old) : opened.end();
        if (here == opened.end())
            continue;
        std::vector<t_known> in_it = std::move(here->second);
        opened.erase(here);
        find_again(&in_it, old, one.id, it);
        opened[one.id] = std::move(in_it);
    }
    std::erase_if(*those, [](const t_known& one) { return one.index < 0; });
}

void t_tree_rows::forget(t_id one) { // and what was open in it
    const auto those = opened.find(one);
    if (those == opened.end())
        return;
    const std::vector<t_known> in_it = std::move(those->second);
    opened.erase(those);
    for (const t_known& it : in_it)
        forget(it.id);
}

void t_tree_rows::add(t_id one, int parent, int index, int at, void* row) { // that branch and all that are in it
    const int here = (int)branches.size(), count = larger(source->count(*source, row), 0), depth = parent < 0 ? 0 : branches[parent].depth + 1;
    branches.push_back({ .id = one, .at = at, .parent = parent, .depth = depth, .index = index, .count = count, .inside = count > 0 ? source->row(*source, row, 0) : nullptr });
    int rows = count;
    const auto add_one = [&](int i, t_id its, void* in_it) {
        if (source->count(*source, in_it) <= 0)
            return;
        const int next = (int)branches.size();
        add(its, here, i, at + 1 + i + rows - count, in_it);
        rows += branches[next].rows;
    };
    if (depth < deepest && count > 0 && source->is_open)
        for (int i = 0; i < count; i++) {
            void* const in_it = source->row(*source, row, i);
            if (source->is_open(*source, in_it) || (closing.in == one && id_of(in_it, one, i) == closing.one.id))
                add_one(i, id_of(in_it, one, i), in_it);
        }
    else if (depth < deepest && count > 0) { // without any they may be on their way, the same ones are open then
        std::vector<t_known> those;
        if (const auto known = opened.find(one); known != opened.end()) {
            those = std::move(known->second);
            find_again(&those, one, one, row);
        }
        std::vector<t_known> all = those;
        if (closing.in == one) {
            locate(&(all = { closing.one }), one, row, count);
            all.insert(all.end(), those.begin(), those.end());
        }
        std::sort(all.begin(), all.end(), [](const t_known& a, const t_known& b) { return a.index < b.index; });
        for (const t_known& it : all)
            if (it.index >= 0)
                add_one(it.index, it.id, source->row(*source, row, it.index));
        if (!those.empty())
            opened[one] = std::move(those);
        else
            opened.erase(one);
    }
    branches[here].rows = rows;
    branches[here].branches = (int)branches.size() - here;
}

void t_tree_rows::renew() {
    way.clear();
    before.swap(branches);
    branches.clear();
    add(id, -1, 0, -1, nullptr);
    stale = false;
}

bool t_tree_rows::changed(int i) {
    void* const row = where(i);
    t_branch& one = branches[i];
    if ((i > 0 && (!row || id_of(row, branches[one.parent].id, one.index) != one.id)) || source->count(*source, row) != one.count)
        return true;
    one.inside = one.count > 0 ? source->row(*source, row, 0) : nullptr;
    return false;
}

bool t_tree_rows::changed(const t_one& one) { // whether the app opened or closed it, or has something else in it
    if (!one.row)
        return true;
    const bool open = one.id == closing.one.id || (one.depth < deepest && is_open(one.in, { one.id, one.index }, one.row) && source->count(*source, one.row) > 0);
    return open != (one.opened >= 0) || (one.opened >= 0 && changed(one.opened));
}

bool t_tree_rows::follow(const t_tree_source& from, t_id tree, t_span shown, t_span cut, bool only_shows) {
    source = &from, id = tree;
    way.clear();
    if (only_shows)
        return false;
    stale |= branches.empty() || from.version != version || from.count(from, nullptr) != branches[0].count;
    version = from.version;
    for (int i = shown.from; i < shown.to && i < count() && !stale; i++) {
        if (i >= cut.from && i < cut.to) {
            i = cut.to - 1;
            continue;
        }
        const t_one one = at(i);
        stale |= changed(one);
        for (int in = i == shown.from ? one.branch : 0; in > 0 && !stale; in = branches[in].parent)
            stale = changed(in);
    }
    // and some of the others, in turn
    const int most = from.version == 0 ? 500 : 0;
    for (int i = 0; i < most && i < (int)branches.size() && !stale; i++)
        stale = changed(looked_at = (looked_at + 1) % (int)branches.size());
    for (int i = 0; i < most && i < count() && from.is_open && !stale; i++)
        stale = changed(at(row_looked_at = (row_looked_at + 1) % count()));
    if (!stale)
        return false;
    renew();
    return true;
}

void t_tree_rows::open(const t_one& one, bool on) {
    closing = {};
    if (!on && one.opened >= 0)
        closing = { one.in, { one.id, one.index } };
    if (source->is_open)
        source->is_open(*source, one.row) = on;
    else {
        std::vector<t_known>& here = opened[one.in];
        std::erase_if(here, [&](const t_known& it) { return it.id == one.id && it.index == one.index; });
        if (on)
            here.push_back({ one.id, one.index });
    }
    renew();
}

void t_tree_rows::closed() {
    if (closing.one.id == 0)
        return;
    closing = {};
    renew();
}
