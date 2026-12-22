#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "haylen/ui/motion/MotionStyle.hpp"
#include "haylen/ui/style/BoxStyle.hpp"
#include "haylen/ui/style/Effects.hpp"
#include "haylen/ui/style/StyleProperty.hpp"
#include "haylen/ui/style/TextStyle.hpp"

namespace haylen::ui {

// The values of a style for one state or condition, or for every case: the box, the text, the effects, the transitions that move them and the values of the style properties that the kind declares, by their names.
struct StyleBlock {
    // What the values a block sets reach once it starts or stops applying: the box, which paints under the node, the text, which the node paints with, the layout, the effects and the paint of the node, which reads the style properties of its kind.
    static constexpr std::uint8_t kReachBox = 1U << 0U;
    static constexpr std::uint8_t kReachText = 1U << 1U;
    static constexpr std::uint8_t kReachLayout = 1U << 2U;
    static constexpr std::uint8_t kReachEffects = 1U << 3U;
    static constexpr std::uint8_t kReachPaint = 1U << 4U;

    using PropertyValue = std::pair<std::string, StyleProperty::Value>;

    BoxStyle box;
    TextStyle text;
    Effects effects;
    MotionStyle motion;
    std::vector<PropertyValue> properties;

    // Sets every value that the other block sets.
    void apply(const StyleBlock& over) {
        box.apply(over.box);
        text.apply(over.text);
        effects.apply(over.effects);
        motion.apply(over.motion);
        for (const PropertyValue& property : over.properties) {
            const auto found = std::ranges::find(properties, property.first, &PropertyValue::first);
            if (found != properties.end()) {
                found->second = property.second;
            } else {
                properties.push_back(property);
            }
        }
    }
    [[nodiscard]] bool isEmpty() const noexcept {
        return box.isEmpty() && text.isEmpty() && effects.isEmpty() && motion.isEmpty() && properties.empty();
    }
    [[nodiscard]] std::uint8_t getReach() const noexcept;

    friend bool operator==(const StyleBlock&, const StyleBlock&) = default;
};

} // namespace haylen::ui
