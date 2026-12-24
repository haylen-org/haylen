#include "core/kernel/JobsService.hpp"

#include <exception>
#include <format>
#include <utility>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ExceptionText.hpp"

namespace haylen::core {

// The pools stopped before the engine lets the service go, so no worker runs a job any more, and the callbacks of the jobs that never ended are released here, on the frame thread.
JobsService::~JobsService() {
    // clang-format off
    records.removeAll([](const std::shared_ptr<Record>& record) {
        record->work.release();
        record->completion.release();
    });
    // clang-format on
}

HaylenHandle JobsService::schedule(HaylenCallback work, const JobsClient::Options& options) {
    // The record holds both callbacks before anything can fail, so a refused job releases them too.
    auto record = std::make_shared<Record>();
    record->work = ContractCallback(work);
    record->completion = ContractCallback(options.completion);
    if (!record->work.isPresent()) {
        throw ContractError(HAYLEN_RESULT_INVALID, "A job needs its work.");
    }

    if (options.queue != 0 && !options.after.empty()) {
        throw ContractError(HAYLEN_RESULT_INVALID, "A job on a serial queue runs after the jobs of its queue, so it names no other jobs to run after.");
    }

    const JobSystem::Pool pool = toPool(options.pool);
    record->owner = lifetimes.toLifetime(options.owner);

    std::vector<TaskHandle> after;
    after.reserve(options.after.size());
    for (const HaylenHandle earlier : options.after) {
        if (!records.hasAnswered(earlier)) {
            throw ContractError(HAYLEN_RESULT_STALE, std::format("The job {} that a job runs after was never scheduled.", earlier));
        }

        // A job that ended is no longer kept, and a job that runs after it starts at once.
        if (const std::shared_ptr<Record>* found = records.find(earlier)) {
            after.push_back((*found)->task);
        }
    }

    SerialQueue* queue = nullptr;
    if (options.queue != 0) {
        std::unique_ptr<SerialQueue>* found = queues.find(options.queue);
        if (found == nullptr) {
            throw ContractError(HAYLEN_RESULT_STALE, std::format("The queue {} was destroyed or never created. Create one with \"createQueue\", or use 0 for a job without a queue.", options.queue));
        }

        queue = found->get();
    }

    // The work of the job reads its handle, so the job takes its place before it is scheduled and leaves it when scheduling fails.
    record->id = records.add(record);
    const auto task = [this, record] { run(record); };
    try {
        record->task = queue != nullptr ? queue->post(task) : jobs.schedule(task, {.after = after, .owner = {}, .pool = pool});
    } catch (...) {
        static_cast<void>(records.remove(record->id));
        throw;
    }

    return record->id;
}

void JobsService::fail(std::string_view message) {
    Record* running = getRunning();
    if (running == nullptr) {
        throw ContractError(HAYLEN_RESULT_INVALID, "No job runs on this thread. Fail a job from its work.");
    }

    running->failure = message.empty() ? "The job failed." : std::string(message);
}

void JobsService::cancel(HaylenHandle job) {
    const std::shared_ptr<Record>* found = records.find(job);
    if (found == nullptr) {
        throw ContractError(HAYLEN_RESULT_STALE, std::format("The job {} ended or was never scheduled.", job));
    }

    (*found)->cancelled = true;
}

HaylenHandle JobsService::createQueue(const JobsClient::QueueOptions& options) {
    return queues.add(std::make_unique<SerialQueue>(jobs, toPool(options.pool)));
}

// The jobs that a queue holds keep running after it goes, one at a time, since each one runs after the one before it.
void JobsService::destroyQueue(HaylenHandle queue) {
    if (!queues.remove(queue)) {
        throw ContractError(HAYLEN_RESULT_STALE, std::format("The queue {} was destroyed or never created. Create one with \"createQueue\", or use 0 for a job without a queue.", queue));
    }
}

JobsService::Record*& JobsService::getRunning() noexcept {
    thread_local Record* running = nullptr;
    return running;
}

JobSystem::Pool JobsService::toPool(JobsClient::Pool pool) {
    switch (pool) {
    case JobsClient::Pool::Task:
        return JobSystem::Pool::Task;
    case JobsClient::Pool::Io:
        return JobSystem::Pool::Io;
    }

    throw ContractError(HAYLEN_RESULT_INVALID, "A job runs on the task pool or on the I/O pool.");
}

// The work runs on a worker, and its end reaches the frame thread whatever happened, so the callbacks of every job are released there.
void JobsService::run(const std::shared_ptr<Record>& held) {
    Record& record = *held;
    JobsClient::Outcome outcome = JobsClient::Outcome::Cancelled;
    if (!record.cancelled && !record.owner.isEnded()) {
        Record*& running = getRunning();
        running = &record;
        try {
            const HaylenCoreJobsRun arguments = JobsClient::Run::toC({.job = record.id, .next = nullptr});
            record.work.invoke(arguments.header);
        } catch (const std::exception& failure) {
            record.failure = ExceptionText::describe(failure);
        } catch (...) {
            record.failure = "The work of the job failed.";
        }

        running = nullptr;
        outcome = record.failure.empty() ? JobsClient::Outcome::Completed : JobsClient::Outcome::Failed;
    }

    jobs.postToFrame([this, held, outcome] { finish(*held, outcome); });
}

void JobsService::finish(Record& record, JobsClient::Outcome outcome) {
    static_cast<void>(records.remove(record.id));
    record.work.release();

    ContractCallback completion = std::move(record.completion);
    if (completion.isPresent() && !record.owner.isEnded()) {
        const HaylenCoreJobsCompletion arguments = JobsClient::Completion::toC({.job = record.id, .outcome = outcome, .message = record.failure, .next = nullptr});
        completion.invoke(arguments.header);
    }
}

} // namespace haylen::core
