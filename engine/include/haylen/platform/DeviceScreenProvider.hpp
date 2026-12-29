// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `d5db725d9f8a8d36e4fa84d808b2287b5bda678cdf6c11c9bfd1784bc7643445`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/DeviceScreenClient.hpp"
#include "haylen/platform/EdgeInsets.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.DeviceScreen`, whose object fills the table of the contract with the functions of the class.
class DeviceScreenProvider {
  public:
    virtual ~DeviceScreenProvider() = default;

    DeviceScreenProvider(const DeviceScreenProvider&) = delete;
    DeviceScreenProvider& operator=(const DeviceScreenProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DeviceScreenClient getClient() noexcept {
        return DeviceScreenClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DeviceScreenProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DeviceScreenProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] DeviceScreenClient getInner() const noexcept {
        return DeviceScreenClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual EdgeInsets getSafeAreaInsets() noexcept = 0;
    [[nodiscard]] virtual DeviceScreenClient::Orientation getOrientation() noexcept = 0;
    virtual void lockOrientation(DeviceScreenClient::Orientation orientation, HaylenCallback answer) = 0;
    virtual void setStatusBar(DeviceScreenClient::StatusBar value) noexcept = 0;
    [[nodiscard]] virtual float getStatusBarHeight() noexcept = 0;
    virtual void setNavigationBarVisible(bool value) noexcept = 0;
    virtual void setSystemGestures(DeviceScreenClient::SystemGestures value) noexcept = 0;
    [[nodiscard]] virtual DeviceScreenClient::Fold getFold() noexcept = 0;
    [[nodiscard]] virtual DeviceScreenClient::Cutouts getCutouts() noexcept = 0;
    [[nodiscard]] virtual bool isRound() noexcept = 0;
    [[nodiscard]] virtual DeviceScreenClient::Ambient getAmbient() noexcept = 0;

  protected:
    DeviceScreenProvider() = default;

  private:
    HaylenObject inner{};

    static void getSafeAreaInsetsEntry(void* self, HaylenPlatformEdgeInsets* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceScreenClient::kName, "getSafeAreaInsets", {}}, [&]() noexcept { *result = EdgeInsets::toC(static_cast<DeviceScreenProvider*>(self)->getSafeAreaInsets()); });
    }

    static uint32_t getOrientationEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceScreenClient::kName, "getOrientation", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<DeviceScreenProvider*>(self)->getOrientation()); });
    }

    static HaylenResult lockOrientationEntry(void* self, uint32_t orientation, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceScreenClient::kName, "lockOrientation", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<DeviceScreenProvider*>(self)->lockOrientation(static_cast<DeviceScreenClient::Orientation>(orientation), answer);
        });
        // clang-format on
    }

    static void setStatusBarEntry(void* self, uint32_t value) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceScreenClient::kName, "setStatusBar", {}}, [&]() noexcept { static_cast<DeviceScreenProvider*>(self)->setStatusBar(static_cast<DeviceScreenClient::StatusBar>(value)); });
    }

    static float getStatusBarHeightEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceScreenClient::kName, "getStatusBarHeight", {}}, [&]() noexcept { return static_cast<DeviceScreenProvider*>(self)->getStatusBarHeight(); });
    }

    static void setNavigationBarVisibleEntry(void* self, bool value) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceScreenClient::kName, "setNavigationBarVisible", {}}, [&]() noexcept { static_cast<DeviceScreenProvider*>(self)->setNavigationBarVisible(value); });
    }

    static void setSystemGesturesEntry(void* self, uint32_t value) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceScreenClient::kName, "setSystemGestures", {}}, [&]() noexcept { static_cast<DeviceScreenProvider*>(self)->setSystemGestures(static_cast<DeviceScreenClient::SystemGestures>(value)); });
    }

    static void getFoldEntry(void* self, HaylenPlatformDeviceScreenFold* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceScreenClient::kName, "getFold", {}}, [&]() noexcept { *result = DeviceScreenClient::Fold::toC(static_cast<DeviceScreenProvider*>(self)->getFold()); });
    }

    static void getCutoutsEntry(void* self, HaylenPlatformDeviceScreenCutouts* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceScreenClient::kName, "getCutouts", {}}, [&]() noexcept { *result = DeviceScreenClient::Cutouts::toC(static_cast<DeviceScreenProvider*>(self)->getCutouts()); });
    }

    static bool isRoundEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceScreenClient::kName, "isRound", {}}, [&]() noexcept { return static_cast<DeviceScreenProvider*>(self)->isRound(); });
    }

    static void getAmbientEntry(void* self, HaylenPlatformDeviceScreenAmbient* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceScreenClient::kName, "getAmbient", {}}, [&]() noexcept { *result = DeviceScreenClient::Ambient::toC(static_cast<DeviceScreenProvider*>(self)->getAmbient()); });
    }

    [[nodiscard]] static const HaylenPlatformDeviceScreenTable& getTable() noexcept {
        static constexpr HaylenPlatformDeviceScreenTable table{.getSafeAreaInsets = &DeviceScreenProvider::getSafeAreaInsetsEntry, .getOrientation = &DeviceScreenProvider::getOrientationEntry, .lockOrientation = &DeviceScreenProvider::lockOrientationEntry, .setStatusBar = &DeviceScreenProvider::setStatusBarEntry, .getStatusBarHeight = &DeviceScreenProvider::getStatusBarHeightEntry, .setNavigationBarVisible = &DeviceScreenProvider::setNavigationBarVisibleEntry, .setSystemGestures = &DeviceScreenProvider::setSystemGesturesEntry, .getFold = &DeviceScreenProvider::getFoldEntry, .getCutouts = &DeviceScreenProvider::getCutoutsEntry, .isRound = &DeviceScreenProvider::isRoundEntry, .getAmbient = &DeviceScreenProvider::getAmbientEntry};
        return table;
    }
};

} // namespace haylen::platform
