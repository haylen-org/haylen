// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `7e8abfbc33694553de4c54682ab30633ee1f493f3a6c69b5a627e1a2083810dd`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/CrashReportsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.CrashReports`, whose object fills the table of the contract with the functions of the class.
class CrashReportsProvider {
  public:
    virtual ~CrashReportsProvider() = default;

    CrashReportsProvider(const CrashReportsProvider&) = delete;
    CrashReportsProvider& operator=(const CrashReportsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CrashReportsClient getClient() noexcept {
        return CrashReportsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CrashReportsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CrashReportsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] CrashReportsClient getInner() const noexcept {
        return CrashReportsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setReport(std::string_view path) = 0;
    [[nodiscard]] virtual std::uint64_t getContextRoom() noexcept = 0;
    virtual void setContext(std::string_view json) noexcept = 0;

  protected:
    CrashReportsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult setReportEntry(void* self, HaylenString path, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CrashReportsClient::kName, "setReport", {}}, [&] { static_cast<CrashReportsProvider*>(self)->setReport(haylen::core::ContractValues::fromC(path)); });
    }

    static uint64_t getContextRoomEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, CrashReportsClient::kName, "getContextRoom", {}}, [&]() noexcept { return static_cast<CrashReportsProvider*>(self)->getContextRoom(); });
    }

    static void setContextEntry(void* self, HaylenString json) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, CrashReportsClient::kName, "setContext", {}}, [&]() noexcept { static_cast<CrashReportsProvider*>(self)->setContext(haylen::core::ContractValues::fromC(json)); });
    }

    [[nodiscard]] static const HaylenPlatformCrashReportsTable& getTable() noexcept {
        static constexpr HaylenPlatformCrashReportsTable table{.setReport = &CrashReportsProvider::setReportEntry, .getContextRoom = &CrashReportsProvider::getContextRoomEntry, .setContext = &CrashReportsProvider::setContextEntry};
        return table;
    }
};

} // namespace haylen::platform
