#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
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

// The layer of the GUIs of the debug tools, above every other layer. The debug plugin adds the GUI of each window that shows in a frame, and of each surface that covers the safe area under the windows, such as the pick on the screen. The UI draws them after the GUIs of the app, the surfaces first, and shows them to the layer of the GUIs on top of them, and this layer draws them over the layers of plugins and hands the layer of the GUIs the input that lands on them, before any layer of a plugin sees it.
class DebugLayer final : public Layer {
  public:
    // The name of the root window of ImGui that the UI draws the surfaces in.
    static constexpr std::string_view kSurfacesWindow = "##haylen-debug-surfaces";

    DebugLayer(GuiLayer& guis, Backend& drawing) noexcept;

    [[nodiscard]] int getOrder() const noexcept override {
        return kDebugOrder;
    }

    // Adds the GUI of a window of the debug tools that shows in this frame, once.
    void add(std::shared_ptr<Gui> gui);

    // Adds the GUI of a surface of the debug tools that shows in this frame, once, which covers the safe area under their windows and takes every pointer that lands on it and on no window.
    void addSurface(std::shared_ptr<Gui> gui);

    // The UI draws the GUIs that the frame added between these calls, in the frame of ImGui, and the begin returns `false` when no GUI was added, which then needs no end.
    [[nodiscard]] bool beginWindows();
    void endWindows();

    // The GUIs of the windows and of the surfaces that the last frame drew, each in the order they were added.
    [[nodiscard]] const std::vector<std::shared_ptr<Gui>>& getGuis() const noexcept {
        return drawn;
    }
    [[nodiscard]] const std::vector<std::shared_ptr<Gui>>& getSurfaces() const noexcept {
        return drawnSurfaces;
    }

    // Whether a window or a surface of the debug tools of the last frame covers a point.
    [[nodiscard]] bool hitTest(math::Vec2 point) const override;
    bool handlePointer(const PointerEvent& event) override;
    bool handleKey(const KeyEvent& event) override;
    bool handleText(const TextEvent& event) override;
    bool handleAction(const ActionEvent& event) override;
    void draw(const DrawContext& context) override;

  private:
    struct Window {
        ImGuiID id = 0;
        bool surfaces = false;
        math::Rect area{};
    };

    struct Pointer {
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        std::uint64_t id = 0;
        bool taken = false;
    };

    // Whether a node of a GUI of the debug tools has the focus.
    [[nodiscard]] bool isFocused() const;
    [[nodiscard]] bool hasWindows() const;
    [[nodiscard]] bool isOnWindow(math::Vec2 point) const;

    GuiLayer& guiLayer;
    Backend& backend;

    // The GUIs that the frame added and those that the last frame drew, which keep their storage from frame to frame.
    std::vector<std::shared_ptr<Gui>> added;
    std::vector<std::shared_ptr<Gui>> drawn;
    std::vector<std::shared_ptr<Gui>> addedSurfaces;
    std::vector<std::shared_ptr<Gui>> drawnSurfaces;

    // The root windows of ImGui that the GUIs of the debug tools drew in the frame of ImGui that the count names, surfaces first, which the input of the next frame lands on.
    std::vector<Window> windows;
    int windowsFrame = -1;
    int firstWindow = 0;

    // The pointers, keys and actions that are down, and whether this layer took them, since a press that the game keeps reaches every layer without being theirs.
    std::vector<Pointer> pointers;
    std::vector<input::Key> keys;
    std::vector<NavigationInput::Action> actions;
};

} // namespace haylen::ui
