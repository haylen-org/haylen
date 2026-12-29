// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `fc15f176681bf41c28aaaf32a95a069e70efb169858fc8fbfbc12cce446068d3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ExecutorClient.hpp"
#include "haylen/core/JobsClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Executor`, whose object fills the table of the contract with the functions of the class.
class ExecutorProvider {
  public:
    virtual ~ExecutorProvider() = default;

    ExecutorProvider(const ExecutorProvider&) = delete;
    ExecutorProvider& operator=(const ExecutorProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ExecutorClient getClient() noexcept {
        return ExecutorClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ExecutorProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ExecutorProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ExecutorClient getInner() const noexcept {
        return ExecutorClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t getWorkerCount(JobsClient::Pool pool) noexcept = 0;
    virtual void post(JobsClient::Pool pool, HaylenCallback turn) = 0;

  protected:
    ExecutorProvider() = default;

  private:
    HaylenObject inner{};

    static uint32_t getWorkerCountEntry(void* self, uint32_t pool) noexcept {
        return core::ContractGuard::call([&]() noexcept { return static_cast<ExecutorProvider*>(self)->getWorkerCount(static_cast<JobsClient::Pool>(pool)); });
    }

    static HaylenResult postEntry(void* self, uint32_t pool, HaylenCallback turn, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { static_cast<ExecutorProvider*>(self)->post(static_cast<JobsClient::Pool>(pool), turn); });
    }

    [[nodiscard]] static const HaylenCoreExecutorTable& getTable() noexcept {
        static constexpr HaylenCoreExecutorTable table{.getWorkerCount = &ExecutorProvider::getWorkerCountEntry, .post = &ExecutorProvider::postEntry};
        return table;
    }
};

} // namespace haylen::core
