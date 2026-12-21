// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `1a2cd958c1e73de806789a4cce236c661c1e32390e23ab2056dbfebd6a4bb65d`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/MonitorClient.hpp"
#include "haylen/debug/MonitorsClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.Monitors`, whose object fills the table of the contract with the functions of the class.
class MonitorsProvider {
  public:
    virtual ~MonitorsProvider() = default;

    MonitorsProvider(const MonitorsProvider&) = delete;
    MonitorsProvider& operator=(const MonitorsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MonitorsClient getClient() noexcept {
        return MonitorsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view name, MonitorClient monitor, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle monitor) = 0;

  protected:
    MonitorsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject monitor, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, MonitorsClient::kName, "add", {}}, [&] { *result = static_cast<MonitorsProvider*>(self)->add(core::ContractValues::fromC(name), MonitorClient(monitor), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle monitor, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, MonitorsClient::kName, "remove", {}}, [&] { static_cast<MonitorsProvider*>(self)->remove(monitor); });
    }

    [[nodiscard]] static const HaylenDebugMonitorsTable& getTable() noexcept {
        static constexpr HaylenDebugMonitorsTable table{.add = &MonitorsProvider::addEntry, .remove = &MonitorsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::debug
