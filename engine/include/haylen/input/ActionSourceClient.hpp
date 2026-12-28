// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `6683f03cd0d52fd0f22bb7e6b1458e432811259b18198ccde2f11d04fbf49f28`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {

// The client of the interface `haylen.input.ActionSource`, which calls the table of its provider. A source of an action that a plugin implements, which the input reads once in each frame before the action maps update.
class ActionSourceClient final {
  public:
    // What a source reads in a frame.
    struct Reading {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_ACTION_SOURCE_READING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.ActionSource.Reading";

        float value{};
        haylen::math::Vec2 vector{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputActionSourceReading toC(const Reading& value) noexcept {
            HaylenInputActionSourceReading result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.value = value.value;
            result.vector = haylen::core::ContractValues::toC(value.vector);
            return result;
        }
        [[nodiscard]] static Reading fromC(const HaylenInputActionSourceReading& value) noexcept {
            Reading result;
            result.value = value.value;
            result.vector = haylen::core::ContractValues::fromC(value.vector);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.ActionSource";

    ActionSourceClient() = default;
    explicit ActionSourceClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputActionSourceTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->read == nullptr) {
            return "the function \"read\"";
        }
        return {};
    }

    [[nodiscard]] ActionSourceClient::Reading read() const {
        HaylenInputActionSourceReading result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, &result, failure.getError());
        failure.check(code, kName, "read");
        return ActionSourceClient::Reading::fromC(result);
    }

  private:
    const HaylenInputActionSourceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
