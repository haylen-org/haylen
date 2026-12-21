// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `b2b5fae56d6dd7a15fce8591c6d639b1bcced2f802356574369a0348b33941ca`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SystemRuntimeClient.hpp"

namespace haylen::xr {

// The base of an implementation of `haylen.xr.SystemRuntime`, whose object fills the table of the contract with the functions of the class.
class SystemRuntimeProvider {
  public:
    virtual ~SystemRuntimeProvider() = default;

    SystemRuntimeProvider(const SystemRuntimeProvider&) = delete;
    SystemRuntimeProvider& operator=(const SystemRuntimeProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SystemRuntimeClient getClient() noexcept {
        return SystemRuntimeClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual RuntimeClient getRuntime() noexcept = 0;

  protected:
    SystemRuntimeProvider() = default;

  private:
    static HaylenObject getRuntimeEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SystemRuntimeClient::kName, "getRuntime", {}}, [&]() noexcept { return static_cast<SystemRuntimeProvider*>(self)->getRuntime().getObject(); });
    }

    [[nodiscard]] static const HaylenXrSystemRuntimeTable& getTable() noexcept {
        static constexpr HaylenXrSystemRuntimeTable table{.getRuntime = &SystemRuntimeProvider::getRuntimeEntry};
        return table;
    }
};

} // namespace haylen::xr
