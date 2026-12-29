// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `9c5014f1dceb9754c347656898d67d97d90442b745d5db698987bde9297c6b3c`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/SystemStateClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.SystemState`, whose object fills the table of the contract with the functions of the class.
class SystemStateProvider {
  public:
    virtual ~SystemStateProvider() = default;

    SystemStateProvider(const SystemStateProvider&) = delete;
    SystemStateProvider& operator=(const SystemStateProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SystemStateClient getClient() noexcept {
        return SystemStateClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SystemStateProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SystemStateProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SystemStateClient getInner() const noexcept {
        return SystemStateClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setTheme(SystemStateClient::Theme theme) noexcept = 0;
    virtual void setBattery(const SystemStateClient::Battery& battery) = 0;
    virtual void setPowerSaving(SystemStateClient::PowerSaving mode) noexcept = 0;
    virtual void setThermalState(SystemStateClient::ThermalState state) noexcept = 0;
    virtual void setTimeZone(std::string_view zone) = 0;
    virtual void setLanguages(const SystemStateClient::Languages& languages) = 0;
    virtual void setAccessibilitySettings(const SystemStateClient::AccessibilitySettings& settings) = 0;
    virtual void raiseMemoryWarning(SystemStateClient::MemoryLevel level) noexcept = 0;
    virtual void receiveLink(std::string_view url) = 0;
    virtual void moveFileDrag(haylen::math::Vec2 position) = 0;
    virtual void leaveFileDrag() = 0;
    virtual void receiveFileDrop(const SystemStateClient::FileDrop& drop) = 0;
    virtual void performAccessibility(const SystemStateClient::AccessibilityAction& action) = 0;
    [[nodiscard]] virtual std::uint64_t getRevision() noexcept = 0;
    [[nodiscard]] virtual SystemStateClient::Theme getTheme() noexcept = 0;
    [[nodiscard]] virtual SystemStateClient::Battery getBattery() noexcept = 0;
    [[nodiscard]] virtual SystemStateClient::PowerSaving getPowerSaving() noexcept = 0;
    [[nodiscard]] virtual SystemStateClient::ThermalState getThermalState() noexcept = 0;
    [[nodiscard]] virtual std::string_view getTimeZone() = 0;
    [[nodiscard]] virtual SystemStateClient::Languages getLanguages() = 0;
    [[nodiscard]] virtual SystemStateClient::AccessibilitySettings getAccessibilitySettings() = 0;

  protected:
    SystemStateProvider() = default;

  private:
    HaylenObject inner{};

    static void setThemeEntry(void* self, uint32_t theme) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<SystemStateProvider*>(self)->setTheme(static_cast<SystemStateClient::Theme>(theme)); });
    }

