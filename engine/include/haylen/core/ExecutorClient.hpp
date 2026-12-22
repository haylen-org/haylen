// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `c06c9316762aa3f46a70f594ae1865830d6d97dacab22740ebfffb3cdb34ea10`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/JobsClient.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Executor`, which calls the table of its provider. The threads that run the jobs of every engine of the process, which a plugin of the process provides where a platform or an app keeps pools of threads of its own, such as a console that gives each kind of work cores of its own. The job system of each engine keeps its queues, the order of its jobs and their cancellation, and hands the executor one turn of a pool at a time, in which a thread of the pool runs the next job that waits there.
class ExecutorClient final {
  public:
    // What a turn of a pool receives on the thread of the executor that runs it.
    struct Turn {
        JobsClient::Pool pool{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreExecutorTurn toC(const Turn& value) noexcept {
            HaylenCoreExecutorTurn result{};
            result.header.type = HAYLEN_CORE_EXECUTOR_TURN_TYPE;
            result.header.next = value.next;
            result.pool = static_cast<std::uint32_t>(value.pool);
            return result;
        }
        [[nodiscard]] static Turn fromC(const HaylenCoreExecutorTurn& value) noexcept {
            Turn result;
            result.pool = static_cast<JobsClient::Pool>(value.pool);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.Executor";
    static constexpr std::string_view kAbsent = "The job system of each engine runs its jobs on threads of its own: a task worker for each processor, which start with the engine, and I/O workers, which start as their jobs need them.";

    ExecutorClient() = default;
    explicit ExecutorClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreExecutorTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::uint32_t getWorkerCount(JobsClient::Pool pool) const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->getWorkerCount(self, static_cast<std::uint32_t>(pool));
    }

    void post(JobsClient::Pool pool, HaylenCallback turn) const {
        if (table == nullptr) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->post(self, static_cast<std::uint32_t>(pool), turn, failure.getError());
        failure.check(code, kName, "post");
    }

  private:
    const HaylenCoreExecutorTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
