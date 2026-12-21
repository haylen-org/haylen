// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `82de77a23ee17046445eb27a3e0f836e2bee1a419a9f088b724ffd10541152f8`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/debug/MonitorClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.Monitor`, whose object fills the table of the contract with the functions of the class.
class MonitorProvider {
  public:
    virtual ~MonitorProvider() = default;

    MonitorProvider(const MonitorProvider&) = delete;
    MonitorProvider& operator=(const MonitorProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MonitorClient getClient() noexcept {
        return MonitorClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual double sample() = 0;

  protected:
    MonitorProvider() = default;

  private:
    static HaylenResult sampleEntry(void* self, double* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MonitorClient::kName, "sample", {}}, [&] { *result = static_cast<MonitorProvider*>(self)->sample(); });
    }

    [[nodiscard]] static const HaylenDebugMonitorTable& getTable() noexcept {
        static constexpr HaylenDebugMonitorTable table{.sample = &MonitorProvider::sampleEntry};
        return table;
    }
};

} // namespace haylen::debug
