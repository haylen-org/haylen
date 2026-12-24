#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/ui/InteractionState.hpp"

namespace haylen::ui {

// The states of a node and the conditions of its GUI and of the system that a block of a style applies in, such as `selected.hovered` or `compact`. A block applies while every state and condition of its key holds.
class StyleKey final {
  public:
    // The conditions a style tells apart: the width class and the orientation of the area of the GUI, the colors, the contrast, the motion and the transparency that the system asks for, the direction of the node, the pointer of the device, whether a screen reader runs, the platform and whether the device is a watch or a car, whose blocks apply after the ones of its platform.
    enum class Condition : std::uint8_t {
        Compact,
        Regular,
        Portrait,
        Landscape,
        Dark,
        Light,
        HighContrast,
        ForcedColors,
        ReducedMotion,
        ReducedTransparency,
        Rtl,
        CoarsePointer,
        FinePointer,
        HoverCapable,
        ScreenReader,
        Ios,
        Ipados,
        Tvos,
        Visionos,
        Macos,
        Android,
        AndroidTv,
        Web,
        Windows,
        Linux,
        Watch,
        Car,
        Headset,
    };

    static constexpr std::size_t kConditionCount = 28;

    // The states in the order their blocks apply, from the states of what a node holds to those of what the person does to it, so a press shows over a hover and `disabled` over everything.
    static constexpr std::array<InteractionState::State, InteractionState::kStateCount> kStateOrder{{
        InteractionState::State::Selected,
        InteractionState::State::Checked,
        InteractionState::State::Indeterminate,
        InteractionState::State::Expanded,
        InteractionState::State::Empty,
        InteractionState::State::Loading,
        InteractionState::State::Invalid,
        InteractionState::State::ReadOnly,
        InteractionState::State::Editing,
        InteractionState::State::DropTarget,
        InteractionState::State::Dragging,
        InteractionState::State::Hovered,
        InteractionState::State::FocusWithin,
        InteractionState::State::Focused,
        InteractionState::State::FocusVisible,
        InteractionState::State::Pressed,
        InteractionState::State::Disabled,
    }};

    // An area narrower than this many points of the screen has the width class `compact`, and a wider one `regular`, the width that splits phones from tablets and desktops in the window classes of the major platforms.
    static constexpr float kCompactWidth = 600.0F;

    constexpr StyleKey() noexcept = default;

    [[nodiscard]] static constexpr StyleKey of(InteractionState::State state) noexcept {
        return StyleKey(1U << static_cast<unsigned>(state), 0U);
    }
    [[nodiscard]] static constexpr StyleKey of(Condition condition) noexcept {
        return StyleKey(0U, 1U << static_cast<unsigned>(condition));
    }

    // The states that an interaction holds.
    [[nodiscard]] static StyleKey of(const InteractionState& interaction) noexcept;

    // The width class and the orientation of an area of the size in points of the screen.
    [[nodiscard]] static StyleKey forArea(float widthPoints, float heightPoints) noexcept;

    // Reads names joined by dots, such as `selected.hovered`, or returns nothing for a name that is neither a state nor a condition, or that the names give twice.
    [[nodiscard]] static std::optional<StyleKey> parse(std::string_view names) noexcept;

    // The names of the key joined by dots, conditions first, in the order their blocks apply.
    [[nodiscard]] std::string getName() const;

    [[nodiscard]] constexpr bool isEmpty() const noexcept {
        return states == 0U && conditions == 0U;
    }
    [[nodiscard]] constexpr bool has(InteractionState::State state) const noexcept {
        return contains(of(state));
    }
    [[nodiscard]] constexpr bool has(Condition condition) const noexcept {
        return contains(of(condition));
    }

    // Whether this key holds every state and condition of the other, which a block of the other key then applies in.
    [[nodiscard]] constexpr bool contains(StyleKey other) const noexcept {
        return (states & other.states) == other.states && (conditions & other.conditions) == other.conditions;
    }

    // The states and conditions both keys hold.
    [[nodiscard]] constexpr StyleKey intersect(StyleKey other) const noexcept {
        return StyleKey(states & other.states, conditions & other.conditions);
    }

    // Whether a block of the first key applies before a block of the second: every block without `disabled` before every block with it, then a block of fewer names before one of more, and then by the first name where they differ, conditions before states and states in the order of `kStateOrder`.
    [[nodiscard]] static bool appliesBefore(StyleKey first, StyleKey second) noexcept;

    friend constexpr StyleKey operator|(StyleKey lhs, StyleKey rhs) noexcept {
        return StyleKey(lhs.states | rhs.states, lhs.conditions | rhs.conditions);
    }
    friend constexpr StyleKey& operator|=(StyleKey& lhs, StyleKey rhs) noexcept {
        lhs = lhs | rhs;
        return lhs;
    }
    friend constexpr bool operator==(StyleKey, StyleKey) = default;

  private:
    constexpr StyleKey(std::uint32_t stateBits, std::uint32_t conditionBits) noexcept : states(stateBits), conditions(conditionBits) {}

    // The names of the key as bits in the order blocks apply, conditions first and then the states of `kStateOrder`.
    [[nodiscard]] std::uint64_t getRanks() const noexcept;
    [[nodiscard]] int countNames() const noexcept;

    std::uint32_t states = 0;
    std::uint32_t conditions = 0;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::StyleKey::Condition> : EnumTable<haylen::ui::StyleKey::Condition> {
    static constexpr std::array<Entry, 28> kNames{{
        {"compact", Value::Compact}, {"regular", Value::Regular}, {"portrait", Value::Portrait}, {"landscape", Value::Landscape}, {"dark", Value::Dark}, {"light", Value::Light}, {"highContrast", Value::HighContrast}, {"forcedColors", Value::ForcedColors}, {"reducedMotion", Value::ReducedMotion}, {"reducedTransparency", Value::ReducedTransparency}, {"rtl", Value::Rtl}, {"coarsePointer", Value::CoarsePointer}, {"finePointer", Value::FinePointer}, {"hoverCapable", Value::HoverCapable}, {"screenReader", Value::ScreenReader}, {"ios", Value::Ios}, {"ipados", Value::Ipados}, {"tvos", Value::Tvos}, {"visionos", Value::Visionos}, {"macos", Value::Macos}, {"android", Value::Android}, {"androidTv", Value::AndroidTv}, {"web", Value::Web}, {"windows", Value::Windows}, {"linux", Value::Linux}, {"watch", Value::Watch}, {"car", Value::Car}, {"headset", Value::Headset},
    }};
};

} // namespace haylen::core
