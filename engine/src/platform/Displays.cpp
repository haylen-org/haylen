#include "haylen/platform/Displays.hpp"

#include <algorithm>
#include <utility>

#include "haylen/core/EventBus.hpp"

namespace haylen::platform {

Displays::Displays(Window& source, core::EventBus& bus) : window(source), events(bus), displays(source.getDisplays()), windowDisplay(source.getDisplayId()), unlisted(source.hasUnlistedDisplays()) {}

std::span<const Display> Displays::getAll() const noexcept {
    return displays;
}

const Display* Displays::find(std::string_view id) const noexcept {
    const auto found = std::ranges::find(displays, id, &Display::id);
    return found != displays.end() ? &*found : nullptr;
}

const Display& Displays::getPrimary() const noexcept {
    const auto primary = std::ranges::find_if(displays, &Display::primary);
    return primary != displays.end() ? *primary : displays.front();
}

const Display& Displays::getWindowDisplay() const noexcept {
    const Display* found = find(windowDisplay);
    return found != nullptr ? *found : getPrimary();
}

void Displays::requestEveryScreen(std::function<void(SystemAnswer answer)> callback) {
    window.requestEveryScreen(std::move(callback));
}

void Displays::refresh() {
    const std::vector<Display> previous = std::exchange(displays, window.getDisplays());
    unlisted = window.hasUnlistedDisplays();
    for (const Display& display : previous) {
        if (find(display.id) == nullptr) {
            events.emit(DisplayDisconnected{.display = display.id, .name = display.name});
        }
    }

    for (const Display& display : displays) {
        const auto known = std::ranges::find(previous, display.id, &Display::id);
        if (known == previous.end()) {
            events.emit(DisplayConnected{.display = display.id, .name = display.name});
        } else if (*known != display) {
            events.emit(DisplayChanged{.display = display.id, .name = display.name});
        }
    }

    refreshWindowDisplay();
}

void Displays::refreshWindowDisplay() {
    std::string display = window.getDisplayId();
    if (display != windowDisplay) {
        windowDisplay = std::move(display);
        events.emit(WindowDisplayChanged{.display = windowDisplay});
    }
}

void Displays::registerEvents(core::TypeRegistry& types) {
    types.add<DisplayConnected>();
    types.add<DisplayDisconnected>();
    types.add<DisplayChanged>();
    types.add<WindowDisplayChanged>();
}

} // namespace haylen::platform
