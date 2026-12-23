#include "support/ThreadExecutor.hpp"

#include "haylen/core/ExecutorClient.hpp"

namespace haylen::test {

ThreadExecutor::ThreadExecutor() : worker([this](const std::stop_token& stopping) { serve(stopping); }) {}

std::uint32_t ThreadExecutor::getWorkerCount(core::JobsClient::Pool) noexcept {
    return kWorkers;
}

void ThreadExecutor::post(core::JobsClient::Pool pool, HaylenCallback turn) {
    const std::scoped_lock lock(mutex);
    waiting.push_back({.pool = pool, .callback = turn});
    ++posted;
    changed.notify_all();
}

std::size_t ThreadExecutor::getPosted() const {
    const std::scoped_lock lock(mutex);
    return posted;
}

std::size_t ThreadExecutor::getReleased() const {
    const std::scoped_lock lock(mutex);
    return released;
}

// A stop wakes the wait, and the turns that still wait then go back without running.
void ThreadExecutor::serve(const std::stop_token& stopping) {
    std::unique_lock lock(mutex);
    while (changed.wait(lock, stopping, [this] { return !waiting.empty(); })) {
        const Turn next = waiting.front();
        waiting.pop_front();
        lock.unlock();
        run(next);
        lock.lock();
    }

    for (const Turn& left : waiting) {
        ++released;
        left.callback.release(left.callback.user);
    }

    waiting.clear();
}

// The count of released turns grows before the release, so a test that saw its job system stop finds every turn counted.
void ThreadExecutor::run(const Turn& turn) {
    const HaylenCoreExecutorTurn arguments = core::ExecutorClient::Turn::toC({.pool = turn.pool, .next = nullptr});
    turn.callback.invoke(turn.callback.user, &arguments.header, nullptr);
    {
        const std::scoped_lock lock(mutex);
        ++released;
    }

    turn.callback.release(turn.callback.user);
}

} // namespace haylen::test
