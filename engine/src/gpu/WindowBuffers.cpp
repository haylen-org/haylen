#include "gpu/WindowBuffers.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

namespace haylen::gpu {

WindowBuffers::WindowBuffers(WindowTransactions& transactions, CloseFence close) : window(transactions), closeFence(close) {
    window.listen(this);
}

WindowBuffers::~WindowBuffers() {
    window.listen(nullptr);
    end();
}

void WindowBuffers::start() noexcept {
    {
        const std::scoped_lock guard(lock);
        forgetFences();
        ++generation;
        started = true;
        for (Buffer& buffer : buffers) {
            buffer.free = true;
        }
    }

    changed.notify_all();
}

void WindowBuffers::end() noexcept {
    const std::scoped_lock guard(lock);
    forgetFences();
    ++generation;
    started = false;
    for (Buffer& buffer : buffers) {
        buffer.free = false;
    }
}

bool WindowBuffers::acquire(std::uint64_t timeout, std::uint32_t& index) {
    std::unique_lock guard(lock);
    // clang-format off
    const auto ready = [this] {
        return started && window.isCommitted() && std::ranges::any_of(buffers, [](const Buffer& buffer) { return buffer.free; });
    };
    // clang-format on
    if (!changed.wait_for(guard, std::chrono::nanoseconds(timeout), ready)) {
        return false;
    }

    const auto found = std::ranges::find_if(buffers, [](const Buffer& buffer) { return buffer.free; });
    found->free = false;
    index = static_cast<std::uint32_t>(found - buffers.begin());
    return true;
}

void WindowBuffers::abandon(std::uint32_t index) noexcept {
    const std::scoped_lock guard(lock);
    buffers[index].free = true;
}

int WindowBuffers::takeFence(std::uint32_t index) noexcept {
    const std::scoped_lock guard(lock);
    return std::exchange(buffers[index].fence, -1);
}

std::uint32_t WindowBuffers::getId(std::uint32_t index) const noexcept {
    const std::scoped_lock guard(lock);
    return generation * kCount + index;
}

// A buffer of an older generation went with its memory, so only its fence remains to close.
void WindowBuffers::released(std::uint32_t id, int fence) noexcept {
    {
        const std::scoped_lock guard(lock);
        if (started && id / kCount == generation) {
            Buffer& buffer = buffers[id % kCount];
            closeFence(std::exchange(buffer.fence, fence));
            buffer.free = true;
            fence = -1;
        }
    }

    closeFence(fence);
    changed.notify_all();
}

// The lock orders the notice after a wait that read the state of the window before it changed, so that wait hears it.
void WindowBuffers::committed() noexcept {
    { const std::scoped_lock guard(lock); }

    changed.notify_all();
}

void WindowBuffers::forgetFences() noexcept {
    for (Buffer& buffer : buffers) {
        closeFence(std::exchange(buffer.fence, -1));
    }
}

} // namespace haylen::gpu
