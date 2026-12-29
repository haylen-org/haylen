#include "runtime/windows/Desktop.hpp"

#include <shellscalingapi.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "core/WideText.hpp"
#include "gpu/windows/DisplayHeadroom.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#include "runtime/windows/Accessibility.hpp"

namespace haylen::platform::windows {

Desktop::Desktop(std::shared_ptr<Accessibility> value) : accessibility(std::move(value)) {}

HWND Desktop::getWindow() {
    return static_cast<HWND>(NativeWindow::getHandle());
}

float Desktop::getScale(HMONITOR monitor) {
    UINT dpiX = USER_DEFAULT_SCREEN_DPI;
    UINT dpiY = USER_DEFAULT_SCREEN_DPI;
    GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpiX, &dpiY);
    return static_cast<float>(dpiX) / static_cast<float>(USER_DEFAULT_SCREEN_DPI);
}

float Desktop::getDesktopScale() {
    return getScale(MonitorFromPoint({.x = 0, .y = 0}, MONITOR_DEFAULTTOPRIMARY));
}

RECT Desktop::getContent(HWND window) {
    RECT content{};
    GetClientRect(window, &content);
    MapWindowPoints(window, nullptr, reinterpret_cast<POINT*>(&content), 2);
    return content;
}

// The border and the title bar around a content area depend on the style of the window and the DPI of its monitor.
RECT Desktop::toOuterFrame(HWND window, RECT content) {
    const auto style = static_cast<DWORD>(GetWindowLongPtrW(window, GWL_STYLE));
    const auto exStyle = static_cast<DWORD>(GetWindowLongPtrW(window, GWL_EXSTYLE));
    AdjustWindowRectExForDpi(&content, style, FALSE, exStyle, GetDpiForWindow(window));
    return content;
}

// Borderless windows have no sizing border, so the app resizes them itself.
void Desktop::setStyle(const WindowStyle& value) {
    const HWND window = getWindow();
    const RECT content = getContent(window);

    constexpr LONG_PTR kKept = WS_VISIBLE | WS_MINIMIZE | WS_MAXIMIZE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN;
    LONG_PTR style = (GetWindowLongPtrW(window, GWL_STYLE) & kKept) | WS_SYSMENU | WS_MINIMIZEBOX;
    if (value.decorated) {
        style |= WS_CAPTION | (value.resizable ? WS_SIZEBOX | WS_MAXIMIZEBOX : 0);
    } else {
        style |= WS_POPUP;
    }

    // A tool window has no taskbar button, and the taskbar notices the change only when the window shows again.
    constexpr LONG_PTR kTaskbar = WS_EX_APPWINDOW | WS_EX_WINDOWEDGE | WS_EX_TOOLWINDOW;
    const LONG_PTR previousExStyle = GetWindowLongPtrW(window, GWL_EXSTYLE);
    const LONG_PTR exStyle = (previousExStyle & ~kTaskbar) | (value.shownInTaskbar ? WS_EX_APPWINDOW | WS_EX_WINDOWEDGE : WS_EX_TOOLWINDOW);
    SetWindowLongPtrW(window, GWL_STYLE, style);
    SetWindowLongPtrW(window, GWL_EXSTYLE, exStyle);

    // The content area stays where it was, and the outer frame follows the new border, while a minimized window keeps the frame it restores to.
    const RECT frame = toOuterFrame(window, content);
    const UINT keep = IsIconic(window) != FALSE ? SWP_NOMOVE | SWP_NOSIZE : 0;
    SetWindowPos(window, value.alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top, SWP_NOACTIVATE | SWP_FRAMECHANGED | keep);

    if ((exStyle & kTaskbar) != (previousExStyle & kTaskbar) && IsWindowVisible(window)) {
        ShowWindow(window, SW_HIDE);
        ShowWindow(window, SW_SHOWNA);
    }
}

math::Rect2D Desktop::getFrame() const {
    const HWND window = getWindow();
    const RECT content = IsIconic(window) != FALSE ? shownContent : getContent(window);
    const float scale = getDesktopScale();
    return {static_cast<float>(content.left) / scale, static_cast<float>(content.top) / scale, static_cast<float>(content.right - content.left) / scale, static_cast<float>(content.bottom - content.top) / scale};
}

