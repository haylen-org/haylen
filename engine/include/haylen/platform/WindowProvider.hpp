// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `6ebde696fceb84f8fdf9b13c50681cbcf506a3afff520665517d4710755023d2`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/WindowClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Window`, whose object fills the table of the contract with the functions of the class.
class WindowProvider {
  public:
    virtual ~WindowProvider() = default;

    WindowProvider(const WindowProvider&) = delete;
    WindowProvider& operator=(const WindowProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WindowClient getClient() noexcept {
        return WindowClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WindowProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WindowProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] WindowClient getInner() const noexcept {
        return WindowClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void openFor(haylen::gpu::Api api) = 0;
    [[nodiscard]] virtual haylen::gpu::Api getApi() noexcept = 0;
    [[nodiscard]] virtual bool hasArea() noexcept = 0;
    [[nodiscard]] virtual GpuSurface getSurface() = 0;
    [[nodiscard]] virtual bool isContextLost() noexcept = 0;
    virtual void renewContext() = 0;
    virtual void closeSurface() noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec2 getFramebufferSize() noexcept = 0;
    [[nodiscard]] virtual float getPixelDensity() noexcept = 0;
    [[nodiscard]] virtual bool isFullscreen() noexcept = 0;
    virtual void enterFullscreen(const WindowClient::FullscreenTarget& target, HaylenCallback answer) = 0;
    virtual void leaveFullscreen(HaylenCallback answer) noexcept = 0;
    virtual void setTitle(std::string_view value) noexcept = 0;
    virtual void setCursor(WindowClient::Cursor value) noexcept = 0;
    virtual void setMouseMode(WindowClient::MouseMode mode, const WindowClient::MouseModeOptions& options, HaylenCallback answer) = 0;
    [[nodiscard]] virtual bool canBeTransparent() noexcept = 0;
    [[nodiscard]] virtual bool isTakingFrames() noexcept = 0;
    virtual void requestClose() noexcept = 0;
    virtual void close() noexcept = 0;
    [[nodiscard]] virtual bool canQuit() noexcept = 0;
    virtual void endSplashScreen(float fadeOutSeconds) noexcept = 0;
    [[nodiscard]] virtual bool pumpHaltedEvents() noexcept = 0;
    virtual void setFocusable(bool value) noexcept = 0;
    virtual void suspendScreenSaver(HaylenCallback answer) noexcept = 0;
    virtual void resumeScreenSaver(HaylenCallback answer) noexcept = 0;
    virtual void setFrameRate(std::int32_t framesPerSecond) noexcept = 0;
    virtual void setVsync(bool value) noexcept = 0;
    virtual void setMaxPixelDensity(float cap) noexcept = 0;

  protected:
    WindowProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult openForEntry(void* self, uint32_t api, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "openFor", {}}, [&] { static_cast<WindowProvider*>(self)->openFor(static_cast<haylen::gpu::Api>(api)); });
    }

