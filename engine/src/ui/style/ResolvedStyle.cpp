#include "haylen/ui/style/ResolvedStyle.hpp"

#include <algorithm>
#include <cstddef>

namespace haylen::ui {

// A border paints where a side has width and a color or the gradient of the border shows on it.
bool ResolvedStyle::Part::hasBackground() const noexcept {
    return box.background.color.a > 0.0F || box.background.gradient.has_value() || image != nullptr;
}

bool ResolvedStyle::Part::isBoxPainted() const noexcept {
    bool bordered = false;
    for (const graphics2d::Box2D::Side& side : box.border.sides) {
        bordered = bordered || (side.width > 0.0F && (side.color.a > 0.0F || box.border.gradient.has_value()));
    }

    const bool background = hasBackground();
    const bool outlined = box.outline.width > 0.0F && box.outline.color.a > 0.0F;
    return background || bordered || outlined || !box.shadows.empty();
}

bool ResolvedStyle::Part::isPainted() const noexcept {
    return isBoxPainted() || backdrop.has_value();
}

void ResolvedStyle::setTransition(Part& part, Transition::Property property, const Transition& transition) {
    part.transitions[static_cast<std::size_t>(property)] = addTransition(transition);
}

void ResolvedStyle::setPropertyTransition(Part& part, std::size_t styleProperty, const Transition& transition) {
    part.propertyTransitions[styleProperty] = addTransition(transition);
}

// A style holds few distinct transitions, mostly the one a theme gives a whole component, so the parts and the style properties that move alike point to one of them.
std::uint8_t ResolvedStyle::addTransition(const Transition& transition) {
    const std::size_t place = static_cast<std::size_t>(std::ranges::find(transitions, transition) - transitions.begin());
    if (place == transitions.size()) {
        transitions.push_back(transition);
    }

    return static_cast<std::uint8_t>(place + 1);
}

} // namespace haylen::ui
