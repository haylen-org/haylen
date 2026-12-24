#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/ExecutorClient.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/InplaceFunction.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TaskHandle.hpp"

namespace varn::runtime {
class Scheduler;
}

namespace haylen::debug {
class ObjectAccount;
class TraceRecorder;
} // namespace haylen::debug

namespace haylen::core {

class ReadyQueue;
class ScheduledTask;
class TaskStore;

// Owns the scheduler of Varn, with its worker pools and its event loop, runs tasks on the pools and hands results back to the frame thread through the event loop. A task runs after the tasks it names, and a task whose owner ended before it started never runs. Exceptions that escape a task reach the error handler on the frame thread.
class JobSystem final {
  public:
    template <typename T> struct Result {
        std::optional<T> value{};
        std::string error;

        [[nodiscard]] bool isOk() const noexcept {
            return value.has_value();
        }
    };

    // What a poll of the event loop did: whether any job, timer or socket callback ran, whether work remains, and the milliseconds the loop can wait before it has work of its own, which is -1 when only work from outside can bring any.
    struct Poll {
        bool ran = false;
        bool pending = false;
        long long idleMilliseconds = -1;
    };

    // The pool of a task: the task pool for work of the processor, and the I/O pool for work that blocks, such as reading files.
    enum class Pool : std::uint8_t {
        Task,
        Io,
    };

    struct Options {
        // The tasks that must finish, in any way, before this one starts. A task reads their states when it needs their outcome.
        std::span<const TaskHandle> after{};

        // Cancels the task when the lifetime of the owner ended before it started, and drops the frame-thread completion of `run` that would reach the owner after that.
        Lifetime owner{};

        Pool pool = Pool::Task;
    };

    // The workers of the pools. An engine keeps a task worker for each processor from the start. A job system that serves little more than its event loop, such as the one of the connection of a development session, keeps one worker in each pool, which starts with the first job of its pool, such as the lookup of a host name that a connect runs on the I/O pool.
    enum class Workers : std::uint8_t {
        Processors,
        One,
    };

    using ErrorHandler = std::function<void(const std::string&)>;

    // A job system with an executor, which a plugin of the process provides as `haylen.core.Executor`, runs its jobs on the threads of the executor instead of workers of its own, and splits parallel work by the threads of its task pool.
    explicit JobSystem(ErrorHandler errorHandler, Workers workers = Workers::Processors, ExecutorClient threads = {});
    ~JobSystem();

    JobSystem(const JobSystem&) = delete;
    JobSystem& operator=(const JobSystem&) = delete;

    // Runs what the event loop holds on the calling thread, the frame thread, such as the results of jobs, timers and the callbacks of sockets and HTTP, in passes that repeat while they make progress and the budget lasts.
    Poll poll(std::chrono::nanoseconds budget);

    // Tells whether the calling thread is the one that made the job system, which polls its event loop as the frame thread, so work that would stall the frames refuses to run there.
    [[nodiscard]] bool isFrameThread() const noexcept {
        return std::this_thread::get_id() == frameThread;
    }

    // The scheduler that runs the pools and the event loop, which the HTTP client of the content and the runtimes of scripts run on.
    [[nodiscard]] varn::runtime::Scheduler& getScheduler() noexcept {
        return *scheduler;
    }

    // Runs the work on a pool from any thread. Work whose captures fit the room of an `InplaceFunction` schedules without allocating once the job system warmed up, and larger work takes one allocation of its own. A job system that stopped answers a cancelled task.
    template <typename Work> TaskHandle schedule(Work&& work) {
        return schedule(std::forward<Work>(work), Options{});
    }
    template <typename Work> TaskHandle schedule(Work&& work, const Options& options) {
        using Callable = std::decay_t<Work>;
        if constexpr (InplaceFunction<void()>::kFits<Callable>) {
            return scheduleTask(InplaceFunction<void()>(std::forward<Work>(work)), options);
        } else {
            return scheduleTask(InplaceFunction<void()>([boxed = std::make_unique<Callable>(std::forward<Work>(work))] { (*boxed)(); }), options);
        }
    }

