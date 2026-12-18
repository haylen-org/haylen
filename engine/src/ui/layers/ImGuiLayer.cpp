#include "ui/layers/ImGuiLayer.hpp"

#include <bitset>
#include <cstddef>

#include "haylen/ui/input/InputRouter.hpp"

namespace haylen::ui {

ImGuiLayer::ImGuiLayer(graphics::Device& graphicsDevice, platform::Window& hostWindow, platform::System& hostSystem, std::span<const std::uint8_t> defaultFontData, std::span<const std::uint8_t> monospaceFontData) : backend(graphicsDevice, hostWindow, hostSystem, defaultFontData, monospaceFontData) {}

// A layer of an order above this one, or of the same order added after it, lies above it, and the actions it holds never reach ImGui.
void ImGuiLayer::beginFrame(float deltaSeconds, const graphics::Viewport& viewport, const input::Input& input, const NavigationInput& navigation, const InputRouter& router) {
    std::bitset<NavigationInput::kActionCount> withheld;
    for (std::size_t index = 0; index < NavigationInput::kActionCount; ++index) {
        const Layer* holder = router.getActionHolder(static_cast<NavigationInput::Action>(index));
        withheld.set(index, holder != nullptr && holder != this && holder->getOrder() >= getOrder());
    }

    backend.beginFrame(deltaSeconds, viewport, input, navigation, withheld);
}

void ImGuiLayer::setFocused(bool value) {
    backend.setFocused(value);
}

void ImGuiLayer::setKeyboardArea(const math::Rect& designArea) {
    backend.setKeyboardArea(designArea);
}

void ImGuiLayer::feed(const PointerEvent& event) {
    backend.handlePointer(event);
}

void ImGuiLayer::record(const PointerEvent& event) {
    backend.recordPointer(event);
}

void ImGuiLayer::feed(const KeyEvent& event) {
    backend.handleKey(event);
}

void ImGuiLayer::feed(const TextEvent& event) {
    backend.handleText(event);
}

bool ImGuiLayer::hitTest(math::Vec2 point) const {
    return backend.coversPoint(point);
}

// ImGui hears every pointer that reaches the layer, the presses it lets pass to the game among them, and takes the ones over what it drew.
bool ImGuiLayer::handlePointer(const PointerEvent& event) {
    feed(event);
    if (event.kind == PointerEvent::Kind::Enter || event.kind == PointerEvent::Kind::Leave) {
        return false;
    }

    return hitTest(event.position);
}

// ImGui hears every key and every text that reach the layer, and takes them while it wants the keyboard, such as while a field edits.
bool ImGuiLayer::handleKey(const KeyEvent& event) {
    feed(event);
    return backend.isUsingKeyboard();
}

bool ImGuiLayer::handleText(const TextEvent& event) {
    feed(event);
    return backend.isUsingKeyboard();
}

// ImGui reads the actions as the state of the navigation at the start of its frame, so the layer only tells which presses the UI answers.
bool ImGuiLayer::handleAction(const ActionEvent& event) {
    return event.down && actionAnswer && actionAnswer(event.action);
}

bool ImGuiLayer::isUsingPointer(bool) const {
    return backend.isUsingPointer();
}

bool ImGuiLayer::isUsingPress(const PointerEvent& down) const {
    return backend.coversPoint(down.position);
}

bool ImGuiLayer::isUsingKeyboard(bool) const {
    return backend.isUsingKeyboard();
}

void ImGuiLayer::draw(const DrawContext& context) {
    backend.render(context.renderer);
}

bool ImGuiLayer::isAnimating() const {
    return backend.isSettling();
}

} // namespace haylen::ui
