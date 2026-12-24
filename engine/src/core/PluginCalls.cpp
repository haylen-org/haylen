#include "haylen/core/PluginCalls.hpp"

#include <algorithm>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/FrameThread.hpp"

namespace haylen::core {

thread_local const PluginCalls::Call* PluginCalls::current = nullptr;

PluginCalls::Call::Call(PluginCalls& entered) {
    if (FrameThread::isCurrent()) {
        if (entered.isClosed()) {
            throw entered.makeRefusal();
        }

        return;
    }

    if ((entered.state.fetch_add(1, std::memory_order_acq_rel) & kClosed) != 0) {
        entered.leave();
        throw entered.makeRefusal();
    }

    counted = &entered;
    outer = current;
    current = this;
}

PluginCalls::Call::~Call() {
    if (counted != nullptr) {
        current = outer;
        counted->leave();
    }
}

PluginCalls::Wait::Wait(std::mutex& lock, std::condition_variable& condition) : mutex(lock), changed(condition), innermost(current) {
    for (const Call* call = innermost; call != nullptr; call = call->outer) {
        const std::scoped_lock joining(call->counted->waitsMutex);
        call->counted->waits.push_back(this);
    }
}

PluginCalls::Wait::~Wait() {
    for (const Call* call = innermost; call != nullptr; call = call->outer) {
        const std::scoped_lock leaving(call->counted->waitsMutex);
        std::erase(call->counted->waits, this);
    }
}

bool PluginCalls::Wait::isOver() const noexcept {
    for (const Call* call = innermost; call != nullptr; call = call->outer) {
        if (call->counted->isClosed()) {
            return true;
        }
    }

    return false;
}

// The lock lets a wait that read the calls as open reach its condition before the notification, which it would otherwise miss.
void PluginCalls::Wait::wake() const {
    { const std::scoped_lock lock(mutex); }
    changed.notify_all();
}

void PluginCalls::close() noexcept {
    std::uint32_t seen = state.fetch_or(kClosed, std::memory_order_acq_rel) | kClosed;
    {
        const std::scoped_lock lock(waitsMutex);
        std::ranges::for_each(waits, [](const Wait* wait) { wait->wake(); });
    }

    while (seen != kClosed) {
        state.wait(seen, std::memory_order_acquire);
        seen = state.load(std::memory_order_acquire);
    }
}

// Whoever calls the object holds the part of the engine that keeps these calls until the call returned, so the notification reaches them alive.
void PluginCalls::leave() noexcept {
    if (state.fetch_sub(1, std::memory_order_acq_rel) == (kClosed | 1U)) {
        state.notify_all();
    }
}

ContractError PluginCalls::makeRefusal() const {
    return ContractError(HAYLEN_RESULT_STALE, noun + " left before the app was done with it. Keep the plugin that adds it while the app loads files with it.");
}

} // namespace haylen::core
