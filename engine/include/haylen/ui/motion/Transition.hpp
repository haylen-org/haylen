#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/ui/Theme.hpp"

namespace haylen::ui {

// How the values of a style move when they change: along a cubic Bézier curve over a duration after a delay, or by a spring that keeps its velocity when the target changes, with no fixed duration. A curve of no duration changes at once. Durations, easings and springs may name the motion tokens of the theme around the node, such as `motion.short`, `motion.standard` or `motion.snappy`, which `resolveTokens` reads.
struct Transition {
    enum class Timing : std::uint8_t {
        Curve,
        Spring,
    };

    // Whether the motion only decorates, which ends at once while the system asks for reduced motion, or tells the person what changed, which then becomes a short cross-fade.
    enum class Category : std::uint8_t {
        Decorative,
        Essential,
    };

    // The groups of values a transition moves, each named as the style writes it. The radius takes the corner shape along, `width` and `height` take their minimum and maximum, and `shadows` takes the shadows of the elevation.
    enum class Property : std::uint8_t {
        Background,
        Border,
        Radius,
        Shadows,
        Outline,
        Color,
        Opacity,
        Tint,
        Transform,
        Padding,
        Margin,
        Width,
        Height,
    };

    static constexpr std::size_t kPropertyCount = static_cast<std::size_t>(Property::Height) + 1;

    // The longest that an essential transition takes while the system asks for reduced motion, in seconds.
    static constexpr float kReducedDuration = 0.15F;

    Timing timing = Timing::Curve;
    Category category = Category::Decorative;

    // The seconds the curve takes and waits before it starts, and the curve itself.
    float duration = 0.0F;
    float delay = 0.0F;
    Theme::Bezier easing{};
    Theme::SpringValues spring{};

    // The motion tokens the transition names, which take their values from the theme each time the style resolves.
    std::optional<Theme::Duration> durationToken{};
    std::optional<Theme::Duration> delayToken{};
    std::optional<Theme::Easing> easingToken{};
    std::optional<Theme::Spring> springToken{};

    // A curve of the duration along the easing.
    [[nodiscard]] static Transition curve(float seconds, Theme::Bezier curveEasing) noexcept {
        return {.timing = Timing::Curve, .duration = seconds, .easing = curveEasing};
    }
    [[nodiscard]] static Transition springOf(Theme::SpringValues values) noexcept {
        return {.timing = Timing::Spring, .spring = values};
    }

    // Whether the values change at once.
    [[nodiscard]] bool isInstant() const noexcept {
        return timing == Timing::Curve && duration <= 0.0F;
    }

    // Writes the values of the tokens the transition names from the theme.
    void resolveTokens(const Theme& theme) noexcept;

    // The transition that the system setting of reduced motion leaves for a property: none for a decorative one, and for an essential one a short linear blend of the colors and the opacity, while the geometry changes at once.
    [[nodiscard]] Transition reduced(Property property) const noexcept;

    // Whether the values of a property move the geometry of the node rather than its colors.
    [[nodiscard]] static bool isGeometry(Property property) noexcept;

    friend bool operator==(const Transition&, const Transition&) = default;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Transition::Property> : EnumTable<haylen::ui::Transition::Property> {
    static constexpr std::array<Entry, 13> kNames{{
        {"background", Value::Background},
        {"border", Value::Border},
        {"radius", Value::Radius},
        {"shadows", Value::Shadows},
        {"outline", Value::Outline},
        {"color", Value::Color},
        {"opacity", Value::Opacity},
        {"tint", Value::Tint},
        {"transform", Value::Transform},
        {"padding", Value::Padding},
        {"margin", Value::Margin},
        {"width", Value::Width},
        {"height", Value::Height},
    }};
};

template <> struct EnumNames<haylen::ui::Transition::Timing> : EnumTable<haylen::ui::Transition::Timing> {
    static constexpr std::array<Entry, 2> kNames{{{"curve", Value::Curve}, {"spring", Value::Spring}}};
};

template <> struct EnumNames<haylen::ui::Transition::Category> : EnumTable<haylen::ui::Transition::Category> {
    static constexpr std::array<Entry, 2> kNames{{{"decorative", Value::Decorative}, {"essential", Value::Essential}}};
};

} // namespace haylen::core
