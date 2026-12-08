// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `291f365d7de3eeb4eae1785009ddb2ec05e57e2a039e9f12ffeea2c118bb7894`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Jobs`, which calls the table of its provider. The job system of the engine, which runs the work of plugins on the task pool and the I/O pool, one job after another on serial queues and after the jobs it names, so a plugin never makes threads of its own for engine work. A job is an asynchronous operation: its completion reaches the frame thread once, and its handle cancels it.
class JobsClient final {
  public:
    // The pool of a job.
    enum class Pool : std::uint32_t {
        Task,
        Io,
    };

    // How a job ended.
    enum class Outcome : std::uint32_t {
        Completed,
        Failed,
        Cancelled,
    };

    // What the work of a job receives on the thread of its pool.
    struct Run {
        HaylenHandle job{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreJobsRun toC(const Run& value) noexcept {
            HaylenCoreJobsRun result{};
            result.header.type = HAYLEN_CORE_JOBS_RUN_TYPE;
            result.header.next = value.next;
            result.job = value.job;
            return result;
        }
        [[nodiscard]] static Run fromC(const HaylenCoreJobsRun& value) noexcept {
            Run result;
            result.job = value.job;
            result.next = value.header.next;
            return result;
        }
    };

    // How a job ended, which its completion receives on the frame thread.
    struct Completion {
        HaylenHandle job{};
        JobsClient::Outcome outcome{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreJobsCompletion toC(const Completion& value) noexcept {
            HaylenCoreJobsCompletion result{};
            result.header.type = HAYLEN_CORE_JOBS_COMPLETION_TYPE;
            result.header.next = value.next;
            result.job = value.job;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.message = core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Completion fromC(const HaylenCoreJobsCompletion& value) noexcept {
            Completion result;
            result.job = value.job;
            result.outcome = static_cast<JobsClient::Outcome>(value.outcome);
            result.message = core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // How a job runs.
    struct Options {
        JobsClient::Pool pool{};
        HaylenHandle queue{};
        std::span<const HaylenHandle> after{};
        HaylenOwner owner{};
        HaylenCallback completion{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreJobsOptions toC(const Options& value) noexcept {
            HaylenCoreJobsOptions result{};
            result.header.type = HAYLEN_CORE_JOBS_OPTIONS_TYPE;
            result.header.next = value.next;
            result.pool = static_cast<std::uint32_t>(value.pool);
            result.queue = value.queue;
            result.after = value.after.data();
            result.afterCount = value.after.size();
            result.owner = value.owner;
            result.completion = value.completion;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenCoreJobsOptions& value) noexcept {
            Options result;
            result.pool = static_cast<JobsClient::Pool>(value.pool);
            result.queue = value.queue;
            result.after = value.afterCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(value.after, value.afterCount);
            result.owner = value.owner;
            result.completion = value.completion;
            result.next = value.header.next;
            return result;
        }
    };

    // How a serial queue runs its jobs.
    struct QueueOptions {
        JobsClient::Pool pool{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreJobsQueueOptions toC(const QueueOptions& value) noexcept {
            HaylenCoreJobsQueueOptions result{};
            result.header.type = HAYLEN_CORE_JOBS_QUEUE_OPTIONS_TYPE;
            result.header.next = value.next;
            result.pool = static_cast<std::uint32_t>(value.pool);
            return result;
        }
        [[nodiscard]] static QueueOptions fromC(const HaylenCoreJobsQueueOptions& value) noexcept {
            QueueOptions result;
            result.pool = static_cast<JobsClient::Pool>(value.pool);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.Jobs";

    JobsClient() = default;
    explicit JobsClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreJobsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle schedule(HaylenCallback work, const JobsClient::Options& options) const {
        const HaylenCoreJobsOptions optionsValue = JobsClient::Options::toC(options);
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->schedule(self, work, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "schedule");
        return result;
    }

    void fail(std::string_view message) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->fail(self, core::ContractValues::toC(message), failure.getError());
        failure.check(code, kName, "fail");
    }

    void cancel(HaylenHandle job) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancel(self, job, failure.getError());
        failure.check(code, kName, "cancel");
    }

    [[nodiscard]] HaylenHandle createQueue(const JobsClient::QueueOptions& options) const {
        const HaylenCoreJobsQueueOptions optionsValue = JobsClient::QueueOptions::toC(options);
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->createQueue(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createQueue");
        return result;
    }

    void destroyQueue(HaylenHandle queue) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->destroyQueue(self, queue, failure.getError());
        failure.check(code, kName, "destroyQueue");
    }

  private:
    const HaylenCoreJobsTable* table = nullptr;
    void* self = nullptr;
};

template <> struct EnumNames<haylen::core::JobsClient::Pool> {
    using Value = haylen::core::JobsClient::Pool;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"task", Value::Task}, {"io", Value::Io}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::core::JobsClient::Outcome> {
    using Value = haylen::core::JobsClient::Outcome;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"completed", Value::Completed}, {"failed", Value::Failed}, {"cancelled", Value::Cancelled}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
