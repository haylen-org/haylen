// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `77e62dcf09df1c82edb0fb2e11b5bb5ded7df597c9c457fc70068309739eb098`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Gamepads`, which calls the table of its provider. The gamepads of the platform in their slots, with their buttons, sticks, triggers, motion sensors and touchpads, and their rumble. The runtime of a platform provides it where the platform reads gamepads.
class GamepadsClient final {
  public:
    // How a gamepad labels its face buttons, by their layout.
    enum class Labels : std::uint32_t {
        Unknown,
        Letters,
        SwappedLetters,
        Shapes,
    };

    // A finger on a touchpad of a gamepad.
    struct Finger {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_GAMEPADS_FINGER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Gamepads.Finger";

        bool down{};
        std::uint32_t touchpad{};
        haylen::math::Vec2 position{};
        float pressure{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformGamepadsFinger toC(const Finger& value) noexcept {
            HaylenPlatformGamepadsFinger result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.down = value.down;
            result.touchpad = value.touchpad;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.pressure = value.pressure;
            return result;
        }
        [[nodiscard]] static Finger fromC(const HaylenPlatformGamepadsFinger& value) noexcept {
            Finger result;
            result.down = value.down;
            result.touchpad = value.touchpad;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.pressure = value.pressure;
            result.next = value.header.next;
            return result;
        }
    };

    // What a slot of gamepads holds in a frame. The axes of the motion sensors follow the face of a gamepad that lies flat in the hands, with x to the right, y away from the person and z out of the face.
    struct Pad {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_GAMEPADS_PAD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Gamepads.Pad";

        bool connected{};
        std::string_view name{};
        GamepadsClient::Labels labels{};
        std::uint32_t vendor{};
        std::uint32_t product{};
        std::span<const bool> buttons{};
        std::span<const uint32_t> presses{};
        std::span<const float> axes{};
        std::span<const bool> sensors{};
        std::span<const bool> readings{};
        haylen::math::Vec3 acceleration{};
        haylen::math::Vec3 rotationRate{};
        haylen::math::Quat attitude{};
        std::span<const HaylenPlatformGamepadsFinger> fingers{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformGamepadsPad toC(const Pad& value) noexcept {
            HaylenPlatformGamepadsPad result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.connected = value.connected;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.labels = static_cast<std::uint32_t>(value.labels);
            result.vendor = value.vendor;
            result.product = value.product;
            result.buttons = value.buttons.data();
            result.buttonsCount = value.buttons.size();
            result.presses = value.presses.data();
            result.pressesCount = value.presses.size();
            result.axes = value.axes.data();
            result.axesCount = value.axes.size();
            result.sensors = value.sensors.data();
            result.sensorsCount = value.sensors.size();
            result.readings = value.readings.data();
            result.readingsCount = value.readings.size();
            result.acceleration = haylen::core::ContractValues::toC(value.acceleration);
            result.rotationRate = haylen::core::ContractValues::toC(value.rotationRate);
            result.attitude = haylen::core::ContractValues::toC(value.attitude);
            result.fingers = value.fingers.data();
            result.fingersCount = value.fingers.size();
            return result;
        }
        [[nodiscard]] static Pad fromC(const HaylenPlatformGamepadsPad& value) noexcept {
            Pad result;
            result.connected = value.connected;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.labels = static_cast<GamepadsClient::Labels>(value.labels);
            result.vendor = value.vendor;
            result.product = value.product;
            result.buttons = value.buttonsCount == 0 ? std::span<const bool>() : std::span<const bool>(value.buttons, value.buttonsCount);
            result.presses = value.pressesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.presses, value.pressesCount);
            result.axes = value.axesCount == 0 ? std::span<const float>() : std::span<const float>(value.axes, value.axesCount);
            result.sensors = value.sensorsCount == 0 ? std::span<const bool>() : std::span<const bool>(value.sensors, value.sensorsCount);
            result.readings = value.readingsCount == 0 ? std::span<const bool>() : std::span<const bool>(value.readings, value.readingsCount);
            result.acceleration = haylen::core::ContractValues::fromC(value.acceleration);
            result.rotationRate = haylen::core::ContractValues::fromC(value.rotationRate);
            result.attitude = haylen::core::ContractValues::fromC(value.attitude);
            result.fingers = value.fingersCount == 0 ? std::span<const HaylenPlatformGamepadsFinger>() : std::span<const HaylenPlatformGamepadsFinger>(value.fingers, value.fingersCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The slots of gamepads in a frame, which stay valid until the next poll.
    struct Pads {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_GAMEPADS_PADS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Gamepads.Pads";

        std::span<const HaylenPlatformGamepadsPad> slots{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformGamepadsPads toC(const Pads& value) noexcept {
            HaylenPlatformGamepadsPads result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.slots = value.slots.data();
            result.slotsCount = value.slots.size();
            return result;
        }
        [[nodiscard]] static Pads fromC(const HaylenPlatformGamepadsPads& value) noexcept {
            Pads result;
            result.slots = value.slotsCount == 0 ? std::span<const HaylenPlatformGamepadsPad>() : std::span<const HaylenPlatformGamepadsPad>(value.slots, value.slotsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.Gamepads";
    static constexpr std::string_view kAbsent = "This platform reads no gamepads, so none connects, none rumbles and none runs its motion sensors.";

    GamepadsClient() = default;
    explicit GamepadsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformGamepadsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] GamepadsClient::Pads poll() const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenPlatformGamepadsPads result{};
        table->poll(self, &result);
        return GamepadsClient::Pads::fromC(result);
    }

    void setMotion(std::span<const bool> sensors) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setMotion(self, sensors.data(), sensors.size());
    }

    void rumble(std::uint32_t slot, float low, float high, float seconds) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->rumble(self, slot, low, high, seconds);
    }

  private:
    const HaylenPlatformGamepadsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::GamepadsClient::Labels> : EnumTable<haylen::platform::GamepadsClient::Labels> {
    static constexpr std::array<Entry, 4> kNames{{{"unknown", Value::Unknown}, {"letters", Value::Letters}, {"swappedLetters", Value::SwappedLetters}, {"shapes", Value::Shapes}}};
};

} // namespace haylen::core
