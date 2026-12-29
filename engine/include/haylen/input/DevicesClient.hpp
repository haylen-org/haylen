// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `e6b041aff22b6d27146687acc66d75b97810d0357bab2aae76e1b6bcb29cb02c`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/ControlKind.hpp"
#include "haylen/input/DeviceClient.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/platform/Rumble.hpp"

namespace haylen::input {

// The client of the service `haylen.input.Devices`, which calls the table of its provider. The devices that plugins add under a layout, which the paths of the input name, such as `wheel` in `<wheel>/steer`. A plugin writes the values of the controls of its device from any thread, and the app reads them from the next stage `haylen.stage.input` on.
class DevicesClient final {
  public:
    // A control of a device.
    struct Control {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_DEVICES_CONTROL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Devices.Control";

        std::string_view name{};
        ControlKind kind{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputDevicesControl toC(const Control& value) noexcept {
            HaylenInputDevicesControl result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.kind = static_cast<std::uint32_t>(value.kind);
            return result;
        }
        [[nodiscard]] static Control fromC(const HaylenInputDevicesControl& value) noexcept {
            Control result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.kind = static_cast<ControlKind>(value.kind);
            result.next = value.header.next;
            return result;
        }
    };

    // What a device is and the controls it has.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_DEVICES_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Devices.Description";

        std::string_view layout{};
        std::string_view name{};
        std::span<const HaylenInputDevicesControl> controls{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputDevicesDescription toC(const Description& value) noexcept {
            HaylenInputDevicesDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.layout = haylen::core::ContractValues::toC(value.layout);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.controls = value.controls.data();
            result.controlsCount = value.controls.size();
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenInputDevicesDescription& value) noexcept {
            Description result;
            result.layout = haylen::core::ContractValues::fromC(value.layout);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.controls = value.controlsCount == 0 ? std::span<const HaylenInputDevicesControl>() : std::span<const HaylenInputDevicesControl>(value.controls, value.controlsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The value of one control of a device.
    struct Value {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_DEVICES_VALUE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Devices.Value";

        std::uint32_t control{};
        haylen::math::Vec4 value{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputDevicesValue toC(const Value& value) noexcept {
            HaylenInputDevicesValue result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.control = value.control;
            result.value = haylen::core::ContractValues::toC(value.value);
            return result;
        }
        [[nodiscard]] static Value fromC(const HaylenInputDevicesValue& value) noexcept {
            Value result;
            result.control = value.control;
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.Devices";

    DevicesClient() = default;
    explicit DevicesClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputDevicesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(DeviceClient device, const DevicesClient::Description& description, HaylenOwner owner) const {
        const HaylenInputDevicesDescription descriptionValue = DevicesClient::Description::toC(description);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, device.getObject(), &descriptionValue, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle device) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, device, failure.getError());
        failure.check(code, kName, "remove");
    }

    void write(HaylenHandle device, std::span<const HaylenInputDevicesValue> values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->write(self, device, values.data(), values.size(), failure.getError());
        failure.check(code, kName, "write");
    }

    void rumble(HaylenHandle device, const haylen::platform::Rumble& rumble) const {
        const HaylenPlatformRumble rumbleValue = haylen::platform::Rumble::toC(rumble);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->rumble(self, device, &rumbleValue, failure.getError());
        failure.check(code, kName, "rumble");
    }

  private:
    const HaylenInputDevicesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