// The window procedure of SDL holds a window that the person cannot resize at its size, so the frame of the app passes it until the window takes the frame.
void Desktop::setFrame(const math::Rect2D& value) {
    const HWND window = getWindow();
    const float scale = getDesktopScale();
    const RECT content{.left = std::lround(value.x * scale), .top = std::lround(value.y * scale), .right = std::lround(value.getRight() * scale), .bottom = std::lround(value.getBottom() * scale)};
    const RECT frame = toOuterFrame(window, content);
    placing = true;
    if (IsIconic(window) != FALSE) {
        setRestoredFrame(window, frame);
        shownContent = content;
        Player::postEvent({.type = Event::Type::WindowMoved});
        return;
    }

    SetWindowPos(window, nullptr, frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top, SWP_NOZORDER | SWP_NOACTIVATE);
    placing = false;
}

// Windows keeps the normal position that a minimized window returns to, which counts from the work area of its monitor, except for a tool window.
void Desktop::setRestoredFrame(HWND window, RECT frame) {
    if ((GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) == 0) {
        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        GetMonitorInfoW(MonitorFromRect(&frame, MONITOR_DEFAULTTONEAREST), &monitor);
        OffsetRect(&frame, monitor.rcMonitor.left - monitor.rcWork.left, monitor.rcMonitor.top - monitor.rcWork.top);
    }

    WINDOWPLACEMENT placement{};
    placement.length = sizeof(placement);
    GetWindowPlacement(window, &placement);
    placement.flags = 0;
    placement.showCmd = SW_SHOWMINNOACTIVE;
    placement.rcNormalPosition = frame;
    SetWindowPlacement(window, &placement);
}

// The paths of the display configuration join the source that a monitor of the desktop draws from to the monitor itself, whose device path stays the same across runs and reconnections, and whose friendly name the settings of Windows show. A source without a path, such as the display of a remote session, keeps the name of its device as its id, and a monitor without a friendly name keeps it as its name.
Desktop::Identity Desktop::identify(std::wstring_view device) {
    Identity identity{.id = core::WideText::toUtf8(device), .name = core::WideText::toUtf8(device)};
    UINT32 pathCount = 0;
    UINT32 modeCount = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS) {
        return identity;
    }

    std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr) != ERROR_SUCCESS) {
        return identity;
    }

    for (UINT32 index = 0; index < pathCount; ++index) {
        const DISPLAYCONFIG_PATH_INFO& path = paths[index];
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
        source.header = {.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, .size = static_cast<UINT32>(sizeof(source)), .adapterId = path.sourceInfo.adapterId, .id = path.sourceInfo.id};
        if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS || device != source.viewGdiDeviceName) {
            continue;
        }

        DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
        target.header = {.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, .size = static_cast<UINT32>(sizeof(target)), .adapterId = path.targetInfo.adapterId, .id = path.targetInfo.id};
        if (DisplayConfigGetDeviceInfo(&target.header) != ERROR_SUCCESS) {
            continue;
        }

        identity.id = core::WideText::toUtf8(target.monitorDevicePath);
        if (target.monitorFriendlyDeviceName[0] != L'\0') {
            identity.name = core::WideText::toUtf8(target.monitorFriendlyDeviceName);
        }

        return identity;
    }

    return identity;
}

// The modes of a monitor in true color, each size and rate once.
std::vector<Display::Mode> Desktop::getModes(const wchar_t* device, float scale) {
    std::vector<Display::Mode> modes;
    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    for (DWORD index = 0; EnumDisplaySettingsW(device, index, &mode) != FALSE; ++index) {
        const Display::Mode found{.width = static_cast<int>(mode.dmPelsWidth), .height = static_cast<int>(mode.dmPelsHeight), .refreshRate = static_cast<float>(mode.dmDisplayFrequency), .pixelDensity = scale};
        if (mode.dmBitsPerPel >= 24 && std::ranges::find(modes, found) == modes.end()) {
            modes.push_back(found);
        }
    }

    return modes;
}

