// The screens of Windows and Linux. On Windows a screen is a window that the window of the app owns, created on the frame thread, whose messages the message loop of the app dispatches, and which disables the window of the app while it shows. On Linux it is an X11 window with a connection of its own, transient for the window of the app and marked as its modal dialog, whose events a thread of the part reads.

#include "NativeDemoScreen.hpp"

#include <cstddef>
#include <string_view>
#include <utility>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stop_token>
#include <thread>
#endif

namespace native_demo_plugin {

#if defined(_WIN32)

struct NativeDemoScreen::Showing {
    static constexpr int kConfirm = 1;
    static constexpr int kDecline = 2;
    static constexpr int kWidth = 440;
    static constexpr int kHeight = 200;

    static constexpr std::string_view kGivenUp = R"({"message":"The app gave the screen up.","code":"cancelled"})";

    NativeDemoServices services;
    std::uint64_t screen = 0;
    HWND window = nullptr;
    HWND owner = nullptr;
    Content content;

    // Gives the window of the app back its input before the window of the screen goes, so Windows activates the window of the app again.
    void end(int ok, std::string_view json) {
        HWND ending = window;
        if (ending == nullptr) {
            return;
        }
        window = nullptr;
        EnableWindow(owner, TRUE);
        DestroyWindow(ending);
        services.finishScreen(screen, ok != 0, json);
    }

    // The window holds its record from the end of `open` on, and the messages before that one need no record.
    static LRESULT CALLBACK procedure(HWND handle, UINT message, WPARAM wParam, LPARAM lParam) {
        auto* showing = reinterpret_cast<Showing*>(GetWindowLongPtrW(handle, GWLP_USERDATA));
        if (showing == nullptr) {
            return DefWindowProcW(handle, message, wParam, lParam);
        }
        if (message == WM_COMMAND && LOWORD(wParam) == kConfirm) {
            if (showing->content.onConfirm) {
                showing->content.onConfirm();
            }
            showing->end(1, showing->content.confirmed);
            return 0;
        }
        if (message == WM_COMMAND && LOWORD(wParam) == kDecline) {
            showing->end(showing->content.declined ? 1 : 0, showing->content.declined.value_or(showing->content.closed));
            return 0;
        }
        if (message == WM_CLOSE) {
            showing->end(0, showing->content.closed);
            return 0;
        }
        return DefWindowProcW(handle, message, wParam, lParam);
    }

    static std::wstring wide(const std::string& text) {
        const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
        if (length <= 0) {
            return {};
        }
        std::wstring converted(static_cast<std::size_t>(length), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, converted.data(), length);
        converted.pop_back();
        return converted;
    }
};

void NativeDemoScreen::open(const NativeDemoServices& services, std::uint64_t screen, Content content) {
    const HaylenPlatformNativeHandlesHandles window = services.getWindow();
    if (window.system != HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_WIN32) {
        services.finishScreen(screen, false, R"({"message":"The app has no window yet.","code":"noWindow"})");
        return;
    }

    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW type{};
    type.lpfnWndProc = &Showing::procedure;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
    type.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    type.lpszClassName = L"NativeDemoScreen";
    RegisterClassW(&type);

    // The window opens centered over the window of the app, which owns it, so it stays above the app and goes with it.
    auto* owner = reinterpret_cast<HWND>(static_cast<std::uintptr_t>(window.window));
    RECT ownerRect{};
    GetWindowRect(owner, &ownerRect);
    const int left = (ownerRect.left + ownerRect.right - Showing::kWidth) / 2;
    const int top = (ownerRect.top + ownerRect.bottom - Showing::kHeight) / 2;
    HWND created = CreateWindowExW(WS_EX_DLGMODALFRAME, L"NativeDemoScreen", Showing::wide(content.title).c_str(), WS_POPUP | WS_CAPTION | WS_SYSMENU, left, top, Showing::kWidth, Showing::kHeight, owner, nullptr, instance, nullptr);
    CreateWindowExW(0, L"STATIC", Showing::wide(content.question).c_str(), WS_CHILD | WS_VISIBLE | SS_CENTER, 20, 24, Showing::kWidth - 40, 48, created, nullptr, instance, nullptr);
    if (content.declineLabel) {
        CreateWindowExW(0, L"BUTTON", Showing::wide(*content.declineLabel).c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP, Showing::kWidth / 2 - 150, 96, 140, 32, created, reinterpret_cast<HMENU>(static_cast<INT_PTR>(Showing::kDecline)), instance, nullptr);
    }
    const int confirmLeft = content.declineLabel ? Showing::kWidth / 2 + 10 : Showing::kWidth / 2 - 70;
    CreateWindowExW(0, L"BUTTON", Showing::wide(content.confirmLabel).c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, confirmLeft, 96, 140, 32, created, reinterpret_cast<HMENU>(static_cast<INT_PTR>(Showing::kConfirm)), instance, nullptr);

    showing->services = services;
    showing->screen = screen;
    showing->window = created;
    showing->owner = owner;
    showing->content = std::move(content);
    SetWindowLongPtrW(created, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(showing.get()));
    EnableWindow(owner, FALSE);
    ShowWindow(created, SW_SHOW);
}

void NativeDemoScreen::cancel(std::uint64_t screen) {
    if (showing->screen == screen) {
        close();
    }
}

void NativeDemoScreen::close() {
    showing->end(0, Showing::kGivenUp);
}

#else

// The screen that shows and the thread of its window, which the frame thread stops when the app gives the screen up.
struct NativeDemoScreen::Showing {
    static constexpr int kWidth = 440;
    static constexpr int kHeight = 200;
    static constexpr int kButton = 140;
    static constexpr int kDeclineLeft = 70;
    static constexpr std::string_view kGivenUp = R"({"message":"The app gave the screen up.","code":"cancelled"})";

