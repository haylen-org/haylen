#include "input/SettingsService.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/PointerEmulation.hpp"

namespace haylen::input {

HaylenHandle SettingsService::add(const input::SettingsClient::Values& values, HaylenOwner owner) {
    const input::Settings settings = read(values);
    if (settings.gestures != input::Settings::Gestures{} && engine->findService<input::GestureRecognizer>() == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The settings of the gestures belong to the plugin \"haylen.input.gestures\", which the app removes. Keep that plugin in the \"engine\" section of \"haylen.json\".");
    }

    core::Connection connection;
    try {
        connection = input.addSettings(settings, core::Owners(engine->getKernel()).toLifetime(owner));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    std::erase_if(added, [](const auto& item) { return !item.second.isConnected(); });
    const HaylenHandle id = next++;
    added.emplace(id, std::move(connection));
    return id;
}

void SettingsService::remove(HaylenHandle values) {
    const auto found = added.find(values);
    if (found == added.end() || !found->second.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The settings {} of the input were removed or their owner ended.", values));
    }

    found->second.disconnect();
    added.erase(found);
}

input::SettingsClient::Values SettingsService::getValues() noexcept {
    input::SettingsClient::Values values{
        .hasGamepadDeadZone = true,
        .gamepadDeadZone = input.getGamepadDeadZone(),
        .hasScrollSpeed = true,
        .scrollSpeed = input.getScrollSpeed(),
        .hasMouseAsTouch = true,
        .mouseAsTouch = emulation.isMouseAsTouch(),
        .hasTouchAsMouse = true,
        .touchAsMouse = emulation.isTouchAsMouse(),
        .hasTouchResampling = true,
        .touchResampling = input.isTouchResampling(),
    };

    if (const auto* recognizer = engine->findService<input::GestureRecognizer>()) {
        const input::GestureRecognizer::Settings acting = recognizer->getSettings();
        values.gestures = {
            .hasTapMaxDuration = true,
            .tapMaxDuration = acting.tapMaxDuration,
            .hasTapMaxMovement = true,
            .tapMaxMovement = acting.tapMaxMovement,
            .hasDoubleTapInterval = true,
            .doubleTapInterval = acting.getPressSeries().finger.interval,
            .hasDoubleTapDistance = true,
            .doubleTapDistance = acting.doubleTapDistance,
            .hasDoubleClickInterval = true,
            .doubleClickInterval = acting.getPressSeries().mouse.interval,
            .hasDoubleClickDistance = true,
            .doubleClickDistance = acting.doubleClickDistance,
            .hasLongPressDuration = true,
            .longPressDuration = acting.longPressDuration.value_or(input::PressTimes::kLongPress),
            .hasSwipeMinDistance = true,
            .swipeMinDistance = acting.swipeMinDistance,
            .hasSwipeMaxDuration = true,
            .swipeMaxDuration = acting.swipeMaxDuration,
            .hasMouse = true,
            .mouse = acting.mouse,
        };
    }

    return values;
}

input::InputDevice SettingsService::getLastDevice() noexcept {
    return input.getLastDevice();
}

input::Settings SettingsService::read(const input::SettingsClient::Values& values) noexcept {
    const auto when = [](bool present, auto value) { return present ? std::optional(value) : std::nullopt; };
    const input::SettingsClient::Gestures& gestures = values.gestures;
    return {
        .gamepadDeadZone = when(values.hasGamepadDeadZone, values.gamepadDeadZone),
        .scrollSpeed = when(values.hasScrollSpeed, values.scrollSpeed),
        .mouseAsTouch = when(values.hasMouseAsTouch, values.mouseAsTouch),
        .touchAsMouse = when(values.hasTouchAsMouse, values.touchAsMouse),
        .touchResampling = when(values.hasTouchResampling, values.touchResampling),
        .gestures =
            {
                .tapMaxDuration = when(gestures.hasTapMaxDuration, gestures.tapMaxDuration),
                .tapMaxMovement = when(gestures.hasTapMaxMovement, gestures.tapMaxMovement),
                .doubleTapInterval = when(gestures.hasDoubleTapInterval, gestures.doubleTapInterval),
                .doubleTapDistance = when(gestures.hasDoubleTapDistance, gestures.doubleTapDistance),
                .doubleClickInterval = when(gestures.hasDoubleClickInterval, gestures.doubleClickInterval),
                .doubleClickDistance = when(gestures.hasDoubleClickDistance, gestures.doubleClickDistance),
                .longPressDuration = when(gestures.hasLongPressDuration, gestures.longPressDuration),
                .swipeMinDistance = when(gestures.hasSwipeMinDistance, gestures.swipeMinDistance),
                .swipeMaxDuration = when(gestures.hasSwipeMaxDuration, gestures.swipeMaxDuration),
                .mouse = when(gestures.hasMouse, gestures.mouse),
            },
    };
}

} // namespace haylen::input
