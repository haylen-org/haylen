#include "runtime/android/MessageQueue.hpp"

#include <sys/eventfd.h>
#include <unistd.h>

#include <stdexcept>
#include <utility>

namespace haylen::platform::android {

MessageQueue::MessageQueue() : items(kInitialCapacity), descriptor(eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK)) {
    if (descriptor < 0) {
        throw std::runtime_error("The frame thread of the activity could not create the descriptor that wakes it.");
    }
}

MessageQueue::~MessageQueue() {
    close(descriptor);
}

// Only the first message of an empty queue wakes the frame thread, which takes every message that waits.
std::uint64_t MessageQueue::push(const Payload& payload) {
    std::uint64_t sequence = 0;
    bool wasEmpty = false;
    {
        const std::scoped_lock lock(mutex);
        if (count == items.size()) {
            grow();
        }

        sequence = ++pushed;
        wasEmpty = count == 0;
        items[(head + count) % items.size()] = {.sequence = sequence, .payload = payload};
        ++count;
    }

    if (wasEmpty) {
        const std::uint64_t wake = 1;
        static_cast<void>(write(descriptor, &wake, sizeof(wake)));
    }

    return sequence;
}

void MessageQueue::quiet() noexcept {
    std::uint64_t wakes = 0;
    static_cast<void>(read(descriptor, &wakes, sizeof(wakes)));
}

bool MessageQueue::pop(Message& message) {
    const std::scoped_lock lock(mutex);
    if (count == 0) {
        return false;
    }

    message = std::move(items[head]);
    head = (head + 1) % items.size();
    --count;
    handledMessages.take(message.sequence);
    return true;
}

bool MessageQueue::isEnding() {
    const std::scoped_lock lock(mutex);
    for (std::size_t index = 0; index < count; ++index) {
        const Payload& payload = items[(head + index) % items.size()].payload;
        const Signal* signal = std::get_if<Signal>(&payload);
        if (std::holds_alternative<Detached>(payload) || (signal != nullptr && *signal == Signal::WindowDestroyed)) {
            return true;
        }
    }

    return false;
}

void MessageQueue::grow() {
    std::vector<Message> grown(items.size() * 2);
    for (std::size_t index = 0; index < count; ++index) {
        grown[index] = std::move(items[(head + index) % items.size()]);
    }

    items = std::move(grown);
    head = 0;
}

} // namespace haylen::platform::android
