#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include <imgui.h>

#include "haylen/input/Key.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/layers/Layer.hpp"

namespace haylen::ui {

class Backend;
class Gui;
class GuiLayer;
class ImGuiLayer;

// The layer of the windows of the debug tools, above every other layer. The debug plugin adds the GUI of each window that shows in a frame, the UI draws them after the GUIs of the app and shows them to the layer of the GUIs on top of them, and this layer draws them over the layers of plugins and hands the layer of the GUIs the input that lands on them, before any layer of a plugin sees it. The surface of the pick on the screen, which Dear ImGui draws under the windows, hears through the ImGui layer the presses that land on it and on no window.
class DebugLayer final : public Layer {
  public:
    DebugLayer(GuiLayer& guis, ImGuiLayer& imgui) noexcept;

    [[nodiscard]] int getOrder() const noexcept override {
        return kDebugOrder;
    }

    // Adds the GUI of a window of the debug tools that shows in this frame, once.
    void add(std::shared_ptr<Gui> gui);

    // The UI draws the GUIs that the frame added between these calls, in the frame of ImGui, and the begin returns `false` when no GUI was added, which then needs no end.
    [[nodiscard]] bool beginWindows();
    void endWindows();

    // The debug plugin begins the windows of ImGui of the surface of the pick between these calls, in the frame of ImGui.
    void beginSurface();
    void endSurface();

    // The GUIs of the windows that the last frame drew, in the order they were added.
    [[nodiscard]] const std::vector<std::shared_ptr<Gui>>& getGuis() const noexcept {
        return drawn;
    }

    // Whether a window of the debug tools of the last frame covers a point.
    [[nodiscard]] bool hitTest(math::Vec2 point) const override;
    bool handlePointer(const PointerEvent& event) override;
    bool handleKey(const KeyEvent& event) override;
    bool handleText(const TextEvent& event) override;
    bool handleAction(const ActionEvent& event) override;
    void draw(const DrawContext& context) override;

  private:
    struct Window {
        ImGuiID id = 0;
        math::Rect area{};
    };

    struct Pointer {
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        std::uint64_t id = 0;
        bool taken = false;
        bool surface = false;
    };

    // Whether a node of a window of the debug tools has the focus.
    [[nodiscard]] bool isFocused() const;
    [[nodiscard]] bool hasWindows() const;
    [[nodiscard]] bool isOnSurface(math::Vec2 point) const;

    // Collects the root windows of ImGui that began since the count, which take the mouse, with their areas.
    void collectWindows(int first, std::vector<Window>& found) const;

    GuiLayer& guiLayer;
    ImGuiLayer& imguiLayer;
    Backend& backend;

    // The GUIs that the frame added and those that the last frame drew, which keep their storage from frame to frame.
    std::vector<std::shared_ptr<Gui>> added;
    std::vector<std::shared_ptr<Gui>> drawn;

    // The windows of ImGui that the windows of the debug tools drew in the frame of ImGui that the count names, which the input of the next frame lands on.
    std::vector<Window> windows;
    int windowsFrame = -1;
    int firstWindow = 0;
    std::vector<Window> surface;
    int surfaceFrame = -1;
    int firstSurface = 0;

    // The pointers, keys and actions that are down, and whether this layer took them, since a press that the game keeps reaches every layer without being theirs.
    std::vector<Pointer> pointers;
    std::vector<input::Key> keys;
    std::vector<NavigationInput::Action> actions;
};

} // namespace haylen::ui
