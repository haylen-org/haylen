// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `00f919308bd0504e5a30a2ffafb1de697d401a24476af5bd07f784ac9c2e4755`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/EventType.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/EventQueueClient.hpp"

namespace haylen::input {

// The client of the interface `haylen.input.Filter`, which calls the table of its provider. A filter that a plugin adds, which hears the input of the player as it arrives, before the input, the UI and the app read it, and takes what it handles itself.
class FilterClient final {
  public:
    // One input of the player, with the positions in the units of the design of the app, or in the points of a display that a plugin provides.
    struct Input {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_FILTER_INPUT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Filter.Input";

        EventType type{};
        std::string_view key{};
        bool repeat{};
        bool shift{};
        bool control{};
        bool alt{};
        bool super{};
        std::uint32_t character{};
        std::string_view button{};
        haylen::math::Vec2 position{};
        haylen::math::Vec2 delta{};
        haylen::math::Vec2 scroll{};
        bool precise{};
        float rotation{};
        std::uint64_t touch{};
        std::string_view display{};
        bool fromPen{};
        haylen::platform::EventQueueClient::Pen pen{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputFilterInput toC(const Input& value) noexcept {
            HaylenInputFilterInput result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.key = haylen::core::ContractValues::toC(value.key);
            result.repeat = value.repeat;
            result.shift = value.shift;
            result.control = value.control;
            result.alt = value.alt;
            result.super = value.super;
            result.character = value.character;
            result.button = haylen::core::ContractValues::toC(value.button);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.delta = haylen::core::ContractValues::toC(value.delta);
            result.scroll = haylen::core::ContractValues::toC(value.scroll);
            result.precise = value.precise;
            result.rotation = value.rotation;
            result.touch = value.touch;
            result.display = haylen::core::ContractValues::toC(value.display);
            result.fromPen = value.fromPen;
            result.pen = haylen::platform::EventQueueClient::Pen::toC(value.pen);
            return result;
        }
        [[nodiscard]] static Input fromC(const HaylenInputFilterInput& value) noexcept {
            Input result;
            result.type = static_cast<EventType>(value.type);
            result.key = haylen::core::ContractValues::fromC(value.key);
            result.repeat = value.repeat;
            result.shift = value.shift;
            result.control = value.control;
            result.alt = value.alt;
            result.super = value.super;
            result.character = value.character;
            result.button = haylen::core::ContractValues::fromC(value.button);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.delta = haylen::core::ContractValues::fromC(value.delta);
            result.scroll = haylen::core::ContractValues::fromC(value.scroll);
            result.precise = value.precise;
            result.rotation = value.rotation;
            result.touch = value.touch;
            result.display = haylen::core::ContractValues::fromC(value.display);
            result.fromPen = value.fromPen;
            result.pen = haylen::platform::EventQueueClient::Pen::fromC(value.pen);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.Filter";

    FilterClient() = default;
    explicit FilterClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputFilterTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->filter == nullptr) {
            return "the function \"filter\"";
        }
        return {};
    }

    [[nodiscard]] bool filter(const FilterClient::Input& input) const {
        const HaylenInputFilterInput inputValue = FilterClient::Input::toC(input);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->filter(self, &inputValue, &result, failure.getError());
        failure.check(code, kName, "filter");
        return result;
    }

  private:
    const HaylenInputFilterTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
