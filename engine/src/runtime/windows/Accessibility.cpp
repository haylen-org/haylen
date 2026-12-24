#include "runtime/windows/Accessibility.hpp"

#include <algorithm>

#include <ole2.h>
#include <uiautomation.h>

#include "haylen/platform/BoundaryGuard.hpp"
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
    return asked || isScreenReaderOn();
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

// The procedure of the window of the output answers the requests of UI Automation for its root, and passes every other message on to SDL.
void Accessibility::addOutputWindow(std::uint32_t output, HWND window) {
    const OutputWindow* added = findOutput(output);
    if (added != nullptr && added->window == window) {
        return;
    }

    removeOutputWindow(output);
    OutputWindow& entry = outputs.emplace_back(OutputWindow{.output = output, .window = window});
    entry.tree = std::make_shared<AccessibilityTree>(window, [](const platform::Accessibility::Request& request) { Process::getCurrent().getSystemState().reportAccessibilityAction(request); }, hosts);
    SetPropW(window, kOutputProperty, this);
    entry.previous = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&outputProcedure)));
}

void Accessibility::removeOutputWindow(std::uint32_t output) noexcept {
    OutputWindow* entry = findOutput(output);
    if (entry == nullptr) {
        return;
    }

    releaseOutput(*entry);
    std::erase_if(outputs, [output](const OutputWindow& kept) { return kept.output == output; });
}

bool Accessibility::isOutputWanted(std::uint32_t output) const noexcept {
    const OutputWindow* entry = findOutput(output);
    return entry != nullptr && (entry->asked || isScreenReaderOn());
}

// The target of an output covers the client area of its window pixel for pixel.
void Accessibility::updateOutput(std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
    OutputWindow* entry = findOutput(output);
    if (entry == nullptr) {
        return;
    }

    RECT client{};
    GetClientRect(entry->window, &client);
    entry->tree->update(elements, changes, {static_cast<float>(client.right), static_cast<float>(client.bottom)});
}

Accessibility::OutputWindow* Accessibility::findOutput(std::uint32_t output) noexcept {
    const auto found = std::ranges::find(outputs, output, &OutputWindow::output);
    return found != outputs.end() ? &*found : nullptr;
}

const Accessibility::OutputWindow* Accessibility::findOutput(std::uint32_t output) const noexcept {
    const auto found = std::ranges::find(outputs, output, &OutputWindow::output);
    return found != outputs.end() ? &*found : nullptr;
}

LRESULT CALLBACK Accessibility::outputProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    return BoundaryGuard::run(__func__, 0, [&] { return static_cast<Accessibility*>(GetPropW(window, kOutputProperty))->handleOutput(window, message, wParam, lParam); });
}

LRESULT Accessibility::handleOutput(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    const auto found = std::ranges::find(outputs, window, &OutputWindow::window);
    if (found == outputs.end()) {
        return DefWindowProcW(window, message, wParam, lParam);
    }

    if (message == WM_GETOBJECT && static_cast<long>(lParam) == static_cast<long>(UiaRootObjectId)) {
        found->asked = true;
        return UiaReturnRawElementProvider(window, wParam, lParam, found->tree->getRoot().Get());
    }

    return CallWindowProcW(found->previous, window, message, wParam, lParam);
}

// Clients that still hold a provider of the window hear that it is gone, and the window passes its messages straight to SDL again.
void Accessibility::releaseOutput(OutputWindow& entry) noexcept {
    entry.tree->disconnect();
    UiaReturnRawElementProvider(entry.window, 0, 0, nullptr);
    SetWindowLongPtrW(entry.window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(entry.previous));
    RemovePropW(entry.window, kOutputProperty);
}

bool Accessibility::isScreenReaderOn() noexcept {
    BOOL screenReader = FALSE;
    SystemParametersInfoW(SPI_GETSCREENREADER, 0, &screenReader, 0);
    return screenReader != FALSE;
}

// The window keeps one tree for every app that runs in it, which each app fills with its own elements.
AccessibilityTree& Accessibility::getTree(HWND window) {
    if (tree == nullptr) {
        tree = std::make_shared<AccessibilityTree>(window, [](const platform::Accessibility::Request& request) { Process::getCurrent().getSystemState().reportAccessibilityAction(request); }, hosts);
    }

    return *tree;
}

} // namespace haylen::platform::windows
