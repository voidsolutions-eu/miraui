#include "loading.h"
#include <algorithm>
#include <deque>
#ifdef __EMSCRIPTEN__
#include <emscripten/eventloop.h>
#include <utility>
#else
#include <chrono>
#include <future>
#include <mutex>
#include <thread>
#endif

using namespace mira::loading;

static std::deque<std::shared_ptr<t_job>> queue;

static bool make(t_job& job) {
    int state = t_job::waiting;
    if (!job.state.compare_exchange_strong(state, t_job::begun))
        return false;
    job.work();
    job.work = nullptr; // and what it took along
    job.state = t_job::done;
    job.state.notify_all();
    return true;
}

static bool make_and_say_so(const std::shared_ptr<t_job>& job) { // false when somebody else has begun, or it isn't needed anymore
    if (!make(*job))
        return false;
    if (job->then)
        job->then();
    return true;
}

#ifdef __EMSCRIPTEN__ // the browser gets a turn between two of them, for a frame
static bool comes_back = false;

static void work() {
    if (!std::exchange(comes_back, true))
        emscripten_set_timeout([](void*) {
            comes_back = false;
            if (next() && !queue.empty())
                work();
        }, 0.0, nullptr);
}

void mira::loading::start(const std::shared_ptr<t_job>& job, bool first) {
    if (!first) {
        queue.push_back(job);
        work();
        return;
    }
    make_and_say_so(job); // it's quick, so it's there right away
}

bool mira::loading::next() {
    while (!queue.empty()) {
        const std::shared_ptr<t_job> job = std::move(queue.front());
        queue.pop_front();
        if (make_and_say_so(job))
            return true;
    }
    return false;
}

void mira::loading::end() { queue.clear(); }
#else
static std::mutex guard; // of the queue and what's below
static int working = 0;  // of the threads. they end once nothing's left, so an app that's running has none
namespace {
    struct t_threads {
        std::vector<std::future<void>> list;
        ~t_threads() { end(); } // the app may leave without platform::destroy()
    };
}
static t_threads threads;

static void work() {
    for (;;) {
        std::shared_ptr<t_job> job;
        {
            const std::lock_guard lock(guard);
            if (queue.empty()) {
                working--;
                return;
            }
            job = std::move(queue.front());
            queue.pop_front();
        }
        make_and_say_so(job);
    }
}

void mira::loading::start(const std::shared_ptr<t_job>& job, bool first) {
    static const int most = std::clamp((int)std::thread::hardware_concurrency() - 1, 1, 4); // the app needs one too
    const std::lock_guard lock(guard);
    queue.insert(first ? queue.begin() : queue.end(), job);
    if (working == most)
        return;
    std::erase_if(threads.list, [](const std::future<void>& thread) { return thread.wait_for(std::chrono::seconds(0)) == std::future_status::ready; });
    try {
        threads.list.push_back(std::async(std::launch::async, work));
        working++;
    }
    catch (const std::system_error&) {} // there can't be more of them, finish() makes what's left
}

void mira::loading::end() {
    {
        const std::lock_guard lock(guard);
        queue.clear();
    }
    threads.list.clear(); // waits for them
}
#endif

void mira::loading::finish(t_job& job) {
    make(job);
    job.state.wait(t_job::begun);
}

void mira::loading::stop(t_job& job) {
    int state = t_job::waiting;
    job.state.compare_exchange_strong(state, t_job::done);
}