    static constexpr std::chrono::milliseconds kPoll{15};

    std::uint64_t screen = 0;
    std::jthread window;

    // The left edge of Confirm, at the right of Decline when the screen has one, and alone in the middle otherwise.
    static int confirmLeft(const Content& content) {
        return content.declineLabel ? 230 : (kWidth - kButton) / 2;
    }

    static bool inside(int x, int y, int left) {
        return x >= left && x < left + kButton && y >= 110 && y < 142;
    }

    static void drawButton(Display* display, Window window, GC context, int left, const std::string& label) {
        XDrawRectangle(display, window, context, left, 110, kButton, 32);
        XDrawString(display, window, context, left + 12, 131, label.c_str(), static_cast<int>(label.size()));
    }

    static void draw(Display* display, Window window, GC context, const Content& content) {
        XClearWindow(display, window);
        XDrawString(display, window, context, 24, 40, content.title.c_str(), static_cast<int>(content.title.size()));
        XDrawString(display, window, context, 24, 72, content.question.c_str(), static_cast<int>(content.question.size()));
        if (content.declineLabel) {
            drawButton(display, window, context, kDeclineLeft, *content.declineLabel);
        }
        drawButton(display, window, context, confirmLeft(content), content.confirmLabel);
    }

    // Runs the window on a connection of its own until the person answers, closes it or the app gives it up, and ends the screen from this thread.
    static void run(const std::stop_token& stop, const NativeDemoServices& services, std::uint64_t id, Window owner, const Content& content) {
        Display* display = XOpenDisplay(nullptr);
        if (display == nullptr) {
            services.finishScreen(id, false, R"({"message":"The screen could not reach the X server.","code":"noWindow"})");
            return;
        }
        const int number = DefaultScreen(display);
        Window window = XCreateSimpleWindow(display, RootWindow(display, number), 0, 0, kWidth, kHeight, 1, BlackPixel(display, number), WhitePixel(display, number));
        XStoreName(display, window, content.title.c_str());
        XSetTransientForHint(display, window, owner);
        Atom type = XInternAtom(display, "_NET_WM_WINDOW_TYPE", False);
        Atom dialog = XInternAtom(display, "_NET_WM_WINDOW_TYPE_DIALOG", False);
        XChangeProperty(display, window, type, XA_ATOM, 32, PropModeReplace, reinterpret_cast<unsigned char*>(&dialog), 1);
        Atom state = XInternAtom(display, "_NET_WM_STATE", False);
        Atom modal = XInternAtom(display, "_NET_WM_STATE_MODAL", False);
        XChangeProperty(display, window, state, XA_ATOM, 32, PropModeReplace, reinterpret_cast<unsigned char*>(&modal), 1);
        Atom deleteWindow = XInternAtom(display, "WM_DELETE_WINDOW", False);
        XSetWMProtocols(display, window, &deleteWindow, 1);
        XSelectInput(display, window, ExposureMask | ButtonPressMask);
        XMapRaised(display, window);
        GC graphics = XCreateGC(display, window, 0, nullptr);
        XSetForeground(display, graphics, BlackPixel(display, number));

        std::optional<std::string> ending;
        int ok = 0;
        std::mutex mutex;
        std::condition_variable_any wake;
        while (!ending) {
            if (stop.stop_requested()) {
                ending = std::string(kGivenUp);
                break;
            }

            while (XPending(display) > 0 && !ending) {
                XEvent event;
                XNextEvent(display, &event);
                const bool pressed = event.type == ButtonPress;
                if (event.type == Expose) {
                    draw(display, window, graphics, content);
                } else if (pressed && inside(event.xbutton.x, event.xbutton.y, confirmLeft(content))) {
                    if (content.onConfirm) {
                        content.onConfirm();
                    }
                    ending = content.confirmed;
                    ok = 1;
                } else if (pressed && content.declineLabel && inside(event.xbutton.x, event.xbutton.y, kDeclineLeft)) {
                    ok = content.declined ? 1 : 0;
                    ending = content.declined.value_or(content.closed);
                } else if (event.type == ClientMessage && static_cast<Atom>(event.xclient.data.l[0]) == deleteWindow) {
                    ending = content.closed;
                }
            }
            std::unique_lock lock(mutex);
            wake.wait_for(lock, stop, kPoll, [] { return false; });
        }

        XFreeGC(display, graphics);
        XDestroyWindow(display, window);
        XCloseDisplay(display);
        services.finishScreen(id, ok != 0, *ending);
    }
};

void NativeDemoScreen::open(const NativeDemoServices& services, std::uint64_t screen, Content content) {
    const HaylenPlatformNativeHandlesHandles window = services.getWindow();
    if (window.system == HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_WAYLAND) {
        services.finishScreen(screen, false, R"({"message":"The screens of Native Demo open as X11 windows, and the app runs on Wayland.","code":"unsupported"})");
        return;
    }

    if (window.system != HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_X11) {
        services.finishScreen(screen, false, R"({"message":"The app has no window yet.","code":"noWindow"})");
        return;
    }

    const auto owner = static_cast<Window>(window.window);
    showing->screen = screen;
    // clang-format off
    showing->window = std::jthread([services, screen, owner, content = std::move(content)](const std::stop_token& stop) {
        Showing::run(stop, services, screen, owner, content);
    });
    // clang-format on
}

void NativeDemoScreen::cancel(std::uint64_t screen) {
    if (showing->screen == screen) {
        showing->window.request_stop();
    }
}

void NativeDemoScreen::close() {
    showing->window = {};
}

#endif

NativeDemoScreen::NativeDemoScreen() : showing(std::make_unique<Showing>()) {}

NativeDemoScreen::~NativeDemoScreen() = default;

} // namespace native_demo_plugin
