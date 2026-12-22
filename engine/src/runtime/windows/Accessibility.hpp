#pragma once

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>

#include "platform/AccessibilityElements.hpp"
#include "runtime/windows/AccessibilityHosts.hpp"

namespace haylen::platform::windows {

class AccessibilityTree;

// Serves the UI to the screen readers of Windows, such as Narrator, through UI Automation: the window of the app answers `WM_GETOBJECT` with the root provider of its tree, the elements act through `AccessibilityRelay`, and the tree raises the events of focus, structure, properties, live regions and text, and the notifications of announcements. The accessibility service and the desktop window hold it for the process.
class Accessibility final {
  public:
    // Answers the request of UI Automation for the root of the window, and nothing for the other requests of `WM_GETOBJECT`, which the window passes on.
    [[nodiscard]] std::optional<LRESULT> answer(HWND window, WPARAM wParam, LPARAM lParam);

    // Whether a screen reader runs or a client of UI Automation asked the window for its elements.
    [[nodiscard]] bool isWanted() const noexcept;

    void update(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes);
    void announce(std::string_view text, bool interrupt);

    // Puts the child window of a native view inside the element of its node, until the view goes away.
    void addHostedWindow(std::uint64_t view, HWND window);
    void removeHostedWindow(std::uint64_t view);

    // Lets go of the providers as the window is destroyed, so clients that hold one hear that the window is gone, and a later window gets a tree of its own.
    void release() noexcept;

  private:
    [[nodiscard]] AccessibilityTree& getTree(HWND window);

    std::shared_ptr<AccessibilityTree> tree;
    std::shared_ptr<AccessibilityHosts> hosts = std::make_shared<AccessibilityHosts>();
    std::atomic<bool> asked = false;
};

} // namespace haylen::platform::windows
