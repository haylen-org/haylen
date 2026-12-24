#pragma once

#include <cstdint>
#include <functional>
#include <memory>

namespace native_demo_plugin {

// The child window of the island view on Windows, a child of the window of the app that the platform places, clips, fades and stacks, which draws the island at the frames per second of the video while it runs at the size the platform gives it, and tells a click on it and a Tab that leaves it. Its messages arrive on the frame thread, which owns the window of the app. The other desktops take the file of the folder `unavailable`, which refuses to open it.
class NativeDemoIslandWindow final {
  public:
    // What the window tells the view: a click that lifts over it, and a Tab that leaves it forward or, with Shift, backward.
    struct Listener {
        std::function<void()> tapped;
        std::function<void(bool forward)> left;
    };

    NativeDemoIslandWindow(std::uint64_t parent, Listener value);
    ~NativeDemoIslandWindow();

    NativeDemoIslandWindow(const NativeDemoIslandWindow&) = delete;
    NativeDemoIslandWindow& operator=(const NativeDemoIslandWindow&) = delete;

    [[nodiscard]] std::uint64_t getHandle() const noexcept;
    void setRunning(bool value);
    void focus();

  private:
    // The window and its pixels as the system of the file keeps them.
    struct Native;

    std::unique_ptr<Native> native;
};

} // namespace native_demo_plugin
