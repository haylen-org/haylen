#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/math/EasingCurve.hpp"

namespace haylen::ui {

// How screens change places in the area they share: a slide along the reading direction, as a stack pushes and pops, a cross fade, a rise from the bottom of the screen, as a sheet arrives, or a change at once. The screens move on real time, and while the system asks for reduced motion a slide and a rise cross fade instead.
struct NavigationTransition {
    enum class Effect : std::uint8_t {
        None,
        Slide,
        Fade,
        Rise,
    };

    static constexpr float kDuration = 0.3F;

    Effect effect = Effect::Slide;
    float duration = kDuration;
    math::EasingCurve ease{math::Easing::Type::CubicOut};

    // Returns the transition that the system setting of reduced motion leaves.
    [[nodiscard]] NavigationTransition reduced(bool reducedMotion) const;

    // Whether the change happens at once, without screens that move.
    [[nodiscard]] bool isInstant() const noexcept {
        return effect == Effect::None || duration <= 0.0F;
    }
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::NavigationTransition::Effect> : EnumTable<haylen::ui::NavigationTransition::Effect> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"slide", Value::Slide}, {"fade", Value::Fade}, {"rise", Value::Rise}}};
};

} // namespace haylen::core
