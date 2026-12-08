#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/JobsProvider.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/core/TaskHandle.hpp"

namespace haylen::core {

class LifetimesService;

// The provider of `haylen.core.Jobs` for one engine, which runs the work of plugins as tasks of the job system of the engine. Every job ends on the frame thread, where its completion hears how it ended and both of its callbacks are released, and the end of the engine releases the callbacks of the jobs that never ended.
class JobsService final : public JobsProvider {
  public:
    JobsService(JobSystem& engineJobs, const LifetimesService& owners) noexcept : jobs(engineJobs), lifetimes(owners) {}
    ~JobsService() override;

    JobsService(const JobsService&) = delete;
    JobsService& operator=(const JobsService&) = delete;

    [[nodiscard]] HaylenHandle schedule(HaylenCallback work, const JobsClient::Options& options) override;
    void fail(std::string_view message) override;
    void cancel(HaylenHandle job) override;
    [[nodiscard]] HaylenHandle createQueue(const JobsClient::QueueOptions& options) override;
    void destroyQueue(HaylenHandle queue) override;

  private:
    // A job from its scheduling to its end on the frame thread. The worker that runs it writes its failure, and the frame thread reads it once the end of the job arrives through the event loop.
    struct Record {
        HaylenHandle id = 0;
        ContractCallback work;
        ContractCallback completion;
        Lifetime owner;
        std::atomic<bool> cancelled = false;
        std::string failure;
        TaskHandle task;
    };

    // The job whose work runs on the calling thread, which `fail` fails.
    [[nodiscard]] static Record*& getRunning() noexcept;
    [[nodiscard]] static JobSystem::Pool toPool(JobsClient::Pool pool);
    void run(const std::shared_ptr<Record>& held);
    void finish(Record& record, JobsClient::Outcome outcome);

    JobSystem& jobs;
    const LifetimesService& lifetimes;
    std::unordered_map<HaylenHandle, std::shared_ptr<Record>> records;
    std::unordered_map<HaylenHandle, std::unique_ptr<SerialQueue>> queues;
    HaylenHandle nextJob = 1;
    HaylenHandle nextQueue = 1;
};

} // namespace haylen::core
