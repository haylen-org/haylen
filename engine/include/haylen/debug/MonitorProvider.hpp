// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `17012b8a28e245ea3182f11dd270cb12dd6262d3dfc1f3a4241a57787cb0718e`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MonitorProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MonitorProvider*>(object.self) : nullptr;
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