// A rate of 0 or 1 is the default rate of the hardware, which Windows does not tell.
BOOL CALLBACK Desktop::addDisplay(HMONITOR monitor, HDC, LPRECT, LPARAM list) {
    // clang-format off
    return BoundaryGuard::run(__func__, FALSE, [&]() -> BOOL {
        DisplayList& found = *reinterpret_cast<DisplayList*>(list);
        MONITORINFOEXW info{};
        info.cbSize = sizeof(info);
        if (GetMonitorInfoW(monitor, &info) == FALSE) {
            return TRUE;
        }

        DEVMODEW current{};
        current.dmSize = sizeof(current);
        const float rate = EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &current) != FALSE && current.dmDisplayFrequency > 1 ? static_cast<float>(current.dmDisplayFrequency) : 0.0F;
        const float scale = found.desktopScale;
        const auto toPoints = [scale](const RECT& area) { return math::Rect2D{static_cast<float>(area.left) / scale, static_cast<float>(area.top) / scale, static_cast<float>(area.right - area.left) / scale, static_cast<float>(area.bottom - area.top) / scale}; };
        Identity identity = identify(info.szDevice);
        const float monitorScale = getScale(monitor);
        found.displays.push_back({.id = std::move(identity.id), .name = std::move(identity.name), .bounds = toPoints(info.rcMonitor), .workArea = toPoints(info.rcWork), .pixelDensity = monitorScale, .refreshRate = rate, .headroom = gpu::DisplayHeadroom::find(monitor), .primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0, .modes = getModes(info.szDevice, monitorScale)});
        return TRUE;
    });
    // clang-format on
}

// The work area of a monitor leaves out the taskbar and the bars that dock to its edges.
std::vector<Display> Desktop::getDisplays() {
    DisplayList list{.desktopScale = getDesktopScale()};
    EnumDisplayMonitors(nullptr, nullptr, &addDisplay, reinterpret_cast<LPARAM>(&list));
    return list.displays;
}

std::string Desktop::getWindowDisplayId() {
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(MonitorFromWindow(getWindow(), MONITOR_DEFAULTTOPRIMARY), &info);
    return identify(info.szDevice).id;
}

// Only a layered window lets clicks through, and a layered window shows nothing until it has an opacity.
void Desktop::setPassthrough(Window::Passthrough mode, std::span<const math::Polygon2D::Outline> value) {
    passthrough = mode;
    regions.assign(value.begin(), value.end());
    const HWND window = getWindow();
    const LONG_PTR exStyle = GetWindowLongPtrW(window, GWL_EXSTYLE);
    if (mode == Window::Passthrough::Off) {
        SetWindowLongPtrW(window, GWL_EXSTYLE, exStyle & ~(WS_EX_LAYERED | WS_EX_TRANSPARENT));
        clickThrough = false;
        return;
    }

    if ((exStyle & WS_EX_LAYERED) == 0) {
        SetWindowLongPtrW(window, GWL_EXSTYLE, exStyle | WS_EX_LAYERED);
        SetLayeredWindowAttributes(window, 0, 255, LWA_ALPHA);
    }
}

void Desktop::setClickThrough(bool value) {
    if (value == clickThrough) {
        return;
    }

    clickThrough = value;
    const HWND window = getWindow();
    const LONG_PTR exStyle = GetWindowLongPtrW(window, GWL_EXSTYLE);
    SetWindowLongPtrW(window, GWL_EXSTYLE, value ? exStyle | WS_EX_TRANSPARENT : exStyle & ~WS_EX_TRANSPARENT);
}

// The move loop of the system runs the frames of the app from a timer of SDL, so the drag starts from the window procedure between frames.
void Desktop::startDrag() {
    PostMessageW(getWindow(), kStartDragMessage, 0, 0);
}

// SDL leaves a minimized window that is fullscreen as it is, so Windows restores the window, as its button in the taskbar does.
void Desktop::raise() {
    const HWND window = getWindow();
    if (IsIconic(window)) {
        ShowWindow(window, SW_RESTORE);
    }

    SetForegroundWindow(window);
}

// The window keeps the desktop in a property, which its procedure reads, before the procedure stands in front of the one of SDL.
void Desktop::watch() {
    const HWND window = getWindow();
    shownContent = getContent(window);
    placing = false;
    SetPropW(window, kProperty, this);
    sdlProcedure = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&windowProcedure)));

    // Windows tells no message when the brightness or the SDR white of a monitor changes, only the event of the display information of the window.
    colorChanges = std::make_unique<gpu::AdvancedColorChanges>(window, [] { Player::postEvent({.type = Event::Type::DisplaysChanged}); });
    if (!queue.getMissing().empty()) {
        core::Log::info("{} The headroom of a display follows only the changes of its monitor.", queue.getMissing());
    } else if (!colorChanges->getMissing().empty()) {
        core::Log::info("{}", colorChanges->getMissing());
    }
}