    static uint32_t getApiEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "getApi", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<WindowProvider*>(self)->getApi()); });
    }

    static bool hasAreaEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "hasArea", {}}, [&]() noexcept { return static_cast<WindowProvider*>(self)->hasArea(); });
    }

    static HaylenResult getSurfaceEntry(void* self, HaylenPlatformGpuSurface* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "getSurface", {}}, [&] { *result = GpuSurface::toC(static_cast<WindowProvider*>(self)->getSurface()); });
    }

    static bool isContextLostEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "isContextLost", {}}, [&]() noexcept { return static_cast<WindowProvider*>(self)->isContextLost(); });
    }

    static HaylenResult renewContextEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "renewContext", {}}, [&] { static_cast<WindowProvider*>(self)->renewContext(); });
    }

    static void closeSurfaceEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "closeSurface", {}}, [&]() noexcept { static_cast<WindowProvider*>(self)->closeSurface(); });
    }

    static HaylenVec2 getFramebufferSizeEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "getFramebufferSize", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<WindowProvider*>(self)->getFramebufferSize()); });
    }

    static float getPixelDensityEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "getPixelDensity", {}}, [&]() noexcept { return static_cast<WindowProvider*>(self)->getPixelDensity(); });
    }

    static bool isFullscreenEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "isFullscreen", {}}, [&]() noexcept { return static_cast<WindowProvider*>(self)->isFullscreen(); });
    }

    static HaylenResult enterFullscreenEntry(void* self, const HaylenPlatformWindowFullscreenTarget* target, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "enterFullscreen", {{target == nullptr ? nullptr : &target->header, HAYLEN_PLATFORM_WINDOW_FULLSCREEN_TARGET_TYPE, "haylen.platform.Window.FullscreenTarget"}}}, [&]() noexcept {
            if (target != nullptr && target->header.type == HAYLEN_PLATFORM_WINDOW_FULLSCREEN_TARGET_TYPE) {
                static_cast<WindowProvider*>(self)->releaseChain(target->header.next);
            }
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(target->header.next, static_cast<WindowProvider*>(self)->getKnownChains(), WindowClient::kName, "enterFullscreen");
            const auto targetValue = WindowClient::FullscreenTarget::fromC(*target);
            handed.pass();
            static_cast<WindowProvider*>(self)->enterFullscreen(targetValue, answer);
        });
        // clang-format on
    }

    static void leaveFullscreenEntry(void* self, HaylenCallback answer) noexcept {
        // clang-format off
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "leaveFullscreen", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) noexcept -> void {
            handed.pass();
            static_cast<WindowProvider*>(self)->leaveFullscreen(answer);
        });
        // clang-format on
    }

    static void setTitleEntry(void* self, HaylenString value) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "setTitle", {}}, [&]() noexcept { static_cast<WindowProvider*>(self)->setTitle(haylen::core::ContractValues::fromC(value)); });
    }

    static void setCursorEntry(void* self, uint32_t value) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "setCursor", {}}, [&]() noexcept { static_cast<WindowProvider*>(self)->setCursor(static_cast<WindowClient::Cursor>(value)); });
    }

    static HaylenResult setMouseModeEntry(void* self, uint32_t mode, const HaylenPlatformWindowMouseModeOptions* options, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "setMouseMode", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_WINDOW_MOUSE_MODE_OPTIONS_TYPE, "haylen.platform.Window.MouseModeOptions"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_PLATFORM_WINDOW_MOUSE_MODE_OPTIONS_TYPE) {
                static_cast<WindowProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<WindowProvider*>(self)->getKnownChains(), WindowClient::kName, "setMouseMode");
            const auto optionsValue = WindowClient::MouseModeOptions::fromC(*options);
            handed.pass();
            static_cast<WindowProvider*>(self)->setMouseMode(static_cast<WindowClient::MouseMode>(mode), optionsValue, answer);
        });
        // clang-format on
    }

    static bool canBeTransparentEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "canBeTransparent", {}}, [&]() noexcept { return static_cast<WindowProvider*>(self)->canBeTransparent(); });
    }

    static bool isTakingFramesEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "isTakingFrames", {}}, [&]() noexcept { return static_cast<WindowProvider*>(self)->isTakingFrames(); });
    }

    static void requestCloseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "requestClose", {}}, [&]() noexcept { static_cast<WindowProvider*>(self)->requestClose(); });
    }

    static void closeEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "close", {}}, [&]() noexcept { static_cast<WindowProvider*>(self)->close(); });
    }

    static bool canQuitEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "canQuit", {}}, [&]() noexcept { return static_cast<WindowProvider*>(self)->canQuit(); });
    }

    static void endSplashScreenEntry(void* self, float fadeOutSeconds) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "endSplashScreen", {}}, [&]() noexcept { static_cast<WindowProvider*>(self)->endSplashScreen(fadeOutSeconds); });
    }

    static bool pumpHaltedEventsEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "pumpHaltedEvents", {}}, [&]() noexcept { return static_cast<WindowProvider*>(self)->pumpHaltedEvents(); });
    }

    static void setFocusableEntry(void* self, bool value) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "setFocusable", {}}, [&]() noexcept { static_cast<WindowProvider*>(self)->setFocusable(value); });
    }

    static void suspendScreenSaverEntry(void* self, HaylenCallback answer) noexcept {
        // clang-format off
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "suspendScreenSaver", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) noexcept -> void {
            handed.pass();
            static_cast<WindowProvider*>(self)->suspendScreenSaver(answer);
        });
        // clang-format on
    }

    static void resumeScreenSaverEntry(void* self, HaylenCallback answer) noexcept {
        // clang-format off
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "resumeScreenSaver", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) noexcept -> void {
            handed.pass();
            static_cast<WindowProvider*>(self)->resumeScreenSaver(answer);
        });
        // clang-format on
    }

    static void setFrameRateEntry(void* self, int32_t framesPerSecond) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "setFrameRate", {}}, [&]() noexcept { static_cast<WindowProvider*>(self)->setFrameRate(framesPerSecond); });
    }

    static void setVsyncEntry(void* self, bool value) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "setVsync", {}}, [&]() noexcept { static_cast<WindowProvider*>(self)->setVsync(value); });
    }

    static void setMaxPixelDensityEntry(void* self, float cap) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "setMaxPixelDensity", {}}, [&]() noexcept { static_cast<WindowProvider*>(self)->setMaxPixelDensity(cap); });
    }

    [[nodiscard]] static const HaylenPlatformWindowTable& getTable() noexcept {
        static constexpr HaylenPlatformWindowTable table{.openFor = &WindowProvider::openForEntry, .getApi = &WindowProvider::getApiEntry, .hasArea = &WindowProvider::hasAreaEntry, .getSurface = &WindowProvider::getSurfaceEntry, .isContextLost = &WindowProvider::isContextLostEntry, .renewContext = &WindowProvider::renewContextEntry, .closeSurface = &WindowProvider::closeSurfaceEntry, .getFramebufferSize = &WindowProvider::getFramebufferSizeEntry, .getPixelDensity = &WindowProvider::getPixelDensityEntry, .isFullscreen = &WindowProvider::isFullscreenEntry, .enterFullscreen = &WindowProvider::enterFullscreenEntry, .leaveFullscreen = &WindowProvider::leaveFullscreenEntry, .setTitle = &WindowProvider::setTitleEntry, .setCursor = &WindowProvider::setCursorEntry, .setMouseMode = &WindowProvider::setMouseModeEntry, .canBeTransparent = &WindowProvider::canBeTransparentEntry, .isTakingFrames = &WindowProvider::isTakingFramesEntry, .requestClose = &WindowProvider::requestCloseEntry, .close = &WindowProvider::closeEntry, .canQuit = &WindowProvider::canQuitEntry, .endSplashScreen = &WindowProvider::endSplashScreenEntry, .pumpHaltedEvents = &WindowProvider::pumpHaltedEventsEntry, .setFocusable = &WindowProvider::setFocusableEntry, .suspendScreenSaver = &WindowProvider::suspendScreenSaverEntry, .resumeScreenSaver = &WindowProvider::resumeScreenSaverEntry, .setFrameRate = &WindowProvider::setFrameRateEntry, .setVsync = &WindowProvider::setVsyncEntry, .setMaxPixelDensity = &WindowProvider::setMaxPixelDensityEntry};
        return table;
    }
};

} // namespace haylen::platform
