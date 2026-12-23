#include "haylen/ui/layers/Layer.hpp"

namespace haylen::ui {

bool Layer::hitTest(math::Vec2) const {
    return false;
}

bool Layer::handlePointer(const PointerEvent& event) {
    return hitTest(event.position);
}

bool Layer::handleKey(const KeyEvent&) {
    return false;
}

bool Layer::handleText(const TextEvent&) {
    return false;
}

bool Layer::handleAction(const ActionEvent&) {
    return false;
}

bool Layer::isUsingPointer(bool held) const {
    return held;
}

bool Layer::isUsingKeyboard(bool held) const {
    return held;
}

bool Layer::isUsingWheel(bool held) const {
    return isUsingPointer(held);
}

bool Layer::isUsingPress(const PointerEvent&) const {
    return true;
}

void Layer::draw(const DrawContext&) {}

bool Layer::isAnimating() const {
    return false;
}

void Layer::describeAccessibility(AccessibilityTree&, const Context&) {}

} // namespace haylen::ui
