#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/ui/motion/Transition.hpp"

namespace haylen::ui {

// The transitions of a style: the one every value of the style takes, `transition`, and those of single properties, `transitions`, which take precedence for their property. A style property that the kind of the node declares takes its transition by its name, as the properties of the style do.
struct MotionStyle {
    using PropertyTransition = std::pair<std::string, Transition>;

    std::optional<Transition> transition;
    std::array<std::optional<Transition>, Transition::kPropertyCount> transitions{};
    std::vector<PropertyTransition> styleProperties;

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

        for (const PropertyTransition& entry : over.styleProperties) {
            setStyleProperty(entry.first, entry.second);
        }
    }

    // Gives the style property with the name its own transition.
    void setStyleProperty(std::string_view name, const Transition& value) {
        const auto found = std::ranges::find(styleProperties, name, &PropertyTransition::first);
        if (found != styleProperties.end()) {
            found->second = value;
        } else {
            styleProperties.emplace_back(std::string(name), value);
        }
    }

    // The transition of a property, or nothing when the style sets none for it.
    [[nodiscard]] const std::optional<Transition>& find(Transition::Property property) const noexcept {
        const std::optional<Transition>& own = transitions[static_cast<std::size_t>(property)];
        return own ? own : transition;
    }

    // The transition of the style property with the name, or null when the style sets none for it.
    [[nodiscard]] const Transition* findStyleProperty(std::string_view name) const noexcept {
        const auto found = std::ranges::find(styleProperties, name, &PropertyTransition::first);
        if (found != styleProperties.end()) {
            return &found->second;
        }

        return transition ? &*transition : nullptr;
    }

    [[nodiscard]] bool isEmpty() const noexcept {
        for (const std::optional<Transition>& own : transitions) {
            if (own) {
                return false;
            }
        }

        return !transition && styleProperties.empty();
    }

    friend bool operator==(const MotionStyle&, const MotionStyle&) = default;
};

} // namespace haylen::ui
