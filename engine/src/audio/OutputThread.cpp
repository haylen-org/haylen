#include "audio/OutputThread.hpp"

#include <thread>
#include <utility>

#include "haylen/port/Contract.hpp"

namespace haylen::audio {

OutputThread::~OutputThread() {
    if (state == nullptr) {
        return;
    }

    {
        const std::scoped_lock lock(state->mutex);
        state->ended = true;
    }
    state->changed.notify_all();
}

void OutputThread::post(std::function<void()> call) {
    if (!port::Contract::hasThreads()) {
        call();
        return;
    }

    if (state == nullptr) {
        auto made = std::make_shared<State>();
        std::thread([made] { run(*made); }).detach();
        state = std::move(made);
    }

    {
        const std::scoped_lock lock(state->mutex);
        state->calls.push_back(std::move(call));
    }
    state->changed.notify_all();
}

bool OutputThread::finish(std::chrono::steady_clock::duration bound) {
    if (state == nullptr) {
        return true;
    }

    std::unique_lock lock(state->mutex);
    return state->changed.wait_for(lock, bound, [this] { return state->calls.empty() && !state->running; });
}

void OutputThread::run(State& state) {
    std::unique_lock lock(state.mutex);
    for (;;) {
        state.changed.wait(lock, [&state] { return state.ended || !state.calls.empty(); });
        if (state.calls.empty()) {
            return;
        }

        // The call goes with everything that it holds before the next one counts as reached, so whoever waits finds nothing of it left.
        std::function<void()> call = std::move(state.calls.front());
        state.calls.pop_front();
        state.running = true;
        lock.unlock();
        call();
        call = nullptr;
        lock.lock();
        state.running = false;
        state.changed.notify_all();
    }
}

} // namespace haylen::audio