    static HaylenResult setBatteryEntry(void* self, const HaylenPlatformSystemStateBattery* battery, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, SystemStateClient::kName, "setBattery", {{battery == nullptr ? nullptr : &battery->header, HAYLEN_PLATFORM_SYSTEM_STATE_BATTERY_TYPE, "haylen.platform.SystemState.Battery"}}}, [&] {
            haylen::core::ContractChain::requireKnown(battery->header.next, static_cast<SystemStateProvider*>(self)->getKnownChains(), SystemStateClient::kName, "setBattery");
            static_cast<SystemStateProvider*>(self)->setBattery(SystemStateClient::Battery::fromC(*battery));
        });
        // clang-format on
    }

    static void setPowerSavingEntry(void* self, uint32_t mode) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<SystemStateProvider*>(self)->setPowerSaving(static_cast<SystemStateClient::PowerSaving>(mode)); });
    }

    static void setThermalStateEntry(void* self, uint32_t state) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<SystemStateProvider*>(self)->setThermalState(static_cast<SystemStateClient::ThermalState>(state)); });
    }

    static HaylenResult setTimeZoneEntry(void* self, HaylenString zone, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<SystemStateProvider*>(self)->setTimeZone(haylen::core::ContractValues::fromC(zone)); });
    }

    static HaylenResult setLanguagesEntry(void* self, const HaylenPlatformSystemStateLanguages* languages, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, SystemStateClient::kName, "setLanguages", {{languages == nullptr ? nullptr : &languages->header, HAYLEN_PLATFORM_SYSTEM_STATE_LANGUAGES_TYPE, "haylen.platform.SystemState.Languages"}}}, [&] {
            haylen::core::ContractChain::requireKnown(languages->header.next, static_cast<SystemStateProvider*>(self)->getKnownChains(), SystemStateClient::kName, "setLanguages");
            static_cast<SystemStateProvider*>(self)->setLanguages(SystemStateClient::Languages::fromC(*languages));
        });
        // clang-format on
    }

    static HaylenResult setAccessibilitySettingsEntry(void* self, const HaylenPlatformSystemStateAccessibilitySettings* settings, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, SystemStateClient::kName, "setAccessibilitySettings", {{settings == nullptr ? nullptr : &settings->header, HAYLEN_PLATFORM_SYSTEM_STATE_ACCESSIBILITY_SETTINGS_TYPE, "haylen.platform.SystemState.AccessibilitySettings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(settings->header.next, static_cast<SystemStateProvider*>(self)->getKnownChains(), SystemStateClient::kName, "setAccessibilitySettings");
            static_cast<SystemStateProvider*>(self)->setAccessibilitySettings(SystemStateClient::AccessibilitySettings::fromC(*settings));
        });
        // clang-format on
    }

    static void raiseMemoryWarningEntry(void* self, uint32_t level) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<SystemStateProvider*>(self)->raiseMemoryWarning(static_cast<SystemStateClient::MemoryLevel>(level)); });
    }

    static HaylenResult receiveLinkEntry(void* self, HaylenString url, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<SystemStateProvider*>(self)->receiveLink(haylen::core::ContractValues::fromC(url)); });
    }

    static HaylenResult moveFileDragEntry(void* self, HaylenVec2 position, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<SystemStateProvider*>(self)->moveFileDrag(haylen::core::ContractValues::fromC(position)); });
    }

    static HaylenResult leaveFileDragEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<SystemStateProvider*>(self)->leaveFileDrag(); });
    }

    static HaylenResult receiveFileDropEntry(void* self, const HaylenPlatformSystemStateFileDrop* drop, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, SystemStateClient::kName, "receiveFileDrop", {{drop == nullptr ? nullptr : &drop->header, HAYLEN_PLATFORM_SYSTEM_STATE_FILE_DROP_TYPE, "haylen.platform.SystemState.FileDrop"}}}, [&] {
            haylen::core::ContractChain::requireKnown(drop->header.next, static_cast<SystemStateProvider*>(self)->getKnownChains(), SystemStateClient::kName, "receiveFileDrop");
            static_cast<SystemStateProvider*>(self)->receiveFileDrop(SystemStateClient::FileDrop::fromC(*drop));
        });
        // clang-format on
    }

    static HaylenResult performAccessibilityEntry(void* self, const HaylenPlatformSystemStateAccessibilityAction* action, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, SystemStateClient::kName, "performAccessibility", {{action == nullptr ? nullptr : &action->header, HAYLEN_PLATFORM_SYSTEM_STATE_ACCESSIBILITY_ACTION_TYPE, "haylen.platform.SystemState.AccessibilityAction"}}}, [&] {
            haylen::core::ContractChain::requireKnown(action->header.next, static_cast<SystemStateProvider*>(self)->getKnownChains(), SystemStateClient::kName, "performAccessibility");
            static_cast<SystemStateProvider*>(self)->performAccessibility(SystemStateClient::AccessibilityAction::fromC(*action));
        });
        // clang-format on
    }

    static uint64_t getRevisionEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SystemStateClient::kName, "getRevision", {}}, [&]() noexcept { return static_cast<SystemStateProvider*>(self)->getRevision(); });
    }

    static uint32_t getThemeEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SystemStateClient::kName, "getTheme", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<SystemStateProvider*>(self)->getTheme()); });
    }

    static void getBatteryEntry(void* self, HaylenPlatformSystemStateBattery* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SystemStateClient::kName, "getBattery", {}}, [&]() noexcept { *result = SystemStateClient::Battery::toC(static_cast<SystemStateProvider*>(self)->getBattery()); });
    }

    static uint32_t getPowerSavingEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SystemStateClient::kName, "getPowerSaving", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<SystemStateProvider*>(self)->getPowerSaving()); });
    }

    static uint32_t getThermalStateEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SystemStateClient::kName, "getThermalState", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<SystemStateProvider*>(self)->getThermalState()); });
    }

    static HaylenResult getTimeZoneEntry(void* self, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SystemStateClient::kName, "getTimeZone", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<SystemStateProvider*>(self)->getTimeZone()); });
    }

    static HaylenResult getLanguagesEntry(void* self, HaylenPlatformSystemStateLanguages* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SystemStateClient::kName, "getLanguages", {}}, [&] { *result = SystemStateClient::Languages::toC(static_cast<SystemStateProvider*>(self)->getLanguages()); });
    }

    static HaylenResult getAccessibilitySettingsEntry(void* self, HaylenPlatformSystemStateAccessibilitySettings* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SystemStateClient::kName, "getAccessibilitySettings", {}}, [&] { *result = SystemStateClient::AccessibilitySettings::toC(static_cast<SystemStateProvider*>(self)->getAccessibilitySettings()); });
    }

    [[nodiscard]] static const HaylenPlatformSystemStateTable& getTable() noexcept {
        static constexpr HaylenPlatformSystemStateTable table{.setTheme = &SystemStateProvider::setThemeEntry, .setBattery = &SystemStateProvider::setBatteryEntry, .setPowerSaving = &SystemStateProvider::setPowerSavingEntry, .setThermalState = &SystemStateProvider::setThermalStateEntry, .setTimeZone = &SystemStateProvider::setTimeZoneEntry, .setLanguages = &SystemStateProvider::setLanguagesEntry, .setAccessibilitySettings = &SystemStateProvider::setAccessibilitySettingsEntry, .raiseMemoryWarning = &SystemStateProvider::raiseMemoryWarningEntry, .receiveLink = &SystemStateProvider::receiveLinkEntry, .moveFileDrag = &SystemStateProvider::moveFileDragEntry, .leaveFileDrag = &SystemStateProvider::leaveFileDragEntry, .receiveFileDrop = &SystemStateProvider::receiveFileDropEntry, .performAccessibility = &SystemStateProvider::performAccessibilityEntry, .getRevision = &SystemStateProvider::getRevisionEntry, .getTheme = &SystemStateProvider::getThemeEntry, .getBattery = &SystemStateProvider::getBatteryEntry, .getPowerSaving = &SystemStateProvider::getPowerSavingEntry, .getThermalState = &SystemStateProvider::getThermalStateEntry, .getTimeZone = &SystemStateProvider::getTimeZoneEntry, .getLanguages = &SystemStateProvider::getLanguagesEntry, .getAccessibilitySettings = &SystemStateProvider::getAccessibilitySettingsEntry};
        return table;
    }
};

} // namespace haylen::platform
