// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `db23df1fc64175d27da8595658104aab635597bee440b5d4cfdb2282783e776a`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/JobsClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Jobs`, whose object fills the table of the contract with the functions of the class.
class JobsProvider {
  public:
    virtual ~JobsProvider() = default;

    JobsProvider(const JobsProvider&) = delete;
    JobsProvider& operator=(const JobsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] JobsClient getClient() noexcept {
        return JobsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static JobsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<JobsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] JobsClient getInner() const noexcept {
        return JobsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual HaylenHandle schedule(HaylenCallback work, const JobsClient::Options& options) = 0;
    virtual void fail(std::string_view message) = 0;
    virtual void cancel(HaylenHandle job) = 0;
    [[nodiscard]] virtual HaylenHandle createQueue(const JobsClient::QueueOptions& options) = 0;
    virtual void destroyQueue(HaylenHandle queue) = 0;

  protected:
    JobsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult scheduleEntry(void* self, HaylenCallback work, const HaylenCoreJobsOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, JobsClient::kName, "schedule", {{options == nullptr ? nullptr : &options->header, HAYLEN_CORE_JOBS_OPTIONS_TYPE, "haylen.core.Jobs.Options"}}}, [&]() noexcept {
            core::ContractArguments::release(work);
            if (options != nullptr && options->header.type == HAYLEN_CORE_JOBS_OPTIONS_TYPE) {
                core::ContractArguments::release(options->completion);
                static_cast<JobsProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            core::ContractChain::requireKnown(options->header.next, static_cast<JobsProvider*>(self)->getKnownChains(), JobsClient::kName, "schedule");
            const auto optionsValue = JobsClient::Options::fromC(*options);
            handed.pass();
            *result = static_cast<JobsProvider*>(self)->schedule(work, optionsValue);
        });
        // clang-format on
    }

    static HaylenResult failEntry(void* self, HaylenString message, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { static_cast<JobsProvider*>(self)->fail(core::ContractValues::fromC(message)); });
    }

    static HaylenResult cancelEntry(void* self, HaylenHandle job, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, JobsClient::kName, "cancel", {}}, [&] { static_cast<JobsProvider*>(self)->cancel(job); });
    }

    static HaylenResult createQueueEntry(void* self, const HaylenCoreJobsQueueOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, JobsClient::kName, "createQueue", {{options == nullptr ? nullptr : &options->header, HAYLEN_CORE_JOBS_QUEUE_OPTIONS_TYPE, "haylen.core.Jobs.QueueOptions"}}}, [&] {
            core::ContractChain::requireKnown(options->header.next, static_cast<JobsProvider*>(self)->getKnownChains(), JobsClient::kName, "createQueue");
            *result = static_cast<JobsProvider*>(self)->createQueue(JobsClient::QueueOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult destroyQueueEntry(void* self, HaylenHandle queue, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, JobsClient::kName, "destroyQueue", {}}, [&] { static_cast<JobsProvider*>(self)->destroyQueue(queue); });
    }

    [[nodiscard]] static const HaylenCoreJobsTable& getTable() noexcept {
        static constexpr HaylenCoreJobsTable table{.schedule = &JobsProvider::scheduleEntry, .fail = &JobsProvider::failEntry, .cancel = &JobsProvider::cancelEntry, .createQueue = &JobsProvider::createQueueEntry, .destroyQueue = &JobsProvider::destroyQueueEntry};
        return table;
    }
};

} // namespace haylen::core
