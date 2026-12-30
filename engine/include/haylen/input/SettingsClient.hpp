// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `ff801b4eaf2d95155dd8e95c879d459b20db22bb1de9b8915825d9f9711a806b`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/InputDevice.hpp"

namespace haylen::input {

// The client of the service `haylen.input.Settings`, which calls the table of its provider. The settings of the input, which the app sets for itself and the plugins change while they need them, such as a drawing tool that takes shorter swipes or a game controller with worn sticks that needs a larger dead zone. For each setting the value added last that lasts answers, and the value of the app answers again once none lasts. A setting that the app sets meanwhile becomes the value of the app and answers once the last one that covers it ends.
class SettingsClient final {
  public:
    // The settings of the gestures of the engine, each beside whether it is set.
    struct Gestures {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_SETTINGS_GESTURES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Settings.Gestures";

        bool hasTapMaxDuration{};
        float tapMaxDuration{};
        bool hasTapMaxMovement{};
        float tapMaxMovement{};
        bool hasDoubleTapInterval{};
        float doubleTapInterval{};
        bool hasDoubleTapDistance{};
        float doubleTapDistance{};
        bool hasDoubleClickInterval{};
        float doubleClickInterval{};
        bool hasDoubleClickDistance{};
        float doubleClickDistance{};
        bool hasLongPressDuration{};
        float longPressDuration{};
        bool hasSwipeMinDistance{};
        float swipeMinDistance{};
        bool hasSwipeMaxDuration{};
        float swipeMaxDuration{};
        bool hasMouse{};
        bool mouse{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputSettingsGestures toC(const Gestures& value) noexcept {
            HaylenInputSettingsGestures result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.hasTapMaxDuration = value.hasTapMaxDuration;
            result.tapMaxDuration = value.tapMaxDuration;
            result.hasTapMaxMovement = value.hasTapMaxMovement;
            result.tapMaxMovement = value.tapMaxMovement;
            result.hasDoubleTapInterval = value.hasDoubleTapInterval;
            result.doubleTapInterval = value.doubleTapInterval;
            result.hasDoubleTapDistance = value.hasDoubleTapDistance;
            result.doubleTapDistance = value.doubleTapDistance;
            result.hasDoubleClickInterval = value.hasDoubleClickInterval;
            result.doubleClickInterval = value.doubleClickInterval;
            result.hasDoubleClickDistance = value.hasDoubleClickDistance;
            result.doubleClickDistance = value.doubleClickDistance;
            result.hasLongPressDuration = value.hasLongPressDuration;
            result.longPressDuration = value.longPressDuration;
            result.hasSwipeMinDistance = value.hasSwipeMinDistance;
            result.swipeMinDistance = value.swipeMinDistance;
            result.hasSwipeMaxDuration = value.hasSwipeMaxDuration;
            result.swipeMaxDuration = value.swipeMaxDuration;
            result.hasMouse = value.hasMouse;
            result.mouse = value.mouse;
            return result;
        }
        [[nodiscard]] static Gestures fromC(const HaylenInputSettingsGestures& value) noexcept {
            Gestures result;
            result.hasTapMaxDuration = value.hasTapMaxDuration;
            result.tapMaxDuration = value.tapMaxDuration;
            result.hasTapMaxMovement = value.hasTapMaxMovement;
            result.tapMaxMovement = value.tapMaxMovement;
            result.hasDoubleTapInterval = value.hasDoubleTapInterval;
            result.doubleTapInterval = value.doubleTapInterval;
            result.hasDoubleTapDistance = value.hasDoubleTapDistance;
            result.doubleTapDistance = value.doubleTapDistance;
            result.hasDoubleClickInterval = value.hasDoubleClickInterval;
            result.doubleClickInterval = value.doubleClickInterval;
            result.hasDoubleClickDistance = value.hasDoubleClickDistance;
            result.doubleClickDistance = value.doubleClickDistance;
            result.hasLongPressDuration = value.hasLongPressDuration;
            result.longPressDuration = value.longPressDuration;
            result.hasSwipeMinDistance = value.hasSwipeMinDistance;
            result.swipeMinDistance = value.swipeMinDistance;
            result.hasSwipeMaxDuration = value.hasSwipeMaxDuration;
            result.swipeMaxDuration = value.swipeMaxDuration;
            result.hasMouse = value.hasMouse;
            result.mouse = value.mouse;
            result.next = value.header.next;
            return result;
        }
    };

    // Settings of the input, each beside whether it is set.
    struct Values {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_SETTINGS_VALUES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Settings.Values";

        bool hasGamepadDeadZone{};
        float gamepadDeadZone{};
        bool hasScrollSpeed{};
        float scrollSpeed{};
        bool hasMouseAsTouch{};
        bool mouseAsTouch{};
        bool hasTouchAsMouse{};
        bool touchAsMouse{};
        SettingsClient::Gestures gestures{};
        bool hasTouchResampling{};
        bool touchResampling{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputSettingsValues toC(const Values& value) noexcept {
            HaylenInputSettingsValues result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.hasGamepadDeadZone = value.hasGamepadDeadZone;
            result.gamepadDeadZone = value.gamepadDeadZone;
            result.hasScrollSpeed = value.hasScrollSpeed;
            result.scrollSpeed = value.scrollSpeed;
            result.hasMouseAsTouch = value.hasMouseAsTouch;
            result.mouseAsTouch = value.mouseAsTouch;
            result.hasTouchAsMouse = value.hasTouchAsMouse;
            result.touchAsMouse = value.touchAsMouse;
            result.gestures = SettingsClient::Gestures::toC(value.gestures);
            result.hasTouchResampling = value.hasTouchResampling;
            result.touchResampling = value.touchResampling;
            return result;
        }
        [[nodiscard]] static Values fromC(const HaylenInputSettingsValues& value) noexcept {
            Values result;
            result.hasGamepadDeadZone = value.hasGamepadDeadZone;
            result.gamepadDeadZone = value.gamepadDeadZone;
            result.hasScrollSpeed = value.hasScrollSpeed;
            result.scrollSpeed = value.scrollSpeed;
            result.hasMouseAsTouch = value.hasMouseAsTouch;
            result.mouseAsTouch = value.mouseAsTouch;
            result.hasTouchAsMouse = value.hasTouchAsMouse;
            result.touchAsMouse = value.touchAsMouse;
            result.gestures = SettingsClient::Gestures::fromC(value.gestures);
            result.hasTouchResampling = value.hasTouchResampling;
            result.touchResampling = value.touchResampling;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.Settings";

    SettingsClient() = default;
    explicit SettingsClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputSettingsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(const SettingsClient::Values& values, HaylenOwner owner) const {
        const HaylenInputSettingsValues valuesValue = SettingsClient::Values::toC(values);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, &valuesValue, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, values, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] SettingsClient::Values getValues() const noexcept {
        HaylenInputSettingsValues result{};
        table->getValues(self, &result);
        return SettingsClient::Values::fromC(result);
    }

    [[nodiscard]] InputDevice getLastDevice() const noexcept {
        return static_cast<InputDevice>(table->getLastDevice(self));
    }

  private:
    const HaylenInputSettingsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
