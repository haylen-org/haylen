// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `6fd8187db3b9d8008941c3390fb51bd218615014f57161950ded4276306cca47`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/DeviceClient.hpp"
#include "haylen/input/DevicesClient.hpp"
#include "haylen/platform/Rumble.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.Devices`, whose object fills the table of the contract with the functions of the class.
class DevicesProvider {
  public:
    virtual ~DevicesProvider() = default;

    DevicesProvider(const DevicesProvider&) = delete;
    DevicesProvider& operator=(const DevicesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DevicesClient getClient() noexcept {
        return DevicesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DevicesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DevicesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] DevicesClient getInner() const noexcept {
        return DevicesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(DeviceClient device, const DevicesClient::Description& description, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle device) = 0;
    virtual void write(HaylenHandle device, std::span<const HaylenInputDevicesValue> values) = 0;
    virtual void rumble(HaylenHandle device, const haylen::platform::Rumble& rumble) = 0;

  protected:
    DevicesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject device, const HaylenInputDevicesDescription* description, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DevicesClient::kName, "add", {{description == nullptr ? nullptr : &description->header, HAYLEN_INPUT_DEVICES_DESCRIPTION_TYPE, "haylen.input.Devices.Description"}}}, [&] {
            haylen::core::ContractChain::requireKnown(description->header.next, static_cast<DevicesProvider*>(self)->getKnownChains(), DevicesClient::kName, "add");
            haylen::core::ContractArguments::requireWhole<DeviceClient>(device, DevicesClient::kName, "add", "device");
            haylen::core::ContractArguments::requireOwner(owner, DevicesClient::kName, "add", "owner");
            *result = static_cast<DevicesProvider*>(self)->add(DeviceClient(device), DevicesClient::Description::fromC(*description), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle device, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DevicesClient::kName, "remove", {}}, [&] { static_cast<DevicesProvider*>(self)->remove(device); });
    }

    static HaylenResult writeEntry(void* self, HaylenHandle device, const HaylenInputDevicesValue* values, size_t valuesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<DevicesProvider*>(self)->write(device, valuesCount == 0 ? std::span<const HaylenInputDevicesValue>() : std::span<const HaylenInputDevicesValue>(values, valuesCount)); });
    }

    static HaylenResult rumbleEntry(void* self, HaylenHandle device, const HaylenPlatformRumble* rumble, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DevicesClient::kName, "rumble", {{rumble == nullptr ? nullptr : &rumble->header, HAYLEN_PLATFORM_RUMBLE_TYPE, "haylen.platform.Rumble"}}}, [&] {
            haylen::core::ContractChain::requireKnown(rumble->header.next, static_cast<DevicesProvider*>(self)->getKnownChains(), DevicesClient::kName, "rumble");
            static_cast<DevicesProvider*>(self)->rumble(device, haylen::platform::Rumble::fromC(*rumble));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenInputDevicesTable& getTable() noexcept {
        static constexpr HaylenInputDevicesTable table{.add = &DevicesProvider::addEntry, .remove = &DevicesProvider::removeEntry, .write = &DevicesProvider::writeEntry, .rumble = &DevicesProvider::rumbleEntry};
        return table;
    }
};

} // namespace haylen::input
