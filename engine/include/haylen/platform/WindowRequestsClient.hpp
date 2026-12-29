// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `3394370dec962ef0e4aa1f383d45378fe86288a0e4b0de60db3aa2cb7626999b`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/DeviceScreenClient.hpp"
#include "haylen/platform/WindowClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.WindowRequests`, which calls the table of its provider. The requests that owners other than the app make of the window that the app shares with them, such as a video player that keeps the screen on, a capture that locks the orientation or a tool that shows a cursor of its own. Each resource combines the value of the app with the requests by a written rule: the screen stays on while any request asks for it, the frame rate is the fastest that the app or a request asks for, where 0 is the fastest, and the newest request that lasts decides fullscreen, the mode of the mouse, the cursor, the orientation lock, the status bar and the navigation bar. The window takes the value of the app back once no request of a resource lasts, and a call of the app that a request holds answers `denied`. The engine provides it for the window of every app.
class WindowRequestsClient final {
  public:
    // A request of fullscreen on or off, at the mode that the desktop runs in.
    struct FullscreenRequest {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WINDOW_REQUESTS_FULLSCREEN_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.WindowRequests.FullscreenRequest";

        HaylenOwner owner{};
        bool fullscreen{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWindowRequestsFullscreenRequest toC(const FullscreenRequest& value) noexcept {
            HaylenPlatformWindowRequestsFullscreenRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = value.owner;
            result.fullscreen = value.fullscreen;
            return result;
        }
        [[nodiscard]] static FullscreenRequest fromC(const HaylenPlatformWindowRequestsFullscreenRequest& value) noexcept {
            FullscreenRequest result;
            result.owner = value.owner;
            result.fullscreen = value.fullscreen;
            result.next = value.header.next;
            return result;
        }
    };

    // A request of a mode of the mouse.
    struct MouseModeRequest {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WINDOW_REQUESTS_MOUSE_MODE_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.WindowRequests.MouseModeRequest";

        HaylenOwner owner{};
        WindowClient::MouseMode mode{};
        bool raw{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWindowRequestsMouseModeRequest toC(const MouseModeRequest& value) noexcept {
            HaylenPlatformWindowRequestsMouseModeRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = value.owner;
            result.mode = static_cast<std::uint32_t>(value.mode);
            result.raw = value.raw;
            return result;
        }
        [[nodiscard]] static MouseModeRequest fromC(const HaylenPlatformWindowRequestsMouseModeRequest& value) noexcept {
            MouseModeRequest result;
            result.owner = value.owner;
            result.mode = static_cast<WindowClient::MouseMode>(value.mode);
            result.raw = value.raw;
            result.next = value.header.next;
            return result;
        }
    };

    // A request of the cursor over the window.
    struct CursorRequest {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WINDOW_REQUESTS_CURSOR_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.WindowRequests.CursorRequest";

        HaylenOwner owner{};
        WindowClient::Cursor cursor{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWindowRequestsCursorRequest toC(const CursorRequest& value) noexcept {
            HaylenPlatformWindowRequestsCursorRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = value.owner;
            result.cursor = static_cast<std::uint32_t>(value.cursor);
            return result;
        }
        [[nodiscard]] static CursorRequest fromC(const HaylenPlatformWindowRequestsCursorRequest& value) noexcept {
            CursorRequest result;
            result.owner = value.owner;
            result.cursor = static_cast<WindowClient::Cursor>(value.cursor);
            result.next = value.header.next;
            return result;
        }
    };

    // A request of a lock of the orientation of the screen.
    struct OrientationLockRequest {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WINDOW_REQUESTS_ORIENTATION_LOCK_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.WindowRequests.OrientationLockRequest";

        HaylenOwner owner{};
        DeviceScreenClient::Orientation orientation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWindowRequestsOrientationLockRequest toC(const OrientationLockRequest& value) noexcept {
            HaylenPlatformWindowRequestsOrientationLockRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = value.owner;
            result.orientation = static_cast<std::uint32_t>(value.orientation);
            return result;
        }
        [[nodiscard]] static OrientationLockRequest fromC(const HaylenPlatformWindowRequestsOrientationLockRequest& value) noexcept {
            OrientationLockRequest result;
            result.owner = value.owner;
            result.orientation = static_cast<DeviceScreenClient::Orientation>(value.orientation);
            result.next = value.header.next;
            return result;
        }
    };

    // A request of how the status bar shows.
    struct StatusBarRequest {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WINDOW_REQUESTS_STATUS_BAR_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.WindowRequests.StatusBarRequest";

        HaylenOwner owner{};
        DeviceScreenClient::StatusBar statusBar{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWindowRequestsStatusBarRequest toC(const StatusBarRequest& value) noexcept {
            HaylenPlatformWindowRequestsStatusBarRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = value.owner;
            result.statusBar = static_cast<std::uint32_t>(value.statusBar);
            return result;
        }
        [[nodiscard]] static StatusBarRequest fromC(const HaylenPlatformWindowRequestsStatusBarRequest& value) noexcept {
            StatusBarRequest result;
            result.owner = value.owner;
            result.statusBar = static_cast<DeviceScreenClient::StatusBar>(value.statusBar);
            result.next = value.header.next;
            return result;
        }
    };

