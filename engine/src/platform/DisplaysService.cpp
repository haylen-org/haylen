#include "platform/DisplaysService.hpp"

#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/platform/Displays.hpp"
#include "platform/ProvidedDisplays.hpp"

namespace haylen::platform {

// A display that `Displays` refuses, such as one whose id another display has, fails the call as invalid with the sentence of `Displays`.
HaylenHandle DisplaysService::add(const DisplaysClient::Description& description, HaylenOwner owner) {
    const core::Lifetime lifetime = owners.toLifetime(owner);
    try {
        return plugins.add(toDisplay(description), toSurface(description), lifetime);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void DisplaysService::update(HaylenHandle display, const DisplaysClient::Description& description) {
    const std::string& id = requireId(display);
    if (description.id != id) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The display \"{}\" keeps its id for as long as it lives, so its description never names \"{}\".", id, description.id));
    }

    plugins.update(toDisplay(description), toSurface(description).size);
}

void DisplaysService::setPresence(HaylenHandle display, DisplaysClient::Presence presence) {
    plugins.setForeground(requireId(display), presence == DisplaysClient::Presence::Foreground);
}

void DisplaysService::postInput(HaylenHandle display, const DisplaysClient::Input& input) {
    plugins.postInput(requireId(display), toEvent(input));
}

void DisplaysService::remove(HaylenHandle display) {
    plugins.remove(display);
}

Display DisplaysService::toDisplay(const DisplaysClient::Description& description) {
    if (description.pixelDensity <= 0.0F || !std::isfinite(description.pixelDensity)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The display \"{}\" needs a pixel density above 0, the pixels in a point of the display.", description.id));
    }

    const bool knowsHeadroom = description.headroom != 0.0F;
    if (knowsHeadroom && (description.headroom < 1.0F || !std::isfinite(description.headroom))) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The display \"{}\" needs a headroom of 1 or more, the brightest light that it shows as a multiple of the white of standard content, or 0 when the plugin does not know it.", description.id));
    }

    if (description.bounds.width <= 0.0F || description.bounds.height <= 0.0F) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The display \"{}\" needs bounds with an area.", description.id));
    }

    Display display{.id = std::string(description.id), .name = std::string(description.name), .bounds = description.bounds, .workArea = description.workArea, .pixelDensity = description.pixelDensity, .refreshRate = description.refreshRate, .headroom = knowsHeadroom ? description.headroom : 1.0F};
    display.plugin = std::string(description.plugin);
    if (description.appearance == DisplaysClient::Appearance::Light) {
        display.appearance = Theme::Light;
    } else if (description.appearance == DisplaysClient::Appearance::Dark) {
        display.appearance = Theme::Dark;
    }

    return display;
}

// The surface covers the bounds of the display in its pixels.
gpu::Surface DisplaysService::toSurface(const DisplaysClient::Description& description) {
    gpu::Surface surface;
    const int width = static_cast<int>(std::lround(description.bounds.width * description.pixelDensity));
    const int height = static_cast<int>(std::lround(description.bounds.height * description.pixelDensity));
    surface.size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height};
    void* handle = reinterpret_cast<void*>(static_cast<std::uintptr_t>(description.surface));
    if (handle == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The display \"{}\" needs the native handle of its surface.", description.id));
    }

    if (description.surfaceKind == DisplaysClient::SurfaceKind::MetalLayer) {
        surface.kind = gpu::SurfaceKind::MetalLayer;
        surface.layer = handle;
    } else {
        surface.kind = gpu::SurfaceKind::Android;
        surface.window = handle;
    }

    return surface;
}

Event DisplaysService::toEvent(const DisplaysClient::Input& input) {
    Event event{.position = input.position};
    if (input.kind == DisplaysClient::InputKind::Scroll) {
        event.type = Event::Type::MouseScroll;
        event.scroll = input.scroll;
        event.preciseScroll = input.precise;
        event.scrollPhase = toPhase(input.phase);
        return event;
    }

    const std::optional<input::Key> key = core::EnumNames<input::Key>::fromName(input.key);
    if (!key) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The key \"{}\" is no key of the engine. Name a key as the scripts name it, such as \"up\" or \"enter\".", input.key));
    }

    event.type = input.kind == DisplaysClient::InputKind::KeyDown ? Event::Type::KeyDown : Event::Type::KeyUp;
    event.key = *key;
    return event;
}

Event::ScrollPhase DisplaysService::toPhase(DisplaysClient::ScrollPhase phase) noexcept {
    switch (phase) {
    case DisplaysClient::ScrollPhase::Began:
        return Event::ScrollPhase::Began;
    case DisplaysClient::ScrollPhase::Changed:
        return Event::ScrollPhase::Changed;
    case DisplaysClient::ScrollPhase::Ended:
        return Event::ScrollPhase::Ended;
    case DisplaysClient::ScrollPhase::Momentum:
        return Event::ScrollPhase::Momentum;
    case DisplaysClient::ScrollPhase::None:
        return Event::ScrollPhase::None;
    }

    return Event::ScrollPhase::None;
}

const std::string& DisplaysService::requireId(HaylenHandle display) const {
    const std::string* id = plugins.findId(display);
    if (id == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "The display was removed or its owner ended. Add it with \"add\" first.");
    }

    return *id;
}

} // namespace haylen::platform
