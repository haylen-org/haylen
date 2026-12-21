// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `8d594980a362ffbeb13dae79af3bc92c75e5f587c02a904dc40b29f864f576be`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Desktop`, which calls the table of its provider. The desktop of a platform where the app runs in a window that moves among other windows, as on Windows, macOS and Linux. The runtime of a platform provides it only where the platform has such a desktop.
class DesktopClient final {
  public:
    // Where clicks pass through the window to what lies under it.
    enum class Passthrough : std::uint32_t {
        Off,
        Whole,
        Regions,
    };

    // The options of the window that the platform turns into its decorations, window levels and hints at once, because they depend on each other there.
    struct Style {
        bool transparent{};
        bool resizable{};
        bool decorated{};
        bool alwaysOnTop{};
        bool shownInTaskbar{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDesktopStyle toC(const Style& value) noexcept {
            HaylenPlatformDesktopStyle result{};
            result.header.type = HAYLEN_PLATFORM_DESKTOP_STYLE_TYPE;
            result.header.next = value.next;
            result.transparent = value.transparent;
            result.resizable = value.resizable;
            result.decorated = value.decorated;
            result.alwaysOnTop = value.alwaysOnTop;
            result.shownInTaskbar = value.shownInTaskbar;
            return result;
        }
        [[nodiscard]] static Style fromC(const HaylenPlatformDesktopStyle& value) noexcept {
            Style result;
            result.transparent = value.transparent;
            result.resizable = value.resizable;
            result.decorated = value.decorated;
            result.alwaysOnTop = value.alwaysOnTop;
            result.shownInTaskbar = value.shownInTaskbar;
            result.next = value.header.next;
            return result;
        }
    };

    // A polygon of the window where the app keeps the mouse.
    struct Region {
        std::span<const HaylenVec2> points{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDesktopRegion toC(const Region& value) noexcept {
            HaylenPlatformDesktopRegion result{};
            result.header.type = HAYLEN_PLATFORM_DESKTOP_REGION_TYPE;
            result.header.next = value.next;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            return result;
        }
        [[nodiscard]] static Region fromC(const HaylenPlatformDesktopRegion& value) noexcept {
            Region result;
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.points, value.pointsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // What the window system of the session keeps to itself, so the window of the app takes only the rest of its options.
    struct Limits {
        bool placesWindows{};
        bool choosesLevels{};
        bool listsEveryWindow{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDesktopLimits toC(const Limits& value) noexcept {
            HaylenPlatformDesktopLimits result{};
            result.header.type = HAYLEN_PLATFORM_DESKTOP_LIMITS_TYPE;
            result.header.next = value.next;
            result.placesWindows = value.placesWindows;
            result.choosesLevels = value.choosesLevels;
            result.listsEveryWindow = value.listsEveryWindow;
            return result;
        }
        [[nodiscard]] static Limits fromC(const HaylenPlatformDesktopLimits& value) noexcept {
            Limits result;
            result.placesWindows = value.placesWindows;
            result.choosesLevels = value.choosesLevels;
            result.listsEveryWindow = value.listsEveryWindow;
            result.next = value.header.next;
            return result;
        }
    };

    // The window of the app for the engine parts of plugins that open windows of their own over it. On macOS `handle` is the address of the `NSWindow` of the app, which Objective-C reads back with a `__bridge` cast, and `display` is 0. On Windows `handle` is the `HWND` of the app and `display` is 0. On Linux `handle` is the X11 `Window` of the app and `display` is the address of the `Display` of the connection of the engine, which belongs to the frame thread, so a part that runs a window of its own opens its own connection, where the id names the same window, since X11 ids belong to the server.
    struct NativeWindow {
        std::uint64_t handle{};
        std::uint64_t display{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDesktopNativeWindow toC(const NativeWindow& value) noexcept {
            HaylenPlatformDesktopNativeWindow result{};
            result.header.type = HAYLEN_PLATFORM_DESKTOP_NATIVE_WINDOW_TYPE;
            result.header.next = value.next;
            result.handle = value.handle;
            result.display = value.display;
            return result;
        }
        [[nodiscard]] static NativeWindow fromC(const HaylenPlatformDesktopNativeWindow& value) noexcept {
            NativeWindow result;
            result.handle = value.handle;
            result.display = value.display;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.Desktop";
    static constexpr std::string_view kAbsent = "This platform has no desktop, so the window of the app fills its screen or the place that the system gives it, takes no style, background, place, passthrough or drag of its own, and gives native libraries no window.";

    DesktopClient() = default;
    explicit DesktopClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformDesktopTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void setWindowStyle(const DesktopClient::Style& style) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformDesktopStyle styleValue = DesktopClient::Style::toC(style);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setWindowStyle(self, &styleValue, failure.getError());
        failure.check(code, kName, "setWindowStyle");
    }

    void setWindowBackground(haylen::math::Color color) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setWindowBackground(self, haylen::core::ContractValues::toC(color));
    }

    void setWindowFrame(haylen::math::Rect2D frame) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setWindowFrame(self, haylen::core::ContractValues::toC(frame), failure.getError());
        failure.check(code, kName, "setWindowFrame");
    }

    void setMousePassthrough(DesktopClient::Passthrough mode, std::span<const HaylenPlatformDesktopRegion> regions) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMousePassthrough(self, static_cast<std::uint32_t>(mode), regions.data(), regions.size(), failure.getError());
        failure.check(code, kName, "setMousePassthrough");
    }

    void startWindowDrag() const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->startWindowDrag(self, failure.getError());
        failure.check(code, kName, "startWindowDrag");
    }

    [[nodiscard]] DesktopClient::Limits getWindowLimits() const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenPlatformDesktopLimits result{};
        table->getWindowLimits(self, &result);
        return DesktopClient::Limits::fromC(result);
    }

    void watchWindow() const noexcept {
        if (table == nullptr) {
            return;
        }
        table->watchWindow(self);
    }

    void updateWindow() const noexcept {
        if (table == nullptr) {
            return;
        }
        table->updateWindow(self);
    }

    [[nodiscard]] DesktopClient::NativeWindow getNativeWindow() const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenPlatformDesktopNativeWindow result{};
        table->getNativeWindow(self, &result);
        return DesktopClient::NativeWindow::fromC(result);
    }

  private:
    const HaylenPlatformDesktopTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::DesktopClient::Passthrough> : EnumTable<haylen::platform::DesktopClient::Passthrough> {
    static constexpr std::array<Entry, 3> kNames{{{"off", Value::Off}, {"whole", Value::Whole}, {"regions", Value::Regions}}};
};

} // namespace haylen::core
