#pragma once

#include <string>
#include <string_view>

#include "haylen/math/Easing.hpp"
#include "haylen/math/EasingCurve.hpp"

namespace haylen::ui {

// How screens change places in the area they share, through the effect of `NavigationEffects` that the transition names: the built-in `slide` along the reading direction, as a stack pushes and pops, `fade`, a cross fade, `rise` from the bottom of the screen, as a sheet arrives, and `none`, a change at once, or an effect that the app or a plugin adds. The screens move on real time.
struct NavigationTransition {
    static constexpr std::string_view kNone = "none";
    static constexpr std::string_view kSlide = "slide";
    static constexpr std::string_view kFade = "fade";
    static constexpr std::string_view kRise = "rise";
    static constexpr float kDuration = 0.3F;

    std::string effect{kSlide};
    float duration = kDuration;
    math::EasingCurve ease{math::Easing::Type::CubicOut};

    // Returns the transition that changes at once.
    [[nodiscard]] static NavigationTransition instant() {
        return {.effect = std::string(kNone)};
    }

    // Whether the change happens at once, without screens that move.
    [[nodiscard]] bool isInstant() const noexcept {
        return effect == kNone || duration <= 0.0F;
    }
};

} // namespace haylen::ui
