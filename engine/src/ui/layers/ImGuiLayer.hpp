#pragma once

#include <bitset>
#include <cstdint>
#include <functional>
#include <span>
#include <utility>

#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/layers/Layer.hpp"

namespace haylen::ui {

class InputRouter;

// The layer of everything that Dear ImGui still draws and reads: the GUIs of the app, their overlays and the windows of `haylen.imgui`. It owns the ImGui backend, which hears input only through this layer, and it sits at the order of the GUIs of the app. It takes a press where what ImGui drew in the last frame covers it, and it hears every press that the game keeps, as ImGui always did, so a tap on empty space still ends the editing of a field.
class ImGuiLayer final : public Layer {
  public:
    // Tells whether the UI answers a navigation action itself, such as accept while a control has the focus.
    using ActionAnswer = std::function<bool(NavigationInput::Action action)>;

    ImGuiLayer(Panes& panes, graphics::Device& graphicsDevice, platform::Window& hostWindow, platform::System& hostSystem, std::span<const std::uint8_t> defaultFontData, std::span<const std::uint8_t> monospaceFontData);

    [[nodiscard]] Backend& getBackend() noexcept {
        return backend;
    }
    [[nodiscard]] const Backend& getBackend() const noexcept {
        return backend;
    }

    void setActionAnswer(ActionAnswer value) {
        actionAnswer = std::move(value);
    }

    // Starts the frame of ImGui, where the navigation actions that a layer above this one holds stay up.
    void beginFrame(float deltaSeconds, const graphics::Viewport& viewport, const input::Input& input, const NavigationInput& navigation, const InputRouter& router);

    // The navigation actions that a layer above this one held when the frame began, which the focus navigator leaves alone too.
    [[nodiscard]] const std::bitset<NavigationInput::kActionCount>& getWithheldActions() const noexcept {
        return withheld;
    }

    // The focus of the window and the area of the on-screen keyboard in design units, which reach ImGui through this layer.
    void setFocused(bool value);
    void setKeyboardArea(const math::Rect2D& designArea);

    // Hands ImGui an event, which this layer does for the events it hears and the debug layer for the events of its windows.
    void feed(const PointerEvent& event);
    void feed(const KeyEvent& event);
    void feed(const TextEvent& event);

    // Hands a pointer that a GUI took to the pointer frame of the UI alone, while Dear ImGui sees the pointer away from its windows.
    void record(const PointerEvent& event);

    [[nodiscard]] int getOrder() const noexcept override {
        return kGuiOrder;
    }
    [[nodiscard]] bool hitTest(math::Vec2 point) const override;

    // The pane that takes the pointer at a point, or nothing where a window or an open popup of ImGui keeps it.
    [[nodiscard]] std::optional<Panes::Id> findPointerPane(math::Vec2 point) const {
        return backend.findPointerPane(point);
    }
    bool handlePointer(const PointerEvent& event) override;
    bool handleKey(const KeyEvent& event) override;
    bool handleText(const TextEvent& event) override;
    bool handleAction(const ActionEvent& event) override;

    // ImGui keeps the mouse and the keyboard by its own rules, such as a drag that left its item or a field that edits, and a finger that lands on what it drew besides a play area.
    [[nodiscard]] bool isUsingPointer(bool held) const override;
    [[nodiscard]] bool isUsingPress(const PointerEvent& down) const override;
    [[nodiscard]] bool isUsingKeyboard(bool held) const override;
    void draw(const DrawContext& context) override;
    [[nodiscard]] bool isAnimating() const override;

  private:
    Backend backend;
    ActionAnswer actionAnswer;
    std::bitset<NavigationInput::kActionCount> withheld;
};

} // namespace haylen::ui
