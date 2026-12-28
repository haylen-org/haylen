// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `3ab6fca138010750bdb75c09c327911edd28c5c1aa89f709ec7f6af21d1bd5de`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::input {

// The client of the interface `haylen.input.Trigger`, which calls the table of its provider. A trigger that a plugin implements, which decides in each update whether the bindings of an action press it. The map keeps one number for each action between the updates, which the trigger reads and writes, so a trigger keeps no state of its own.
class TriggerClient final {
  public:
    // What the bindings of an action did in one update.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_TRIGGER_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Trigger.Frame";

        std::string_view action{};
        bool bound{};
        float boundSeconds{};
        float frameSeconds{};
        float seconds{};
        double memory{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputTriggerFrame toC(const Frame& value) noexcept {
            HaylenInputTriggerFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.action = haylen::core::ContractValues::toC(value.action);
            result.bound = value.bound;
            result.boundSeconds = value.boundSeconds;
            result.frameSeconds = value.frameSeconds;
            result.seconds = value.seconds;
            result.memory = value.memory;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenInputTriggerFrame& value) noexcept {
            Frame result;
            result.action = haylen::core::ContractValues::fromC(value.action);
            result.bound = value.bound;
            result.boundSeconds = value.boundSeconds;
            result.frameSeconds = value.frameSeconds;
            result.seconds = value.seconds;
            result.memory = value.memory;
            result.next = value.header.next;
            return result;
        }
    };

    // What the trigger decided.
    struct Press {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_TRIGGER_PRESS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Trigger.Press";

        bool down{};
        double memory{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputTriggerPress toC(const Press& value) noexcept {
            HaylenInputTriggerPress result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.down = value.down;
            result.memory = value.memory;
            return result;
        }
        [[nodiscard]] static Press fromC(const HaylenInputTriggerPress& value) noexcept {
            Press result;
            result.down = value.down;
            result.memory = value.memory;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.Trigger";

    TriggerClient() = default;
    explicit TriggerClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputTriggerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->press == nullptr) {
            return "the function \"press\"";
        }
        return {};
    }

    [[nodiscard]] TriggerClient::Press press(const TriggerClient::Frame& frame) const {
        const HaylenInputTriggerFrame frameValue = TriggerClient::Frame::toC(frame);
        HaylenInputTriggerPress result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->press(self, &frameValue, &result, failure.getError());
        failure.check(code, kName, "press");
        return TriggerClient::Press::fromC(result);
    }

  private:
    const HaylenInputTriggerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
