#include "NativeDemoIslandWindow.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

#include "NativeDemoPicture.hpp"

namespace native_demo_plugin {

struct NativeDemoIslandWindow::Native {
    static constexpr UINT_PTR kTimer = 1;
    static constexpr UINT kFrameMilliseconds = 1000 / NativeDemoPicture::kFramesPerSecond;
    static constexpr int kMaxSide = 2048;
    static constexpr const wchar_t* kClass = L"NativeDemoIsland";

    HWND window = nullptr;
    Listener listener;
    std::vector<std::uint8_t> pixels;
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();

    // Draws the island at the time of the clock into pixels of the size of the window, so it shows without a stretch.
    void paint() {
        PAINTSTRUCT painting{};
        HDC context = BeginPaint(window, &painting);
        RECT client{};
        GetClientRect(window, &client);
        const int width = std::clamp(static_cast<int>(client.right - client.left), 1, kMaxSide);
        const int height = std::clamp(static_cast<int>(client.bottom - client.top), 1, kMaxSide);
        pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
        const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - started;
        const int frame = static_cast<int>(elapsed.count() * NativeDemoPicture::kFramesPerSecond);
        NativeDemoPicture::drawIsland(pixels, width, height, frame, true);

        BITMAPINFO bitmap{};
        bitmap.bmiHeader.biSize = sizeof(bitmap.bmiHeader);
        bitmap.bmiHeader.biWidth = width;
        bitmap.bmiHeader.biHeight = -height;
        bitmap.bmiHeader.biPlanes = 1;
        bitmap.bmiHeader.biBitCount = 32;
        bitmap.bmiHeader.biCompression = BI_RGB;
        SetDIBitsToDevice(context, 0, 0, static_cast<DWORD>(width), static_cast<DWORD>(height), 0, 0, 0, static_cast<UINT>(height), pixels.data(), &bitmap, DIB_RGB_COLORS);
        EndPaint(window, &painting);
    }

    static LRESULT CALLBACK procedure(HWND handle, UINT message, WPARAM wParam, LPARAM lParam) {
        auto* native = reinterpret_cast<Native*>(GetWindowLongPtrW(handle, GWLP_USERDATA));
        if (native == nullptr) {
            return DefWindowProcW(handle, message, wParam, lParam);
        }

        switch (message) {
        case WM_TIMER:
            InvalidateRect(handle, nullptr, FALSE);
            return 0;
        case WM_PAINT:
            native->paint();
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_LBUTTONDOWN:
            SetFocus(handle);
            return 0;
        case WM_LBUTTONUP:
            native->listener.tapped();
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_TAB) {
                native->listener.left(GetKeyState(VK_SHIFT) >= 0);
                return 0;
            }

            break;
        default:
            break;
        }

        return DefWindowProcW(handle, message, wParam, lParam);
    }
};

// The window opens hidden, and the platform shows it once it places it.
NativeDemoIslandWindow::NativeDemoIslandWindow(std::uint64_t parent, Listener value) : native(std::make_unique<Native>()) {
    native->listener = std::move(value);
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW type{};
    type.lpfnWndProc = &Native::procedure;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_HAND));
    type.lpszClassName = Native::kClass;
    if (RegisterClassW(&type) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        throw std::runtime_error("Windows refused the class of the window of the island view of Native Demo.");
    }

    native->window = CreateWindowExW(0, Native::kClass, L"The island of the demo", WS_CHILD | WS_CLIPSIBLINGS | WS_TABSTOP, 0, 0, 1, 1, reinterpret_cast<HWND>(static_cast<std::uintptr_t>(parent)), nullptr, instance, nullptr);
    if (native->window == nullptr) {
        throw std::runtime_error("Windows refused the window of the island view of Native Demo.");
    }

    SetWindowLongPtrW(native->window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(native.get()));
    setRunning(true);
}

NativeDemoIslandWindow::~NativeDemoIslandWindow() {
    DestroyWindow(native->window);
}

std::uint64_t NativeDemoIslandWindow::getHandle() const noexcept {
    return reinterpret_cast<std::uintptr_t>(native->window);
}

void NativeDemoIslandWindow::setRunning(bool value) {
    if (value) {
        SetTimer(native->window, Native::kTimer, Native::kFrameMilliseconds, nullptr);
        return;
    }

    KillTimer(native->window, Native::kTimer);
}

void NativeDemoIslandWindow::focus() {
    SetFocus(native->window);
}

} // namespace native_demo_plugin
