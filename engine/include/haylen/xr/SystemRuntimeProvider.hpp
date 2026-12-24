// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `c635a4d045de41713b7b9836a0b7ae6dcbffb02493f9e51914fbb165e6530b08`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SystemRuntimeProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SystemRuntimeProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual RuntimeClient getRuntime() = 0;

  protected:
    SystemRuntimeProvider() = default;

  private:
    static HaylenResult getRuntimeEntry(void* self, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SystemRuntimeClient::kName, "getRuntime", {}}, [&] { *result = static_cast<SystemRuntimeProvider*>(self)->getRuntime().getObject(); });
    }

    [[nodiscard]] static const HaylenXrSystemRuntimeTable& getTable() noexcept {
        static constexpr HaylenXrSystemRuntimeTable table{.getRuntime = &SystemRuntimeProvider::getRuntimeEntry};
        return table;
    }
};

} // namespace haylen::xr
