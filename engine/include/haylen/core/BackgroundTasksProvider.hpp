// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `66f366274f5b72e54ac1d27ff81635f4a44c2a7d79dcbf673af00991309a79b3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/BackgroundTaskClient.hpp"
#include "haylen/core/BackgroundTasksClient.hpp"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.BackgroundTasks`, whose object fills the table of the contract with the functions of the class.
class BackgroundTasksProvider {
  public:
    virtual ~BackgroundTasksProvider() = default;

    BackgroundTasksProvider(const BackgroundTasksProvider&) = delete;
    BackgroundTasksProvider& operator=(const BackgroundTasksProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BackgroundTasksClient getClient() noexcept {
        return BackgroundTasksClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BackgroundTasksProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BackgroundTasksProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(BackgroundTaskClient task, const BackgroundTasksClient::Description& description, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle task) = 0;

  protected:
    BackgroundTasksProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject task, const HaylenCoreBackgroundTasksDescription* description, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Any, BackgroundTasksClient::kName, "add", {{description == nullptr ? nullptr : &description->header, HAYLEN_CORE_BACKGROUND_TASKS_DESCRIPTION_TYPE, "haylen.core.BackgroundTasks.Description"}}}, [&] {
            core::ContractChain::requireKnown(description->header.next, static_cast<BackgroundTasksProvider*>(self)->getKnownChains(), BackgroundTasksClient::kName, "add");
            core::ContractArguments::requireWhole<BackgroundTaskClient>(task, BackgroundTasksClient::kName, "add", "task");
            core::ContractArguments::requireOwner(owner, BackgroundTasksClient::kName, "add", "owner");
            *result = static_cast<BackgroundTasksProvider*>(self)->add(BackgroundTaskClient(task), BackgroundTasksClient::Description::fromC(*description), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle task, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { static_cast<BackgroundTasksProvider*>(self)->remove(task); });
    }

    [[nodiscard]] static const HaylenCoreBackgroundTasksTable& getTable() noexcept {
        static constexpr HaylenCoreBackgroundTasksTable table{.add = &BackgroundTasksProvider::addEntry, .remove = &BackgroundTasksProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::core
