// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `02e5456fead8a5f17ad00e37183cd171cf97dee8f04cdc61018e6244a8d41907`.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/GpuSurface.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Window`, which calls the table of its provider. The window that the app draws into, as the platform shows it: the surface that the GPU device of each graphics API draws into, the size and scale of its framebuffer, fullscreen, the title, the cursor, the mode of the mouse, closing, whether an app may end itself, the splash screen, the halts of the debugger, focus, the screen saver, the frame rate and the pixel density cap. The engine keeps everything else of the window, such as the style it asked for, the orientation and the share of the text input. The runtime of every platform that shows an app provides it.
class WindowClient final {
  public:
    // The cursor of the system that the pointer shows over the window.
    enum class Cursor : std::uint32_t {
        Default,
        Arrow,
        IBeam,
        Crosshair,
        PointingHand,
        ResizeHorizontal,
        ResizeVertical,
        ResizeDiagonalDown,
        ResizeDiagonalUp,
        ResizeAll,
        NotAllowed,
    };

    // How the mouse behaves over the window.
    enum class MouseMode : std::uint32_t {
        Normal,
        Hidden,
        Locked,
        Confined,
        ConfinedHidden,
    };

    // The display that a fullscreen covers and the exact mode that it runs it in, which the engine found among the displays of `haylen.platform.SystemDisplays`.
    struct FullscreenTarget {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WINDOW_FULLSCREEN_TARGET_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Window.FullscreenTarget";

        std::string_view display{};
        bool exclusive{};
        std::int32_t width{};
        std::int32_t height{};
        float refreshRate{};
        float pixelDensity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWindowFullscreenTarget toC(const FullscreenTarget& value) noexcept {
            HaylenPlatformWindowFullscreenTarget result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.display = haylen::core::ContractValues::toC(value.display);
            result.exclusive = value.exclusive;
            result.width = value.width;
            result.height = value.height;
            result.refreshRate = value.refreshRate;
            result.pixelDensity = value.pixelDensity;
            return result;
        }
        [[nodiscard]] static FullscreenTarget fromC(const HaylenPlatformWindowFullscreenTarget& value) noexcept {
            FullscreenTarget result;
            result.display = haylen::core::ContractValues::fromC(value.display);
            result.exclusive = value.exclusive;
            result.width = value.width;
            result.height = value.height;
            result.refreshRate = value.refreshRate;
            result.pixelDensity = value.pixelDensity;
            result.next = value.header.next;
            return result;
        }
    };

    // What a request of `setMouseMode` asks for besides the mode.
    struct MouseModeOptions {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WINDOW_MOUSE_MODE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Window.MouseModeOptions";

        bool raw{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWindowMouseModeOptions toC(const MouseModeOptions& value) noexcept {
            HaylenPlatformWindowMouseModeOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.raw = value.raw;
            return result;
        }
        [[nodiscard]] static MouseModeOptions fromC(const HaylenPlatformWindowMouseModeOptions& value) noexcept {
            MouseModeOptions result;
            result.raw = value.raw;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.Window";
    static constexpr std::string_view kAbsent = "This platform shows no window.";

    WindowClient() = default;
    explicit WindowClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformWindowTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void openFor(haylen::gpu::Api api) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openFor(self, static_cast<std::uint32_t>(api), failure.getError());
        failure.check(code, kName, "openFor");
    }

    [[nodiscard]] haylen::gpu::Api getApi() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return static_cast<haylen::gpu::Api>(table->getApi(self));
    }

    [[nodiscard]] bool hasArea() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->hasArea(self);
    }