    // Runs work on a pool and calls `completion` on the frame thread with the value or the error message, unless the owner of the options ended by then.
    template <typename Work, typename Completion> TaskHandle run(Work&& work, Completion&& completion) {
        return run(std::forward<Work>(work), std::forward<Completion>(completion), Options{});
    }
    template <typename Work, typename Completion> TaskHandle run(Work&& work, Completion&& completion, const Options& options) {
        using Value = std::invoke_result_t<Work>;

        // clang-format off
        return schedule([this, work = std::forward<Work>(work), completion = std::forward<Completion>(completion), owner = options.owner]() mutable {
            auto result = std::make_shared<Result<Value>>();
            try {
                result->value.emplace(work());
            } catch (const std::exception& exception) {
                result->error = ExceptionText::describe(exception);
            } catch (...) {
                result->error = kUnknownFailure;
            }

            postToFrame([completion = std::move(completion), result]() mutable { completion(std::move(*result)); }, owner);
        }, options);
        // clang-format on
    }

    // Runs work on the frame thread in the next poll of the event loop, from any thread, unless the owner ended by then.
    void postToFrame(std::function<void()> work, Lifetime owner = {});

    // Splits `[begin, end)` into chunks of at least `grainSize` items and runs them in parallel, including on the calling thread, which may be the frame thread or a task. Workers and the caller take chunks one at a time, so the caller runs every chunk no worker started and never waits behind other work queued on the task pool. Calling it allocates nothing.
    void parallelFor(std::size_t begin, std::size_t end, std::size_t grainSize, FunctionRef<void(std::size_t, std::size_t)> body);

    // Stops the pools and the event loop, cancels the tasks that no worker started, which lets go of what their work holds, and from then on cancels what is scheduled at once, without running it and without reaching the pools or the loop. The engine calls it once the services that schedule work let go, before the runtimes of scripts close, so what that work holds, such as the references of a script, goes while the runtime that owns them is still open.
    void stop() noexcept;

    [[nodiscard]] std::size_t getWorkerCount() const noexcept {
        return workerCount;
    }

    // Returns the sentence of a failure that a job threw, such as one that `SerialQueue::drain` hands back.
    [[nodiscard]] static std::string describe(const std::exception_ptr& error);

    // Records every task that a worker runs from now on into the recorder as a span named `job` or `ioJob` on the lane of its thread, with the trace spans of the task inside it, until it is set to null.
    void setTraceRecorder(std::shared_ptr<debug::TraceRecorder> value);

  private:
    friend class ReadyQueue;
    friend class ScheduledTask;

    struct ParallelRange;

    static constexpr std::string_view kUnknownFailure = "A job failed with an unknown exception.";

    // Chunks per worker, so threads that start late or run slow chunks still share the range evenly.
    static constexpr std::size_t kChunksPerWorker = 4;

    // The most helpers one `parallelFor` schedules, whose handles it keeps on its stack.
    static constexpr std::size_t kMaxHelpers = 63;

    [[nodiscard]] static std::size_t countWorkers(Workers workers, const ExecutorClient& threads);
    [[nodiscard]] static std::unique_ptr<varn::runtime::Scheduler> makeScheduler(Workers workers, std::size_t taskWorkers, const ExecutorClient& threads);
    [[nodiscard]] TaskHandle scheduleTask(InplaceFunction<void()> work, const Options& options);

    // Hands a task whose dependencies finished, with the reference that the ready queue of its pool holds, to that queue, or to the store to cancel once the job system stopped.
    void post(ScheduledTask& task);

    [[nodiscard]] ReadyQueue& getReadyQueue(Pool pool) noexcept;

    // Hands a failure that reaches no caller to the error handler on the frame thread.
    void reportFailure(const std::exception_ptr& error);

    // Runs the work of a task with the trace recorder of the job system, and answers whether it ended without an exception, which reaches the error handler.
    bool execute(InplaceFunction<void()>& work, Pool pool);

    [[nodiscard]] bool isStopped() const noexcept {
        return stopped.load(std::memory_order_acquire);
    }

    ErrorHandler onError;
    ExecutorClient executor;
    std::size_t workerCount;
    std::thread::id frameThread = std::this_thread::get_id();
    std::shared_ptr<TaskStore> store;
    std::unique_ptr<ReadyQueue> taskQueue;
    std::unique_ptr<ReadyQueue> ioQueue;
    std::atomic<bool> stopped = false;
    std::mutex tracing;
    std::shared_ptr<debug::TraceRecorder> tracer;

    // The account of the thread that made the job system, which the objects that its tasks make count into.
    std::shared_ptr<debug::ObjectAccount> account;

    // Declared last, so the scheduler and the runners it still holds go first, which only name their ready queues.
    std::unique_ptr<varn::runtime::Scheduler> scheduler;
};

} // namespace haylen::core
