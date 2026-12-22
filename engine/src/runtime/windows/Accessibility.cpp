#include "runtime/windows/Accessibility.hpp"

#include <ole2.h>
#include <uiautomation.h>

#include "platform/SystemStateService.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Process.hpp"
#include "runtime/windows/AccessibilityRoot.hpp"
#include "runtime/windows/AccessibilityTree.hpp"

namespace haylen::platform::windows {

std::optional<LRESULT> Accessibility::answer(HWND window, WPARAM wParam, LPARAM lParam) {
    if (static_cast<long>(lParam) != static_cast<long>(UiaRootObjectId)) {
        return std::nullopt;
    }

    asked = true;
    return UiaReturnRawElementProvider(window, wParam, lParam, getTree(window).getRoot().Get());
}

bool Accessibility::isWanted() const noexcept {
    BOOL screenReader = FALSE;
    SystemParametersInfoW(SPI_GETSCREENREADER, 0, &screenReader, 0);
    return asked || screenReader != FALSE;
}

void Accessibility::update(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
    getTree(static_cast<HWND>(NativeWindow::getHandle())).update(elements, changes, {NativeWindow::getFramebufferSize().x, NativeWindow::getFramebufferSize().y});
}

void Accessibility::announce(std::string_view text, bool interrupt) {
    getTree(static_cast<HWND>(NativeWindow::getHandle())).announce(text, interrupt);
}

void Accessibility::addHostedWindow(std::uint64_t view, HWND window) {
    hosts->add(view, window);
}

void Accessibility::removeHostedWindow(std::uint64_t view) {
    hosts->remove(view);
}

void Accessibility::release() noexcept {
    if (tree == nullptr) {
        return;
    }

    tree->disconnect();
    UiaReturnRawElementProvider(tree->getWindow(), 0, 0, nullptr);
    tree.reset();
}

// The window keeps one tree for every app that runs in it, which each app fills with its own elements.
AccessibilityTree& Accessibility::getTree(HWND window) {
    if (tree == nullptr) {
        tree = std::make_shared<AccessibilityTree>(window, [](const platform::Accessibility::Request& request) { Process::getCurrent().getSystemState().reportAccessibilityAction(request); }, hosts);
    }

    return *tree;
}

} // namespace haylen::platform::windows
