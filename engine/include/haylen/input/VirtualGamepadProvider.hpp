// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `6c795003071ad62a817bf616aee94bb6edb2b78f5d45ad1f3e6264a3977147da`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/VirtualGamepadClient.hpp"
#include "haylen/platform/Rumble.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.VirtualGamepad`, whose object fills the table of the contract with the functions of the class.
class VirtualGamepadProvider {
  public:
    virtual ~VirtualGamepadProvider() = default;

    VirtualGamepadProvider(const VirtualGamepadProvider&) = delete;
    VirtualGamepadProvider& operator=(const VirtualGamepadProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] VirtualGamepadClient getClient() noexcept {
        return VirtualGamepadClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static VirtualGamepadProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<VirtualGamepadProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void rumble(const haylen::platform::Rumble& rumble) = 0;

  protected:
    VirtualGamepadProvider() = default;

  private:
    static HaylenResult rumbleEntry(void* self, const HaylenPlatformRumble* rumble, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VirtualGamepadClient::kName, "rumble", {{rumble == nullptr ? nullptr : &rumble->header, HAYLEN_PLATFORM_RUMBLE_TYPE, "haylen.platform.Rumble"}}}, [&] {
            haylen::core::ContractChain::requireKnown(rumble->header.next, static_cast<VirtualGamepadProvider*>(self)->getKnownChains(), VirtualGamepadClient::kName, "rumble");
            static_cast<VirtualGamepadProvider*>(self)->rumble(haylen::platform::Rumble::fromC(*rumble));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenInputVirtualGamepadTable& getTable() noexcept {
        static constexpr HaylenInputVirtualGamepadTable table{.rumble = &VirtualGamepadProvider::rumbleEntry};
        return table;
    }
};

} // namespace haylen::input
