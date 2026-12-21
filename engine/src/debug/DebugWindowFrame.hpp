#pragma once

#include <memory>
#include <string_view>
#include <utility>

#include "haylen/core/Json.hpp"
#include "haylen/debug/DebugWindow.hpp"

namespace haylen::ui {
class Gui;
class UiPlugin;
} // namespace haylen::ui

namespace haylen::debug {

// Shows a window of the debug tools as a GUI in the debug layer of the UI: a `window` node in the debug theme with the title of the window, a close button and the body of the window in an area that scrolls, which first shows along the edge of the safe area that the window asks for. The GUI lives as long as the frame, so the window keeps its place, its scroll and its focus while it hides and shows again.
class DebugWindowFrame final {
  public:
    static constexpr float kMargin = 16.0F;
    static constexpr std::string_view kWindowId = "debugWindow";

    explicit DebugWindowFrame(std::shared_ptr<DebugWindow> shown) noexcept : window(std::move(shown)) {}

    // Hands the window the events of its nodes, updates it `seconds` after the frame that updated it last and adds its GUI to the debug layer, while the window is shown.
    void show(ui::UiPlugin& ui, double seconds);

    [[nodiscard]] DebugWindow& getWindow() const noexcept {
        return *window;
    }

    // The GUI of the window, which exists once the window first showed.
    [[nodiscard]] const std::shared_ptr<ui::Gui>& getGui() const noexcept {
        return gui;
    }

    // Whether the window showed in the last frame that showed the windows.
    [[nodiscard]] bool isOpen() const noexcept {
        return open;
    }

  private:
    [[nodiscard]] core::Json buildTree(ui::UiPlugin& ui) const;

    // Hands the window the events of its nodes, and returns `false` once the person closed it.
    bool deliver();

    std::shared_ptr<DebugWindow> window;
    std::shared_ptr<ui::Gui> gui;
    bool open = false;
};

} // namespace haylen::debug
