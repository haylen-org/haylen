#pragma once

#include <windows.h>

#include <cstdint>
#include <mutex>
#include <unordered_map>

namespace haylen::platform::windows {

// The child windows that show the native views of plugins, by the number of their view, which the element of UI Automation of the node of a view holds as its last child. The frame thread adds and removes them, and UI Automation reads them from any thread.
class AccessibilityHosts final {
  public:
    void add(std::uint64_t view, HWND window);
    void remove(std::uint64_t view);

    // The window of a view, or nothing for a view without one.
    [[nodiscard]] HWND find(std::uint64_t view) const;

    // The view that a window shows, or 0 for a window of no view.
    [[nodiscard]] std::uint64_t findView(HWND window) const;

  private:
    mutable std::mutex mutex;
    std::unordered_map<std::uint64_t, HWND> windows;
};

} // namespace haylen::platform::windows
