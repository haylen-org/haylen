#include "haylen/core/JobSystem.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <optional>
#include <thread>

#include "core/ReadyQueue.hpp"
#include "core/ScheduledTask.hpp"
#include "core/TaskStore.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/ExecutorClient.hpp"
#include "haylen/core/JobsClient.hpp"
#include "haylen/debug/ObjectAccount.hpp"
#include "haylen/debug/TraceRecorder.hpp"
#include "haylen/port/Contract.hpp"
#include "varn/runtime/Scheduler.h"

namespace haylen::core {

// The chunks of one `parallelFor`, which lives on the stack of its caller. A thread touches the body only after it claimed a chunk, and the caller waits for every helper task before it returns, so no helper touches the range after the call.
struct JobSystem::ParallelRange {
    FunctionRef<void(std::size_t, std::size_t)> body;
    std::size_t begin = 0;
    std::size_t end = 0;
    std::size_t chunkSize = 0;
    std::size_t chunkCount = 0;
    std::atomic<std::size_t> nextChunk = 0;
    std::atomic<bool> failed = false;
    std::exception_ptr error;

    // Claims and runs chunks until none is left, and keeps the first failure, which the caller throws again.
    void runChunks() {
        for (std::size_t chunk = nextChunk.fetch_add(1); chunk < chunkCount; chunk = nextChunk.fetch_add(1)) {
            const std::size_t chunkBegin = begin + chunk * chunkSize;
            try {
                body(chunkBegin, std::min(end, chunkBegin + chunkSize));
            } catch (...) {
                if (!failed.exchange(true, std::memory_order_acq_rel)) {
                    error = std::current_exception();
                }
            }
        }
    }
};

// The task pool starts all its workers with the job system and keeps them for its life, so a frame never starts a thread, not even one that finds every worker busy or comes after a quiet time, while the I/O pool, whose work belongs to loading, starts its workers as its jobs need them and retires the ones that stay idle. A platform without threads keeps no worker. With an executor, the jobs run on its threads, and the pools of the scheduler keep only the work of the scheduler itself, such as the lookups of host names, with workers that start as that work needs them.
JobSystem::JobSystem(ErrorHandler errorHandler, Workers workers, ExecutorClient threads) : onError(std::move(errorHandler)), executor(threads), workerCount(countWorkers(workers, threads)), store(std::make_shared<TaskStore>()), taskQueue(std::make_unique<ReadyQueue>(*this, Pool::Task)), ioQueue(std::make_unique<ReadyQueue>(*this, Pool::Io)), account(debug::ObjectAccount::getCurrent()), scheduler(makeScheduler(workers, workerCount, threads)) {
    // The loop closes a socket through its poller only once it was entered, so a socket that opens and closes before the first poll would leave a watch on a closed descriptor, which ends the process on Linux and Android.
    scheduler->mainLoop().enter();
    if (workers == Workers::Processors && !executor.isPresent()) {
        scheduler->taskPool().startThreads();
    }
}

std::size_t JobSystem::countWorkers(Workers workers, const ExecutorClient& threads) {
    if (threads.isPresent()) {
        return std::max(1U, threads.getWorkerCount(JobsClient::Pool::Task));
    }

    return workers == Workers::Processors ? std::max(1U, std::thread::hardware_concurrency()) : 1U;
}

std::unique_ptr<varn::runtime::Scheduler> JobSystem::makeScheduler(Workers workers, std::size_t taskWorkers, const ExecutorClient& threads) {
    if (threads.isPresent()) {
        return std::make_unique<varn::runtime::Scheduler>();
    }

    if (workers == Workers::One) {
        return std::make_unique<varn::runtime::Scheduler>(varn::runtime::Scheduler::Options{.taskThreads = 1, .ioThreads = 1});
    }

    return std::make_unique<varn::runtime::Scheduler>(varn::runtime::Scheduler::Options{.taskThreads = taskWorkers, .taskKeepAlive = std::nullopt});
}

JobSystem::~JobSystem() {
    stop();
}

JobSystem::Poll JobSystem::poll(std::chrono::nanoseconds budget) {
    const varn::runtime::EventLoop::PollResult result = scheduler->poll(budget);
    return {.ran = result.ran, .pending = result.pending, .idleMilliseconds = result.idleMilliseconds};
}

std::string JobSystem::describe(const std::exception_ptr& error) {
    try {
        std::rethrow_exception(error);
    } catch (const std::exception& exception) {
        return ExceptionText::describe(exception);
    } catch (...) {
        return std::string(kUnknownFailure);
    }
}

TaskHandle JobSystem::scheduleTask(InplaceFunction<void()> work, const Options& options) {
    ScheduledTask& task = store->take();
    task.prepare(*this, std::move(work), options.owner, options.pool, store);
    TaskHandle handle(&task);

    if (isStopped()) {
        task.refuse();
        return handle;
    }

    task.addDependencies(options.after);
    task.submit();
    return handle;
}

void JobSystem::post(ScheduledTask& task) {
    if (!getReadyQueue(task.getPool()).push(task)) {
        store->refuse(task);
    }
}

ReadyQueue& JobSystem::getReadyQueue(Pool pool) noexcept {
    return pool == Pool::Io ? *ioQueue : *taskQueue;
}

void JobSystem::reportFailure(const std::exception_ptr& error) {
    postToFrame([this, message = describe(error)] { onError(message); });
}

// The trace spans of the task record into the recorder of the job system, and the thread gets its own back after, since a wait may run a task on the frame thread. The span of the task begins before its work, which may hand its result to the frame thread before it returns, so a trace that stops once the app has the result still holds the task.
bool JobSystem::execute(InplaceFunction<void()>& work, Pool pool) {
    std::shared_ptr<debug::TraceRecorder> recorder;
    {
        const std::scoped_lock lock(tracing);
        recorder = tracer;
    }

    const std::size_t span = recorder ? recorder->begin(pool == Pool::Io ? "ioJob" : "job") : debug::TraceRecorder::kNoSpan;
    debug::TraceRecorder* const previous = debug::TraceRecorder::getThreadRecorder();
    debug::TraceRecorder::setThreadRecorder(recorder.get());
    const debug::ObjectAccount::Scope counted(account);

    bool succeeded = true;
    try {
        work();
    } catch (...) {
        succeeded = false;
        reportFailure(std::current_exception());
    }

    debug::TraceRecorder::setThreadRecorder(previous);

    if (recorder) {
        recorder->end(span);
    }

    return succeeded;
}

void JobSystem::setTraceRecorder(std::shared_ptr<debug::TraceRecorder> value) {
    const std::scoped_lock lock(tracing);
    tracer = std::move(value);
}

// The ready queues close and the ready tasks go before the pools stop, so a runner finds nothing more, and the stop waits for the turns of the executor and the pools, which wait for the tasks that their threads run. The tasks that those finish make ready reach the store, which cancels them after.
void JobSystem::stop() noexcept {
    stopped.store(true, std::memory_order_release);
    taskQueue->close();
    ioQueue->close();
    store->cancelReady();
    taskQueue->waitForTurns();
    ioQueue->waitForTurns();
    scheduler->stop();
    store->cancelReady();
}

void JobSystem::postToFrame(std::function<void()> work, Lifetime owner) {
    if (isStopped()) {
        return;
    }

    // clang-format off
    scheduler->mainLoop().post([this, work = owner.guard(std::move(work))] {
        try {
            work();
        } catch (...) {
            onError(describe(std::current_exception()));
        }
    });
    // clang-format on
}

void JobSystem::parallelFor(std::size_t begin, std::size_t end, std::size_t grainSize, FunctionRef<void(std::size_t, std::size_t)> body) {
    if (end <= begin) {
        return;
    }

    // A platform without threads besides the one of the frames, such as a page, runs the whole range on the calling thread.
    if (!port::Contract::hasThreads()) {
        body(begin, end);
        return;
    }

    const std::size_t count = end - begin;
    const std::size_t grain = std::max<std::size_t>(1, grainSize);
    const std::size_t chunkLimit = std::min(workerCount * kChunksPerWorker, (count + grain - 1) / grain);
    const std::size_t chunkSize = (count + chunkLimit - 1) / chunkLimit;
    const std::size_t chunkCount = (count + chunkSize - 1) / chunkSize;
    if (chunkCount <= 1) {
        body(begin, end);
        return;
    }

    ParallelRange range{.body = body, .begin = begin, .end = end, .chunkSize = chunkSize, .chunkCount = chunkCount, .nextChunk = 0, .failed = false, .error = nullptr};

    // Helpers take chunks while the caller takes them too, and a helper that only starts once the caller took the last chunk does nothing.
    const std::size_t helperCount = std::min({workerCount, chunkCount, kMaxHelpers + 1}) - 1;
    std::array<TaskHandle, kMaxHelpers> helpers;
    for (std::size_t helper = 0; helper < helperCount; ++helper) {
        helpers[helper] = schedule([&range] { range.runChunks(); });
    }

    range.runChunks();

    // A helper that no worker started runs here and finds no chunk, and one that runs still reads the body, so the caller waits for every helper even when a chunk failed.
    for (std::size_t helper = 0; helper < helperCount; ++helper) {
        helpers[helper].wait();
    }

    if (range.error) {
        std::rethrow_exception(range.error);
    }
}

} // namespace haylen::core
