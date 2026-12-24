#include "support/LoopbackPeer.hpp"

#include <algorithm>
#include <tuple>
#include <utility>

#include "varn/runtime/EventLoop.h"
#include "varn/runtime/Scheduler.h"
#include "varn/socket/SocketTransport.h"

namespace haylen::test {

LoopbackPeer::LoopbackPeer(varn::runtime::Scheduler& eventLoop, std::shared_ptr<varn::socket::TcpConnection> accepted) : scheduler(eventLoop), connection(std::move(accepted)) {}

std::optional<std::string> LoopbackPeer::read(std::size_t maxBytes, std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    std::unique_lock lock(state->mutex);
    if (state->buffer.empty() && !fill(lock, maxBytes, deadline)) {
        return std::nullopt;
    }

    return take(std::min(maxBytes, state->buffer.size()));
}

std::optional<std::string> LoopbackPeer::readUntil(std::string_view delimiter, std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    std::unique_lock lock(state->mutex);
    std::size_t found = state->buffer.find(delimiter);
    while (found == std::string::npos) {
        if (!fill(lock, kChunk, deadline)) {
            return std::nullopt;
        }

        found = state->buffer.find(delimiter);
    }

    return take(found + delimiter.size());
}

std::optional<std::string> LoopbackPeer::readExactly(std::size_t size, std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    std::unique_lock lock(state->mutex);
    while (state->buffer.size() < size) {
        if (!fill(lock, std::max(kChunk, size - state->buffer.size()), deadline)) {
            return std::nullopt;
        }
    }

    return take(size);
}

bool LoopbackPeer::write(std::string bytes) {
    // clang-format off
    return runOnLoop(scheduler, [target = connection, data = std::move(bytes)](std::function<void(bool)> done) mutable {
        target->sendAsync(std::move(data), [done = std::move(done)](bool ok, const varn::socket::Error&) { done(ok); });
    });
    // clang-format on
}

void LoopbackPeer::shutdownSend() {
    // clang-format off
    std::ignore = runOnLoop(scheduler, [target = connection](std::function<void(bool)> done) {
        target->shutdownSendAsync([done = std::move(done)](bool ok, const varn::socket::Error&) { done(ok); });
    });
    // clang-format on
}

// The peer ends before the connection closes, so a read that waits for the client returns at once.
void LoopbackPeer::close() {
    {
        const std::scoped_lock lock(state->mutex);
        state->ended = true;
    }

    state->changed.notify_all();
    // clang-format off
    std::ignore = runOnLoop(scheduler, [target = connection](std::function<void(bool)> done) {
        target->close();
        done(true);
    });
    // clang-format on
}

bool LoopbackPeer::hasEnded() const {
    const std::scoped_lock lock(state->mutex);
    return state->ended;
}

bool LoopbackPeer::fill(std::unique_lock<std::mutex>& lock, std::size_t maxBytes, std::chrono::steady_clock::time_point deadline) {
    const std::size_t before = state->buffer.size();
    if (!state->ended && !state->receiving) {
        state->receiving = true;
        // clang-format off
        scheduler.mainLoop().post([target = connection, shared = state, maxBytes] {
            target->receiveAsync(static_cast<int>(maxBytes), [shared](bool ok, std::string data, const varn::socket::Error&) {
                {
                    const std::scoped_lock received(shared->mutex);
                    shared->receiving = false;
                    if (ok && !data.empty()) {
                        shared->buffer += data;
                    } else {
                        shared->ended = true;
                    }
                }

                shared->changed.notify_all();
            });
        });
        // clang-format on
    }

    state->changed.wait_until(lock, deadline, [this, before] { return state->buffer.size() > before || state->ended; });
    return state->buffer.size() > before;
}

std::string LoopbackPeer::take(std::size_t size) {
    std::string taken = state->buffer.substr(0, size);
    state->buffer.erase(0, size);
    return taken;
}

bool LoopbackPeer::runOnLoop(varn::runtime::Scheduler& eventLoop, std::function<void(std::function<void(bool)> done)> work) {
    const auto outcome = std::make_shared<Outcome>();
    // clang-format off
    eventLoop.mainLoop().post([work = std::move(work), outcome] {
        work([outcome](bool ok) {
            {
                const std::scoped_lock lock(outcome->mutex);
                outcome->result = ok;
            }

            outcome->settled.notify_all();
        });
    });
    // clang-format on

    std::unique_lock lock(outcome->mutex);
    outcome->settled.wait_for(lock, kWait, [&outcome] { return outcome->result.has_value(); });
    return outcome->result.value_or(false);
}

} // namespace haylen::test
