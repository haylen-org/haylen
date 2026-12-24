#include "NativeDemoIslandWindow.hpp"

#include <stdexcept>

namespace native_demo_plugin {

// The platform of these systems shows the views of engine parts only in the stream mode, so it never asks for the window.
struct NativeDemoIslandWindow::Native {};

NativeDemoIslandWindow::NativeDemoIslandWindow(std::uint64_t, Listener) {
    throw std::runtime_error("This system takes no child window of a plugin in the window of an app, so the island view of Native Demo shows only in the stream mode.");
}

NativeDemoIslandWindow::~NativeDemoIslandWindow() = default;

std::uint64_t NativeDemoIslandWindow::getHandle() const noexcept {
    return 0;
}

void NativeDemoIslandWindow::setRunning(bool) {}

void NativeDemoIslandWindow::focus() {}

} // namespace native_demo_plugin
