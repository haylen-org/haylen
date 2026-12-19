#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ui {

// The states of a node that its look depends on, such as whether the pointer is over it or the focus is on it, which the input, the focus and the kind of the node set as it draws, so the kind reads them instead of asking each frame.
class InteractionState final {
  public:
    enum class State : std::uint8_t {
        Hovered,
        Pressed,
        Focused,
        FocusVisible,
        FocusWithin,
        Selected,
        Checked,
        Indeterminate,
        Expanded,
        Disabled,
        ReadOnly,
        Invalid,
        Editing,
        Empty,
        Dragging,
        DropTarget,
        Loading,
    };

    static constexpr std::size_t kStateCount = 17;

    [[nodiscard]] bool has(State state) const noexcept {
        return (bits & toBit(state)) != 0U;
    }
    void set(State state, bool value) noexcept {
        bits = value ? bits | toBit(state) : bits & ~toBit(state);
    }
    void clear() noexcept {
        bits = 0;
    }
    [[nodiscard]] bool isEmpty() const noexcept {
        return bits == 0U;
    }

    friend bool operator==(const InteractionState&, const InteractionState&) = default;

  private:
    [[nodiscard]] static constexpr std::uint32_t toBit(State state) noexcept {
        return 1U << static_cast<unsigned>(state);
    }

    std::uint32_t bits = 0;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::InteractionState::State> : EnumTable<haylen::ui::InteractionState::State> {
    static constexpr std::array<Entry, haylen::ui::InteractionState::kStateCount> kNames{{
        {"hovered", Value::Hovered},
        {"pressed", Value::Pressed},
        {"focused", Value::Focused},
        {"focusVisible", Value::FocusVisible},
        {"focusWithin", Value::FocusWithin},
        {"selected", Value::Selected},
        {"checked", Value::Checked},
        {"indeterminate", Value::Indeterminate},
        {"expanded", Value::Expanded},
        {"disabled", Value::Disabled},
        {"readOnly", Value::ReadOnly},
        {"invalid", Value::Invalid},
        {"editing", Value::Editing},
        {"empty", Value::Empty},
        {"dragging", Value::Dragging},
        {"dropTarget", Value::DropTarget},
        {"loading", Value::Loading},
    }};
};

} // namespace haylen::core
