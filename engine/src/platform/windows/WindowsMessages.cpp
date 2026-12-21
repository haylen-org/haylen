#include "platform/windows/WindowsMessages.hpp"

#include <algorithm>
#include <stdexcept>

#include "platform/BoundaryGuard.hpp"

namespace haylen::platform {

WindowsMessages::~WindowsMessages() {
    close();
}

void WindowsMessages::add(Listener& listener) {
    if (window == nullptr) {
        open();
    }

    listeners.push_back(&listener);
}

void WindowsMessages::remove(Listener& listener) {
    std::erase(listeners, &listener);
    if (listeners.empty()) {
        close();
    }
}

// Windows sends its broadcasts to the top-level windows alone, never to a window of messages only, so the window is a hidden pop-up that never shows. The class registers once for the process.
void WindowsMessages::open() {
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &windowProcedure;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = kClassName;
    if (RegisterClassExW(&windowClass) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        throw std::runtime_error("Windows refused the class of the window that hears the changes of the system.");
    }

    window = CreateWindowExW(WS_EX_TOOLWINDOW, kClassName, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
    if (window == nullptr) {
        throw std::runtime_error("Windows refused the window that hears the changes of the system.");
    }

    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
}

void WindowsMessages::close() noexcept {
    if (window != nullptr) {
        DestroyWindow(window);
        window = nullptr;
    }
}

LRESULT CALLBACK WindowsMessages::windowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    // clang-format off
    return BoundaryGuard::run(__func__, 0, [&]() -> LRESULT {
        auto* messages = reinterpret_cast<WindowsMessages*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (messages != nullptr) {
            messages->heard.assign(messages->listeners.begin(), messages->listeners.end());
            for (Listener* listener : messages->heard) {
                if (std::ranges::find(messages->listeners, listener) != messages->listeners.end()) {
                    listener->receive(message, wParam, lParam);
                }
            }
        }

        return DefWindowProcW(window, message, wParam, lParam);
    });
    // clang-format on
}

} // namespace haylen::platform
