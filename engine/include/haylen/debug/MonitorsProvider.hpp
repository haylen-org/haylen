// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `860966baa679b34a96118b18222d37643c9f59fd2cc1be457205db01b24ededb`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MonitorsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MonitorsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, MonitorClient monitor, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle monitor) = 0;

  protected:
    MonitorsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject monitor, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MonitorsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<MonitorClient>(monitor, MonitorsClient::kName, "add", "monitor");
            haylen::core::ContractArguments::requireOwner(owner, MonitorsClient::kName, "add", "owner");
            *result = static_cast<MonitorsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), MonitorClient(monitor), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle monitor, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MonitorsClient::kName, "remove", {}}, [&] { static_cast<MonitorsProvider*>(self)->remove(monitor); });
    }

    [[nodiscard]] static const HaylenDebugMonitorsTable& getTable() noexcept {
        static constexpr HaylenDebugMonitorsTable table{.add = &MonitorsProvider::addEntry, .remove = &MonitorsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::debug
