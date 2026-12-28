#include "haylen/platform/Displays.hpp"

#include <algorithm>
#include <utility>

#include "haylen/core/EventBus.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "platform/ContractDisplays.hpp"
#include "platform/ProvidedDisplays.hpp"

namespace haylen::platform {

Displays::Displays(SystemDisplaysClient source, ProvidedDisplays& provided, core::EventBus& bus) : system(source), plugins(provided), events(bus), displays(read()), windowDisplay(source.getWindowDisplayId()), unlisted(source.hasUnlistedDisplays()) {
    plugins.attach(*this);
}

Displays::~Displays() {
    plugins.detach(*this);
}

std::vector<Display> Displays::read() const {
    std::vector<Display> all = ContractDisplays::read(system);
    for (const Provided& entry : plugins.getAll()) {
        if (!entry.waiting) {
            all.push_back(entry.display);
        }
    }

    return all;
}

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

void Displays::requestEveryScreen(std::function<void(SystemAnswer answer)> callback, core::Lifetime owner) {
    system.requestEveryScreen(ContractAnswers::make(owner.guard(std::move(callback))));
}

void Displays::refresh() {
    const std::vector<Display> previous = std::exchange(displays, read());
    plugins.listWaiting();
    unlisted = system.hasUnlistedDisplays();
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
    std::string display(system.getWindowDisplayId());
    if (display != windowDisplay) {
        windowDisplay = std::move(display);
        events.emit(WindowDisplayChanged{.display = windowDisplay});
    }
}

void Displays::addEvents(core::TypeRegistry& types) {
    types.add<DisplayConnected>();
    types.add<DisplayDisconnected>();
    types.add<DisplayChanged>();
    types.add<WindowDisplayChanged>();
}

} // namespace haylen::platform
