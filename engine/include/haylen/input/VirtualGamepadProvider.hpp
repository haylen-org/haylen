// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `1022a9a2661fef0840f64a7e3f21549acd760ec95fb9dd544d0b009d4b459199`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/VirtualGamepadClient.hpp"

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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void rumble(float low, float high, float seconds) = 0;

  protected:
    VirtualGamepadProvider() = default;

  private:
    static HaylenResult rumbleEntry(void* self, float low, float high, float seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VirtualGamepadClient::kName, "rumble", {}}, [&] { static_cast<VirtualGamepadProvider*>(self)->rumble(low, high, seconds); });
    }

    [[nodiscard]] static const HaylenInputVirtualGamepadTable& getTable() noexcept {
        static constexpr HaylenInputVirtualGamepadTable table{.rumble = &VirtualGamepadProvider::rumbleEntry};
        return table;
    }
};

} // namespace haylen::input
