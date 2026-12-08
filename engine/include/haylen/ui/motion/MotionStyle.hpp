#pragma once

#include <array>
#include <cstddef>
#include <optional>

#include "haylen/ui/motion/Transition.hpp"

namespace haylen::ui {

// The transitions of a style: the one every value of the style takes, `transition`, and those of single properties, `transitions`, which take precedence for their property.
struct MotionStyle {
    std::optional<Transition> transition;
    std::array<std::optional<Transition>, Transition::kPropertyCount> transitions{};

    // Sets every transition that the other style sets.
    void apply(const MotionStyle& over) {
        if (over.transition) {
            transition = over.transition;
        }

        for (std::size_t index = 0; index < transitions.size(); ++index) {
            if (over.transitions[index]) {
                transitions[index] = over.transitions[index];
            }
        }
    }

    // The transition of a property, or nothing when the style sets none for it.
    [[nodiscard]] const std::optional<Transition>& find(Transition::Property property) const noexcept {
        const std::optional<Transition>& own = transitions[static_cast<std::size_t>(property)];
        return own ? own : transition;
    }

    [[nodiscard]] bool isEmpty() const noexcept {
        for (const std::optional<Transition>& own : transitions) {
            if (own) {
                return false;
            }
        }

        return !transition;
    }

    friend bool operator==(const MotionStyle&, const MotionStyle&) = default;
};

} // namespace haylen::ui
