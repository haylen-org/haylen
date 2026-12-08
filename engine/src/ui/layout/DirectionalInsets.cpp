#include "haylen/ui/layout/DirectionalInsets.hpp"

namespace haylen::ui {

DirectionalInsets DirectionalInsets::uniform(float value) noexcept {
    return fromSides(value, value, value, value, false);
}

DirectionalInsets DirectionalInsets::physical(const math::Insets& insets) noexcept {
    return fromSides(insets.top, insets.bottom, insets.left, insets.right, false);
}

DirectionalInsets DirectionalInsets::fromSides(const std::optional<float>& topSide, const std::optional<float>& bottomSide, const std::optional<float>& firstSide, const std::optional<float>& secondSide, bool logicalSides) noexcept {
    DirectionalInsets insets;
    insets.top = topSide;
    insets.bottom = bottomSide;
    insets.first = firstSide;
    insets.second = secondSide;
    insets.logical = logicalSides;
    return insets;
}

// The start lies on the right of a right to left interface, and the end on its left.
DirectionalInsets::Sides DirectionalInsets::resolveSides(bool rightToLeft) const noexcept {
    const bool swapped = logical && rightToLeft;
    return {.left = swapped ? second : first, .top = top, .right = swapped ? first : second, .bottom = bottom};
}

math::Insets DirectionalInsets::resolve(bool rightToLeft) const noexcept {
    const Sides sides = resolveSides(rightToLeft);
    return {.left = sides.left.value_or(0.0F), .top = sides.top.value_or(0.0F), .right = sides.right.value_or(0.0F), .bottom = sides.bottom.value_or(0.0F)};
}

} // namespace haylen::ui
