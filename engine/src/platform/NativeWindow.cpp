#include "platform/NativeWindow.hpp"

#include "platform/Process.hpp"

namespace haylen::platform {

bool NativeWindow::isOpen() noexcept {
    const NativeWindow* window = Process::getCurrent().getWindow();
    return window != nullptr && window->queryOpen();
}

void* NativeWindow::getHandle() noexcept {
    const NativeWindow* window = Process::getCurrent().getWindow();
    return window != nullptr ? window->queryHandle() : nullptr;
}

void* NativeWindow::getDisplay() noexcept {
    const NativeWindow* window = Process::getCurrent().getWindow();
    return window != nullptr ? window->queryDisplay() : nullptr;
}

math::Vec2 NativeWindow::getFramebufferSize() noexcept {
    return Process::getCurrent().getWindow()->queryFramebufferSize();
}

float NativeWindow::getScale() noexcept {
    return Process::getCurrent().getWindow()->queryScale();
}

} // namespace haylen::platform