void Desktop::update() {
    if (passthrough == Window::Passthrough::Off) {
        return;
    }

    const HWND window = getWindow();
    POINT cursor{};
    GetCursorPos(&cursor);
    ScreenToClient(window, &cursor);
    RECT client{};
    GetClientRect(window, &client);
    const bool inside = PtInRect(&client, cursor) != FALSE;
    const float scale = client.right > 0 ? NativeWindow::getFramebufferSize().x / static_cast<float>(client.right) : 1.0F;
    const math::Vec2 pixel{static_cast<float>(cursor.x) * scale, static_cast<float>(cursor.y) * scale};

    // The window keeps the mouse it has while a button is down, so a press that starts over the app also ends there.
    const bool pressed = GetAsyncKeyState(VK_LBUTTON) < 0 || GetAsyncKeyState(VK_RBUTTON) < 0 || GetAsyncKeyState(VK_MBUTTON) < 0;
    if (!pressed) {
        setClickThrough(passthrough == Window::Passthrough::Whole || !inside || !isOverRegion(pixel));
    }

    // A window that lets clicks through hears no mouse moves either, so the app hears them from here.
    if (clickThrough) {
        followPointer(pixel, inside);
    }
}

bool Desktop::isOverRegion(math::Vec2 pixel) const {
    return std::ranges::any_of(regions, [pixel](const math::Polygon2D::Outline& region) { return math::Geometry2D::contains(region, pixel); });
}

void Desktop::followPointer(math::Vec2 pixel, bool inside) {
    if (inside && (!pointerInside || pixel != pointer)) {
        Player::handleEvent({.type = Event::Type::MouseMove, .position = pixel});
    } else if (!inside && pointerInside) {
        Player::handleEvent({.type = Event::Type::MouseLeave, .position = pixel});
    }

    pointer = pixel;
    pointerInside = inside;
}

LRESULT CALLBACK Desktop::windowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    return BoundaryGuard::run(__func__, 0, [&] { return static_cast<Desktop*>(GetPropW(window, kProperty))->handle(window, message, wParam, lParam); });
}

LRESULT Desktop::handle(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case kStartDragMessage: {
        if (GetAsyncKeyState(VK_LBUTTON) >= 0) {
            return 0;
        }

        ReleaseCapture();
        SendMessageW(window, WM_SYSCOMMAND, SC_MOVE | HTCAPTION, 0);

        // The move loop keeps the release of the button, which the backend and the app still need to hear.
        POINT cursor{};
        GetCursorPos(&cursor);
        ScreenToClient(window, &cursor);
        PostMessageW(window, WM_LBUTTONUP, 0, MAKELPARAM(static_cast<WORD>(cursor.x), static_cast<WORD>(cursor.y)));
        return 0;
    }
    case WM_WINDOWPOSCHANGED:
        if (IsIconic(window) == FALSE) {
            shownContent = getContent(window);
            placing = false;
        }

        break;
    case WM_GETMINMAXINFO:
        if (placing) {
            return DefWindowProcW(window, message, wParam, lParam);
        }

        break;
    case WM_MOVE:
        Player::postEvent({.type = Event::Type::WindowMoved});
        break;
    case WM_DISPLAYCHANGE:
    case WM_DPICHANGED:
        Player::postEvent({.type = Event::Type::DisplaysChanged});
        break;
    case WM_SETTINGCHANGE:
        if (wParam == SPI_SETWORKAREA) {
            Player::postEvent({.type = Event::Type::DisplaysChanged});
        }

        break;
    case WM_GETOBJECT:
        if (const std::optional<LRESULT> answered = accessibility->answer(window, wParam, lParam)) {
            return *answered;
        }

        break;
    case WM_DESTROY:
        accessibility->release();
        colorChanges.reset();
        break;
    case WM_NCDESTROY:
        RemovePropW(window, kProperty);
        break;
    default:
        break;
    }

    return CallWindowProcW(sdlProcedure, window, message, wParam, lParam);
}

} // namespace haylen::platform::windows
