// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `ddf347734ec49e6f25f19f43df080d80483558cbaffa7a86384e1e79abf7ffb6`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/DeviceClient.hpp"
#include "haylen/platform/Rumble.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.Device`, whose object fills the table of the contract with the functions of the class.
class DeviceProvider {
  public:
    virtual ~DeviceProvider() = default;

    DeviceProvider(const DeviceProvider&) = delete;
    DeviceProvider& operator=(const DeviceProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DeviceClient getClient() noexcept {
        return DeviceClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DeviceProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DeviceProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void rumble(const haylen::platform::Rumble& rumble) = 0;

  protected:
    DeviceProvider() = default;

  private:
    static HaylenResult rumbleEntry(void* self, const HaylenPlatformRumble* rumble, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceClient::kName, "rumble", {{rumble == nullptr ? nullptr : &rumble->header, HAYLEN_PLATFORM_RUMBLE_TYPE, "haylen.platform.Rumble"}}}, [&] {
            haylen::core::ContractChain::requireKnown(rumble->header.next, static_cast<DeviceProvider*>(self)->getKnownChains(), DeviceClient::kName, "rumble");
            static_cast<DeviceProvider*>(self)->rumble(haylen::platform::Rumble::fromC(*rumble));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenInputDeviceTable& getTable() noexcept {
        static constexpr HaylenInputDeviceTable table{.rumble = &DeviceProvider::rumbleEntry};
        return table;
    }
};

} // namespace haylen::input