    [[nodiscard]] GpuSurface getSurface() const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenPlatformGpuSurface result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSurface(self, &result, failure.getError());
        failure.check(code, kName, "getSurface");
        return GpuSurface::fromC(result);
    }

    [[nodiscard]] bool isContextLost() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->isContextLost(self);
    }

    void renewContext() const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->renewContext(self, failure.getError());
        failure.check(code, kName, "renewContext");
    }

    void closeSurface() const noexcept {
        if (table == nullptr) {
            return;
        }
        table->closeSurface(self);
    }

    [[nodiscard]] haylen::math::Vec2 getFramebufferSize() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return haylen::core::ContractValues::fromC(table->getFramebufferSize(self));
    }

    [[nodiscard]] float getPixelDensity() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->getPixelDensity(self);
    }

    [[nodiscard]] bool isFullscreen() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->isFullscreen(self);
    }

    void enterFullscreen(const WindowClient::FullscreenTarget& target, HaylenCallback answer) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformWindowFullscreenTarget targetValue = WindowClient::FullscreenTarget::toC(target);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->enterFullscreen(self, &targetValue, answer, failure.getError());
        failure.check(code, kName, "enterFullscreen");
    }

    void leaveFullscreen(HaylenCallback answer) const noexcept {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        });
        // clang-format on
        if (table == nullptr) {
            return;
        }
        handed.pass();
        table->leaveFullscreen(self, answer);
    }

    void setTitle(std::string_view value) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setTitle(self, haylen::core::ContractValues::toC(value));
    }

    void setCursor(WindowClient::Cursor value) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setCursor(self, static_cast<std::uint32_t>(value));
    }

    void setMouseMode(WindowClient::MouseMode mode, const WindowClient::MouseModeOptions& options, HaylenCallback answer) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformWindowMouseModeOptions optionsValue = WindowClient::MouseModeOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->setMouseMode(self, static_cast<std::uint32_t>(mode), &optionsValue, answer, failure.getError());
        failure.check(code, kName, "setMouseMode");
    }

    [[nodiscard]] bool canBeTransparent() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->canBeTransparent(self);
    }

    [[nodiscard]] bool isTakingFrames() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->isTakingFrames(self);
    }

    void requestClose() const noexcept {
        if (table == nullptr) {
            return;
        }
        table->requestClose(self);
    }

    void close() const noexcept {
        if (table == nullptr) {
            return;
        }
        table->close(self);
    }

    [[nodiscard]] bool canQuit() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->canQuit(self);
    }

    void endSplashScreen(float fadeOutSeconds) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->endSplashScreen(self, fadeOutSeconds);
    }

    [[nodiscard]] bool pumpHaltedEvents() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->pumpHaltedEvents(self);
    }

    void setFocusable(bool value) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setFocusable(self, value);
    }

    void suspendScreenSaver(HaylenCallback answer) const noexcept {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        });
        // clang-format on
        if (table == nullptr) {
            return;
        }
        handed.pass();
        table->suspendScreenSaver(self, answer);
    }

    void resumeScreenSaver(HaylenCallback answer) const noexcept {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        });
        // clang-format on
        if (table == nullptr) {
            return;
        }
        handed.pass();
        table->resumeScreenSaver(self, answer);
    }

    void setFrameRate(std::int32_t framesPerSecond) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setFrameRate(self, framesPerSecond);
    }

    void setVsync(bool value) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setVsync(self, value);
    }

    void setMaxPixelDensity(float cap) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setMaxPixelDensity(self, cap);
    }

  private:
    const HaylenPlatformWindowTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::WindowClient::Cursor> : EnumTable<haylen::platform::WindowClient::Cursor> {
    static constexpr std::array<Entry, 11> kNames{{{"default", Value::Default}, {"arrow", Value::Arrow}, {"iBeam", Value::IBeam}, {"crosshair", Value::Crosshair}, {"pointingHand", Value::PointingHand}, {"resizeHorizontal", Value::ResizeHorizontal}, {"resizeVertical", Value::ResizeVertical}, {"resizeDiagonalDown", Value::ResizeDiagonalDown}, {"resizeDiagonalUp", Value::ResizeDiagonalUp}, {"resizeAll", Value::ResizeAll}, {"notAllowed", Value::NotAllowed}}};
};

template <> struct EnumNames<haylen::platform::WindowClient::MouseMode> : EnumTable<haylen::platform::WindowClient::MouseMode> {
    static constexpr std::array<Entry, 5> kNames{{{"normal", Value::Normal}, {"hidden", Value::Hidden}, {"locked", Value::Locked}, {"confined", Value::Confined}, {"confinedHidden", Value::ConfinedHidden}}};
};

} // namespace haylen::core
