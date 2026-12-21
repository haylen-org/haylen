#pragma once

#include <windows.h>

#include <atomic>
#include <memory>
#include <optional>
#include <string_view>

#include "platform/AccessibilityElements.hpp"

namespace haylen::platform {

class WindowsAccessibilityTree;

// Serves the UI to the screen readers of Windows, such as Narrator, through UI Automation: the window of the app answers `WM_GETOBJECT` with the root provider of its tree, the elements act through `AccessibilityRelay`, and the tree raises the events of focus, structure, properties, live regions and text, and the notifications of announcements. The accessibility service and the desktop window hold it for the process.
class WindowsAccessibility final {
  public:
    // Answers the request of UI Automation for the root of the window, and nothing for the other requests of `WM_GETOBJECT`, which the window passes on.
    [[nodiscard]] std::optional<LRESULT> answer(HWND window, WPARAM wParam, LPARAM lParam);

    // Whether a screen reader runs or a client of UI Automation asked the window for its elements.
    [[nodiscard]] bool isWanted() const noexcept;

    void update(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes);
    void announce(std::string_view text, bool interrupt);

    // Lets go of the providers as the window is destroyed, so clients that hold one hear that the window is gone, and a later window gets a tree of its own.
    void release() noexcept;

  private:
    [[nodiscard]] WindowsAccessibilityTree& getTree(HWND window);

    std::shared_ptr<WindowsAccessibilityTree> tree;
    std::atomic<bool> asked = false;
};

} // namespace haylen::platform
