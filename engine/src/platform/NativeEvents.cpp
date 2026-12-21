#include "platform/NativeEvents.hpp"

#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::platform {

std::uint64_t NativeEvents::add(std::string_view event) {
    if (event.empty()) {
        throw std::invalid_argument("A native listener needs the name of the event that it hears.");
    }

    const std::scoped_lock lock(mutex);
    const std::uint64_t listener = nextListener++;
    listeners.emplace(listener, std::string(event));
    const auto [count, added] = counts.try_emplace(std::string(event), 0);
    ++count->second;
    if (added && onChange) {
        onChange();
    }

    return listener;
}

void NativeEvents::remove(std::uint64_t listener) {
    const std::scoped_lock lock(mutex);
    const auto found = listeners.find(listener);
    if (found == listeners.end()) {
        throw std::invalid_argument(std::format("The native listener {} is not there, so it was removed already.", listener));
    }

    const auto count = counts.find(found->second);
    listeners.erase(found);
    if (--count->second > 0) {
        return;
    }

    counts.erase(count);
    if (onChange) {
        onChange();
    }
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
