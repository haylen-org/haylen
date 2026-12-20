#include "platform/windows/WindowsAccessibility.hpp"

#include <ole2.h>
#include <uiautomation.h>

#include "platform/NativeWindow.hpp"
#include "platform/SystemStateService.hpp"
#include "platform/windows/WindowsAccessibilityRoot.hpp"
#include "platform/windows/WindowsAccessibilityTree.hpp"

namespace haylen::platform {

std::shared_ptr<WindowsAccessibilityTree> WindowsAccessibility::tree;
std::atomic<bool> WindowsAccessibility::asked = false;

std::optional<LRESULT> WindowsAccessibility::answer(HWND window, WPARAM wParam, LPARAM lParam) {
    if (static_cast<long>(lParam) != static_cast<long>(UiaRootObjectId)) {
        return std::nullopt;
    }

    asked = true;
    return UiaReturnRawElementProvider(window, wParam, lParam, getTree(window).getRoot().Get());
}

bool WindowsAccessibility::isWanted() noexcept {
    BOOL screenReader = FALSE;
    SystemParametersInfoW(SPI_GETSCREENREADER, 0, &screenReader, 0);
    return asked || screenReader != FALSE;
}

void WindowsAccessibility::update(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
    getTree(static_cast<HWND>(NativeWindow::getHandle())).update(elements, changes, {NativeWindow::getFramebufferSize().x, NativeWindow::getFramebufferSize().y});
}

void WindowsAccessibility::announce(std::string_view text, bool interrupt) {
    getTree(static_cast<HWND>(NativeWindow::getHandle())).announce(text, interrupt);
}

void WindowsAccessibility::release() noexcept {
    if (tree == nullptr) {
        return;
    }

    tree->disconnect();
    UiaReturnRawElementProvider(tree->getWindow(), 0, 0, nullptr);
    tree.reset();
}

// The window keeps one tree for every app that runs in it, which each app fills with its own elements.
WindowsAccessibilityTree& WindowsAccessibility::getTree(HWND window) {
    if (tree == nullptr) {
        tree = std::make_shared<WindowsAccessibilityTree>(window, [](const Accessibility::Request& request) { SystemStateService::reportAccessibilityAction(request); });
    }

    return *tree;
}

} // namespace haylen::platform
