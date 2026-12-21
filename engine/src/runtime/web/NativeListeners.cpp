#include "runtime/web/NativeListeners.hpp"

#include <format>
#include <stdexcept>

#include "platform/NativeRepliesService.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform::web {

void NativeListeners::add(std::string_view event) {
    if (listeners.contains(event)) {
        throw std::logic_error(std::format("The page already listens to the event \"{}\" for the web modules of plugins.", event));
    }

    const std::uint64_t listener = Process::getCurrent().getNativeReplies().getNativeEvents().add(event);
    listeners.emplace(event, listener);
}

void NativeListeners::remove(std::string_view event) {
    const auto found = listeners.find(event);
    if (found == listeners.end()) {
        throw std::logic_error(std::format("The page does not listen to the event \"{}\" for the web modules of plugins.", event));
    }

    Process::getCurrent().getNativeReplies().getNativeEvents().remove(found->second);
    listeners.erase(found);
}

} // namespace haylen::platform::web
