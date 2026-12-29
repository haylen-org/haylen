// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `ab7a4fbc73b564557f58a5406d2a830f19b968df3e4d0d7fe90de73ef0741d05`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/AppClient.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.App`, whose object fills the table of the contract with the functions of the class.
class AppProvider {
  public:
    virtual ~AppProvider() = default;

    AppProvider(const AppProvider&) = delete;
    AppProvider& operator=(const AppProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AppClient getClient() noexcept {
        return AppClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AppProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AppProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] AppClient getInner() const noexcept {
        return AppClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void quit(std::uint32_t status) = 0;
    [[nodiscard]] virtual bool canQuit() noexcept = 0;
    virtual void restart() noexcept = 0;
    virtual void setPaused(bool paused) = 0;
    [[nodiscard]] virtual bool isPaused() noexcept = 0;
    virtual void setTimeScale(double scale) = 0;
    [[nodiscard]] virtual double getTimeScale() noexcept = 0;
    virtual void launch(const AppClient::Launch& launch) = 0;
    [[nodiscard]] virtual bool isLaunched() noexcept = 0;
    [[nodiscard]] virtual bool hasNativeAccess() noexcept = 0;
    virtual void listArguments(HaylenSink arguments) = 0;

  protected:
    AppProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult quitEntry(void* self, uint32_t status, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, AppClient::kName, "quit", {}}, [&] { static_cast<AppProvider*>(self)->quit(status); });
    }

    static bool canQuitEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, AppClient::kName, "canQuit", {}}, [&]() noexcept { return static_cast<AppProvider*>(self)->canQuit(); });
    }

    static void restartEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, AppClient::kName, "restart", {}}, [&]() noexcept { static_cast<AppProvider*>(self)->restart(); });
    }

    static HaylenResult setPausedEntry(void* self, bool paused, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, AppClient::kName, "setPaused", {}}, [&] { static_cast<AppProvider*>(self)->setPaused(paused); });
    }

    static bool isPausedEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, AppClient::kName, "isPaused", {}}, [&]() noexcept { return static_cast<AppProvider*>(self)->isPaused(); });
    }

    static HaylenResult setTimeScaleEntry(void* self, double scale, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, AppClient::kName, "setTimeScale", {}}, [&] { static_cast<AppProvider*>(self)->setTimeScale(scale); });
    }

    static double getTimeScaleEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, AppClient::kName, "getTimeScale", {}}, [&]() noexcept { return static_cast<AppProvider*>(self)->getTimeScale(); });
    }

    static HaylenResult launchEntry(void* self, const HaylenCoreAppLaunch* launch, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, AppClient::kName, "launch", {{launch == nullptr ? nullptr : &launch->header, HAYLEN_CORE_APP_LAUNCH_TYPE, "haylen.core.App.Launch"}}}, [&] {
            core::ContractChain::requireKnown(launch->header.next, static_cast<AppProvider*>(self)->getKnownChains(), AppClient::kName, "launch");
            static_cast<AppProvider*>(self)->launch(AppClient::Launch::fromC(*launch));
        });
        // clang-format on
    }

    static bool isLaunchedEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, AppClient::kName, "isLaunched", {}}, [&]() noexcept { return static_cast<AppProvider*>(self)->isLaunched(); });
    }

    static bool hasNativeAccessEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, AppClient::kName, "hasNativeAccess", {}}, [&]() noexcept { return static_cast<AppProvider*>(self)->hasNativeAccess(); });
    }

    static HaylenResult listArgumentsEntry(void* self, HaylenSink arguments, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, AppClient::kName, "listArguments", {}}, [&] { static_cast<AppProvider*>(self)->listArguments(arguments); });
    }

    [[nodiscard]] static const HaylenCoreAppTable& getTable() noexcept {
        static constexpr HaylenCoreAppTable table{.quit = &AppProvider::quitEntry, .canQuit = &AppProvider::canQuitEntry, .restart = &AppProvider::restartEntry, .setPaused = &AppProvider::setPausedEntry, .isPaused = &AppProvider::isPausedEntry, .setTimeScale = &AppProvider::setTimeScaleEntry, .getTimeScale = &AppProvider::getTimeScaleEntry, .launch = &AppProvider::launchEntry, .isLaunched = &AppProvider::isLaunchedEntry, .hasNativeAccess = &AppProvider::hasNativeAccessEntry, .listArguments = &AppProvider::listArgumentsEntry};
        return table;
    }
};

} // namespace haylen::core
