// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `58a0d6f56a4c4478a1609dd61c1598859138907bbf8583d7d543fa374079337f`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/ProcessModeSourceClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.ProcessModeSource`, whose object fills the table of the contract with the functions of the class.
class ProcessModeSourceProvider {
  public:
    virtual ~ProcessModeSourceProvider() = default;

    ProcessModeSourceProvider(const ProcessModeSourceProvider&) = delete;
    ProcessModeSourceProvider& operator=(const ProcessModeSourceProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ProcessModeSourceClient getClient() noexcept {
        return ProcessModeSourceClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ProcessModeSourceProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ProcessModeSourceProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual ProcessMode getProcessMode() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    ProcessModeSourceProvider() = default;

  private:
    static uint32_t getProcessModeEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, ProcessModeSourceClient::kName, "getProcessMode", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<ProcessModeSourceProvider*>(self)->getProcessMode()); });
    }

    static void releaseEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, ProcessModeSourceClient::kName, "release", {}}, [&]() noexcept { static_cast<ProcessModeSourceProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenCoreProcessModeSourceTable& getTable() noexcept {
        static constexpr HaylenCoreProcessModeSourceTable table{.getProcessMode = &ProcessModeSourceProvider::getProcessModeEntry, .release = &ProcessModeSourceProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::core
