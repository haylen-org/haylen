#include "platform/NativeEvents.hpp"

#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::platform {

// The owners of the process may outlive the listeners, so each one forgets the listener that it would remove.
NativeEvents::~NativeEvents() {
    for (auto& [id, listener] : listeners) {
        listener.ending.disconnect();
    }
}

// The owner takes the action outside the lock, since an owner that ended already runs it at once.
std::uint64_t NativeEvents::add(std::string_view event, const core::Lifetime& owner) {
    if (event.empty()) {
        throw std::invalid_argument("A native listener needs the name of the event that it hears.");
    }

    std::uint64_t listener = 0;
    {
        const std::scoped_lock lock(mutex);
        listener = nextListener++;
        listeners.emplace(listener, Listener{.event = std::string(event), .ending = {}});
        const auto [count, added] = counts.try_emplace(std::string(event), 0);
        ++count->second;
        if (added && onChange) {
            onChange();
        }
    }

    core::Connection ending = owner.onEnd([this, listener] { static_cast<void>(take(listener)); });
    const std::scoped_lock lock(mutex);
    const auto found = listeners.find(listener);
    if (found != listeners.end()) {
        found->second.ending = std::move(ending);
    }

    return listener;
}

void NativeEvents::remove(std::uint64_t listener) {
    std::optional<Listener> taken = take(listener);
    if (!taken) {
        throw std::invalid_argument(std::format("The native listener {} is not there, so it was removed already.", listener));
    }

    taken->ending.disconnect();
}

std::optional<NativeEvents::Listener> NativeEvents::take(std::uint64_t listener) {
    const std::scoped_lock lock(mutex);
    const auto found = listeners.find(listener);
    if (found == listeners.end()) {
        return std::nullopt;
    }

    Listener taken = std::move(found->second);
    listeners.erase(found);
    const auto count = counts.find(taken.event);
    if (--count->second == 0) {
        counts.erase(count);
        if (onChange) {
            onChange();
        }
    }

    return taken;
}

std::vector<std::string> NativeEvents::getNames() const {
    const std::scoped_lock lock(mutex);
    std::vector<std::string> names;
    names.reserve(counts.size());
    for (const auto& [name, count] : counts) {
        names.push_back(name);
    }

    return names;
}

void NativeEvents::attach(std::function<void()> changed) {
    const std::scoped_lock lock(mutex);
    onChange = std::move(changed);
}

void NativeEvents::detach() noexcept {
    const std::scoped_lock lock(mutex);
    onChange = nullptr;
}

} // namespace haylen::platform
