// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `d9e225df1fd01ff78edc9d86ea7ec46b457cdf73ffa75a13e4f1d5f0eb2be175`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/VirtualGamepadClient.hpp"
#include "haylen/platform/GamepadLabels.hpp"

namespace haylen::input {

// The client of the service `haylen.input.VirtualGamepads`, which calls the table of its provider. The virtual gamepads that plugins and the app add, which the app reads as any gamepad of `haylen.input`, such as the controller of a remote control over the network or of a tutorial that plays by itself. Each one takes the first gamepad that no gamepad of the platform and no other virtual gamepad holds, from the next stage `haylen.stage.input` on, and keeps it while it stays, and its plugin writes its buttons and axes from any thread.
class VirtualGamepadsClient final {
  public:
    // What a virtual gamepad is.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_VIRTUAL_GAMEPADS_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.VirtualGamepads.Description";

        std::string_view name{};
        haylen::platform::GamepadLabels labels{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputVirtualGamepadsDescription toC(const Description& value) noexcept {
            HaylenInputVirtualGamepadsDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.labels = static_cast<std::uint32_t>(value.labels);
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenInputVirtualGamepadsDescription& value) noexcept {
            Description result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.labels = static_cast<haylen::platform::GamepadLabels>(value.labels);
            result.next = value.header.next;
            return result;
        }
    };

    // The buttons and axes of a virtual gamepad.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_VIRTUAL_GAMEPADS_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.VirtualGamepads.State";

        std::span<const bool> buttons{};
        std::span<const float> axes{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputVirtualGamepadsState toC(const State& value) noexcept {
            HaylenInputVirtualGamepadsState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.buttons = value.buttons.data();
            result.buttonsCount = value.buttons.size();
            result.axes = value.axes.data();
            result.axesCount = value.axes.size();
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenInputVirtualGamepadsState& value) noexcept {
            State result;
            result.buttons = value.buttonsCount == 0 ? std::span<const bool>() : std::span<const bool>(value.buttons, value.buttonsCount);
            result.axes = value.axesCount == 0 ? std::span<const float>() : std::span<const float>(value.axes, value.axesCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.VirtualGamepads";

    VirtualGamepadsClient() = default;
    explicit VirtualGamepadsClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputVirtualGamepadsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(VirtualGamepadClient gamepad, const VirtualGamepadsClient::Description& description, HaylenOwner owner) const {
        const HaylenInputVirtualGamepadsDescription descriptionValue = VirtualGamepadsClient::Description::toC(description);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, gamepad.getObject(), &descriptionValue, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle gamepad) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, gamepad, failure.getError());
        failure.check(code, kName, "remove");
    }

    void write(HaylenHandle gamepad, const VirtualGamepadsClient::State& state) const {
        const HaylenInputVirtualGamepadsState stateValue = VirtualGamepadsClient::State::toC(state);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->write(self, gamepad, &stateValue, failure.getError());
        failure.check(code, kName, "write");
    }

    [[nodiscard]] std::uint32_t getGamepad(HaylenHandle gamepad) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getGamepad(self, gamepad, &result, failure.getError());
        failure.check(code, kName, "getGamepad");
        return result;
    }

  private:
    const HaylenInputVirtualGamepadsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