    // A request of whether the navigation bar shows.
    struct NavigationBarRequest {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WINDOW_REQUESTS_NAVIGATION_BAR_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.WindowRequests.NavigationBarRequest";

        HaylenOwner owner{};
        bool visible{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWindowRequestsNavigationBarRequest toC(const NavigationBarRequest& value) noexcept {
            HaylenPlatformWindowRequestsNavigationBarRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = value.owner;
            result.visible = value.visible;
            return result;
        }
        [[nodiscard]] static NavigationBarRequest fromC(const HaylenPlatformWindowRequestsNavigationBarRequest& value) noexcept {
            NavigationBarRequest result;
            result.owner = value.owner;
            result.visible = value.visible;
            result.next = value.header.next;
            return result;
        }
    };

    // A request that keeps the screen on and its saver away while the app shows.
    struct KeepScreenOnRequest {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WINDOW_REQUESTS_KEEP_SCREEN_ON_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.WindowRequests.KeepScreenOnRequest";

        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWindowRequestsKeepScreenOnRequest toC(const KeepScreenOnRequest& value) noexcept {
            HaylenPlatformWindowRequestsKeepScreenOnRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static KeepScreenOnRequest fromC(const HaylenPlatformWindowRequestsKeepScreenOnRequest& value) noexcept {
            KeepScreenOnRequest result;
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    // A request of a frame rate.
    struct FrameRateRequest {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WINDOW_REQUESTS_FRAME_RATE_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.WindowRequests.FrameRateRequest";

        HaylenOwner owner{};
        std::int32_t framesPerSecond{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWindowRequestsFrameRateRequest toC(const FrameRateRequest& value) noexcept {
            HaylenPlatformWindowRequestsFrameRateRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = value.owner;
            result.framesPerSecond = value.framesPerSecond;
            return result;
        }
        [[nodiscard]] static FrameRateRequest fromC(const HaylenPlatformWindowRequestsFrameRateRequest& value) noexcept {
            FrameRateRequest result;
            result.owner = value.owner;
            result.framesPerSecond = value.framesPerSecond;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.WindowRequests";

    WindowRequestsClient() = default;
    explicit WindowRequestsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformWindowRequestsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle addFullscreen(const WindowRequestsClient::FullscreenRequest& request, HaylenCallback answer) const {
        const HaylenPlatformWindowRequestsFullscreenRequest requestValue = WindowRequestsClient::FullscreenRequest::toC(request);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addFullscreen(self, &requestValue, answer, &result, failure.getError());
        failure.check(code, kName, "addFullscreen");
        return result;
    }

    HaylenHandle addMouseMode(const WindowRequestsClient::MouseModeRequest& request, HaylenCallback answer) const {
        const HaylenPlatformWindowRequestsMouseModeRequest requestValue = WindowRequestsClient::MouseModeRequest::toC(request);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addMouseMode(self, &requestValue, answer, &result, failure.getError());
        failure.check(code, kName, "addMouseMode");
        return result;
    }

    HaylenHandle addCursor(const WindowRequestsClient::CursorRequest& request) const {
        const HaylenPlatformWindowRequestsCursorRequest requestValue = WindowRequestsClient::CursorRequest::toC(request);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addCursor(self, &requestValue, &result, failure.getError());
        failure.check(code, kName, "addCursor");
        return result;
    }

    HaylenHandle addOrientationLock(const WindowRequestsClient::OrientationLockRequest& request, HaylenCallback answer) const {
        const HaylenPlatformWindowRequestsOrientationLockRequest requestValue = WindowRequestsClient::OrientationLockRequest::toC(request);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addOrientationLock(self, &requestValue, answer, &result, failure.getError());
        failure.check(code, kName, "addOrientationLock");
        return result;
    }

    HaylenHandle addStatusBar(const WindowRequestsClient::StatusBarRequest& request) const {
        const HaylenPlatformWindowRequestsStatusBarRequest requestValue = WindowRequestsClient::StatusBarRequest::toC(request);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addStatusBar(self, &requestValue, &result, failure.getError());
        failure.check(code, kName, "addStatusBar");
        return result;
    }

    HaylenHandle addNavigationBar(const WindowRequestsClient::NavigationBarRequest& request) const {
        const HaylenPlatformWindowRequestsNavigationBarRequest requestValue = WindowRequestsClient::NavigationBarRequest::toC(request);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addNavigationBar(self, &requestValue, &result, failure.getError());
        failure.check(code, kName, "addNavigationBar");
        return result;
    }

    HaylenHandle addKeepScreenOn(const WindowRequestsClient::KeepScreenOnRequest& request, HaylenCallback answer) const {
        const HaylenPlatformWindowRequestsKeepScreenOnRequest requestValue = WindowRequestsClient::KeepScreenOnRequest::toC(request);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addKeepScreenOn(self, &requestValue, answer, &result, failure.getError());
        failure.check(code, kName, "addKeepScreenOn");
        return result;
    }

    HaylenHandle addFrameRate(const WindowRequestsClient::FrameRateRequest& request) const {
        const HaylenPlatformWindowRequestsFrameRateRequest requestValue = WindowRequestsClient::FrameRateRequest::toC(request);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addFrameRate(self, &requestValue, &result, failure.getError());
        failure.check(code, kName, "addFrameRate");
        return result;
    }

    void remove(HaylenHandle request) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, request, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenPlatformWindowRequestsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
