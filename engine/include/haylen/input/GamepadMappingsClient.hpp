// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `0c6f1a955ea107b726d0c564991af27dfea822e656a980e0c4fd88bbaef3d155`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/GamepadsClient.hpp"

namespace haylen::input {

// The client of the service `haylen.input.GamepadMappings`, which calls the table of its provider. The mappings that tell how gamepads label their face buttons from the USB ids of their maker and product, which plugins and the app add for gamepads whose system reports no layout of their buttons or reports a wrong one, such as a controller of a small maker. A gamepad that a mapping names takes its labels from the mapping added last that names it, before the labels that its system reports. A system that reports no USB ids of its gamepads, such as the GameController framework of Apple platforms, keeps its own labels.
class GamepadMappingsClient final {
  public:
    // How the gamepads of a maker, or of one product of it, label their face buttons.
    struct Mapping {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_GAMEPAD_MAPPINGS_MAPPING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.GamepadMappings.Mapping";

        std::uint32_t vendor{};
        std::uint32_t product{};
        haylen::platform::GamepadsClient::Labels labels{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputGamepadMappingsMapping toC(const Mapping& value) noexcept {
            HaylenInputGamepadMappingsMapping result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.vendor = value.vendor;
            result.product = value.product;
            result.labels = static_cast<std::uint32_t>(value.labels);
            return result;
        }
        [[nodiscard]] static Mapping fromC(const HaylenInputGamepadMappingsMapping& value) noexcept {
            Mapping result;
            result.vendor = value.vendor;
            result.product = value.product;
            result.labels = static_cast<haylen::platform::GamepadsClient::Labels>(value.labels);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.GamepadMappings";

    GamepadMappingsClient() = default;
    explicit GamepadMappingsClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputGamepadMappingsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    std::uint32_t add(const GamepadMappingsClient::Mapping& mapping, HaylenOwner owner) const {
        const HaylenInputGamepadMappingsMapping mappingValue = GamepadMappingsClient::Mapping::toC(mapping);
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, &mappingValue, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(std::uint32_t mapping) const noexcept {
        table->remove(self, mapping);
    }

  private:
    const HaylenInputGamepadMappingsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
