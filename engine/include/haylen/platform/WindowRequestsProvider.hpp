// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `fdb7e3ccc916a7b01be1e4bb2cdbc6c0dc4e7336d14bf1ef1221886789546e47`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/WindowRequestsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.WindowRequests`, whose object fills the table of the contract with the functions of the class.
class WindowRequestsProvider {
  public:
    virtual ~WindowRequestsProvider() = default;

    WindowRequestsProvider(const WindowRequestsProvider&) = delete;
    WindowRequestsProvider& operator=(const WindowRequestsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WindowRequestsClient getClient() noexcept {
        return WindowRequestsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WindowRequestsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WindowRequestsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] WindowRequestsClient getInner() const noexcept {
        return WindowRequestsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual HaylenHandle addFullscreen(const WindowRequestsClient::FullscreenRequest& request, HaylenCallback answer) = 0;
    virtual HaylenHandle addMouseMode(const WindowRequestsClient::MouseModeRequest& request, HaylenCallback answer) = 0;
    virtual HaylenHandle addCursor(const WindowRequestsClient::CursorRequest& request) = 0;
    virtual HaylenHandle addOrientationLock(const WindowRequestsClient::OrientationLockRequest& request, HaylenCallback answer) = 0;
    virtual HaylenHandle addStatusBar(const WindowRequestsClient::StatusBarRequest& request) = 0;
    virtual HaylenHandle addNavigationBar(const WindowRequestsClient::NavigationBarRequest& request) = 0;
    virtual HaylenHandle addKeepScreenOn(const WindowRequestsClient::KeepScreenOnRequest& request, HaylenCallback answer) = 0;
    virtual HaylenHandle addFrameRate(const WindowRequestsClient::FrameRateRequest& request) = 0;
    virtual void remove(HaylenHandle request) = 0;

  protected:
    WindowRequestsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addFullscreenEntry(void* self, const HaylenPlatformWindowRequestsFullscreenRequest* request, HaylenCallback answer, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowRequestsClient::kName, "addFullscreen", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_WINDOW_REQUESTS_FULLSCREEN_REQUEST_TYPE, "haylen.platform.WindowRequests.FullscreenRequest"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_PLATFORM_WINDOW_REQUESTS_FULLSCREEN_REQUEST_TYPE) {
                static_cast<WindowRequestsProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<WindowRequestsProvider*>(self)->getKnownChains(), WindowRequestsClient::kName, "addFullscreen");
            haylen::core::ContractArguments::requireOwner(request->owner, WindowRequestsClient::kName, "addFullscreen", "request.owner");
            const auto requestValue = WindowRequestsClient::FullscreenRequest::fromC(*request);
            handed.pass();
            *result = static_cast<WindowRequestsProvider*>(self)->addFullscreen(requestValue, answer);
        });
        // clang-format on
    }

    static HaylenResult addMouseModeEntry(void* self, const HaylenPlatformWindowRequestsMouseModeRequest* request, HaylenCallback answer, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowRequestsClient::kName, "addMouseMode", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_WINDOW_REQUESTS_MOUSE_MODE_REQUEST_TYPE, "haylen.platform.WindowRequests.MouseModeRequest"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_PLATFORM_WINDOW_REQUESTS_MOUSE_MODE_REQUEST_TYPE) {
                static_cast<WindowRequestsProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<WindowRequestsProvider*>(self)->getKnownChains(), WindowRequestsClient::kName, "addMouseMode");
            haylen::core::ContractArguments::requireOwner(request->owner, WindowRequestsClient::kName, "addMouseMode", "request.owner");
            const auto requestValue = WindowRequestsClient::MouseModeRequest::fromC(*request);
            handed.pass();
            *result = static_cast<WindowRequestsProvider*>(self)->addMouseMode(requestValue, answer);
        });
        // clang-format on
    }

    static HaylenResult addCursorEntry(void* self, const HaylenPlatformWindowRequestsCursorRequest* request, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowRequestsClient::kName, "addCursor", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_WINDOW_REQUESTS_CURSOR_REQUEST_TYPE, "haylen.platform.WindowRequests.CursorRequest"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<WindowRequestsProvider*>(self)->getKnownChains(), WindowRequestsClient::kName, "addCursor");
            haylen::core::ContractArguments::requireOwner(request->owner, WindowRequestsClient::kName, "addCursor", "request.owner");
            *result = static_cast<WindowRequestsProvider*>(self)->addCursor(WindowRequestsClient::CursorRequest::fromC(*request));
        });
        // clang-format on
    }

    static HaylenResult addOrientationLockEntry(void* self, const HaylenPlatformWindowRequestsOrientationLockRequest* request, HaylenCallback answer, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowRequestsClient::kName, "addOrientationLock", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_WINDOW_REQUESTS_ORIENTATION_LOCK_REQUEST_TYPE, "haylen.platform.WindowRequests.OrientationLockRequest"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_PLATFORM_WINDOW_REQUESTS_ORIENTATION_LOCK_REQUEST_TYPE) {
                static_cast<WindowRequestsProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<WindowRequestsProvider*>(self)->getKnownChains(), WindowRequestsClient::kName, "addOrientationLock");
            haylen::core::ContractArguments::requireOwner(request->owner, WindowRequestsClient::kName, "addOrientationLock", "request.owner");
            const auto requestValue = WindowRequestsClient::OrientationLockRequest::fromC(*request);
            handed.pass();
            *result = static_cast<WindowRequestsProvider*>(self)->addOrientationLock(requestValue, answer);
        });
        // clang-format on
    }

    static HaylenResult addStatusBarEntry(void* self, const HaylenPlatformWindowRequestsStatusBarRequest* request, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowRequestsClient::kName, "addStatusBar", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_WINDOW_REQUESTS_STATUS_BAR_REQUEST_TYPE, "haylen.platform.WindowRequests.StatusBarRequest"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<WindowRequestsProvider*>(self)->getKnownChains(), WindowRequestsClient::kName, "addStatusBar");
            haylen::core::ContractArguments::requireOwner(request->owner, WindowRequestsClient::kName, "addStatusBar", "request.owner");
            *result = static_cast<WindowRequestsProvider*>(self)->addStatusBar(WindowRequestsClient::StatusBarRequest::fromC(*request));
        });
        // clang-format on
    }

    static HaylenResult addNavigationBarEntry(void* self, const HaylenPlatformWindowRequestsNavigationBarRequest* request, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowRequestsClient::kName, "addNavigationBar", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_WINDOW_REQUESTS_NAVIGATION_BAR_REQUEST_TYPE, "haylen.platform.WindowRequests.NavigationBarRequest"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<WindowRequestsProvider*>(self)->getKnownChains(), WindowRequestsClient::kName, "addNavigationBar");
            haylen::core::ContractArguments::requireOwner(request->owner, WindowRequestsClient::kName, "addNavigationBar", "request.owner");
            *result = static_cast<WindowRequestsProvider*>(self)->addNavigationBar(WindowRequestsClient::NavigationBarRequest::fromC(*request));
        });
        // clang-format on
    }

    static HaylenResult addKeepScreenOnEntry(void* self, const HaylenPlatformWindowRequestsKeepScreenOnRequest* request, HaylenCallback answer, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowRequestsClient::kName, "addKeepScreenOn", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_WINDOW_REQUESTS_KEEP_SCREEN_ON_REQUEST_TYPE, "haylen.platform.WindowRequests.KeepScreenOnRequest"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_PLATFORM_WINDOW_REQUESTS_KEEP_SCREEN_ON_REQUEST_TYPE) {
                static_cast<WindowRequestsProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<WindowRequestsProvider*>(self)->getKnownChains(), WindowRequestsClient::kName, "addKeepScreenOn");
            haylen::core::ContractArguments::requireOwner(request->owner, WindowRequestsClient::kName, "addKeepScreenOn", "request.owner");
            const auto requestValue = WindowRequestsClient::KeepScreenOnRequest::fromC(*request);
            handed.pass();
            *result = static_cast<WindowRequestsProvider*>(self)->addKeepScreenOn(requestValue, answer);
        });
        // clang-format on
    }

    static HaylenResult addFrameRateEntry(void* self, const HaylenPlatformWindowRequestsFrameRateRequest* request, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowRequestsClient::kName, "addFrameRate", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_WINDOW_REQUESTS_FRAME_RATE_REQUEST_TYPE, "haylen.platform.WindowRequests.FrameRateRequest"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<WindowRequestsProvider*>(self)->getKnownChains(), WindowRequestsClient::kName, "addFrameRate");
            haylen::core::ContractArguments::requireOwner(request->owner, WindowRequestsClient::kName, "addFrameRate", "request.owner");
            *result = static_cast<WindowRequestsProvider*>(self)->addFrameRate(WindowRequestsClient::FrameRateRequest::fromC(*request));
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle request, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowRequestsClient::kName, "remove", {}}, [&] { static_cast<WindowRequestsProvider*>(self)->remove(request); });
    }

    [[nodiscard]] static const HaylenPlatformWindowRequestsTable& getTable() noexcept {
        static constexpr HaylenPlatformWindowRequestsTable table{.addFullscreen = &WindowRequestsProvider::addFullscreenEntry, .addMouseMode = &WindowRequestsProvider::addMouseModeEntry, .addCursor = &WindowRequestsProvider::addCursorEntry, .addOrientationLock = &WindowRequestsProvider::addOrientationLockEntry, .addStatusBar = &WindowRequestsProvider::addStatusBarEntry, .addNavigationBar = &WindowRequestsProvider::addNavigationBarEntry, .addKeepScreenOn = &WindowRequestsProvider::addKeepScreenOnEntry, .addFrameRate = &WindowRequestsProvider::addFrameRateEntry, .remove = &WindowRequestsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::platform
