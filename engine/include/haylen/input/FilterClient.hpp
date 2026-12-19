// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `385cbf17d5eba8895f81ec3f984c5420cd74ff35ca88a0b02f02dbf4b3f86cae`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/EventType.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {

// The client of the interface `haylen.input.Filter`, which calls the table of its provider. A filter that a plugin adds, which hears the input of the player as it arrives, before the input, the UI and the app read it, and takes what it handles itself.
class FilterClient final {
  public:
    // One input of the player, with the positions in the units of the design of the app, or in the points of a display that a plugin provides.
    struct Input {
        EventType type{};
        std::string_view key{};
        bool repeat{};
        bool shift{};
        bool control{};
        bool alt{};
        bool super{};
        std::uint32_t character{};
        std::string_view button{};
        math::Vec2 position{};
        math::Vec2 delta{};
        math::Vec2 scroll{};
        bool precise{};
        std::uint64_t touch{};
        std::string_view display{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputFilterInput toC(const Input& value) noexcept {
            HaylenInputFilterInput result{};
            result.header.type = HAYLEN_INPUT_FILTER_INPUT_TYPE;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.key = core::ContractValues::toC(value.key);
            result.repeat = value.repeat;
            result.shift = value.shift;
            result.control = value.control;
            result.alt = value.alt;
            result.super = value.super;
            result.character = value.character;
            result.button = core::ContractValues::toC(value.button);
            result.position = core::ContractValues::toC(value.position);
            result.delta = core::ContractValues::toC(value.delta);
            result.scroll = core::ContractValues::toC(value.scroll);
            result.precise = value.precise;
            result.touch = value.touch;
            result.display = core::ContractValues::toC(value.display);
            return result;
        }
        [[nodiscard]] static Input fromC(const HaylenInputFilterInput& value) noexcept {
            Input result;
            result.type = static_cast<EventType>(value.type);
            result.key = core::ContractValues::fromC(value.key);
            result.repeat = value.repeat;
            result.shift = value.shift;
            result.control = value.control;
            result.alt = value.alt;
            result.super = value.super;
            result.character = value.character;
            result.button = core::ContractValues::fromC(value.button);
            result.position = core::ContractValues::fromC(value.position);
            result.delta = core::ContractValues::fromC(value.delta);
            result.scroll = core::ContractValues::fromC(value.scroll);
            result.precise = value.precise;
            result.touch = value.touch;
            result.display = core::ContractValues::fromC(value.display);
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

    [[nodiscard]] bool filter(const FilterClient::Input& input) const {
        const HaylenInputFilterInput inputValue = FilterClient::Input::toC(input);
        bool result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->filter(self, &inputValue, &result, failure.getError());
        failure.check(code, kName, "filter");
        return result;
    }

  private:
    const HaylenInputFilterTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
