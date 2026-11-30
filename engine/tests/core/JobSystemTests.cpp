#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/debug/TraceRecorder.hpp"
#include "support/AllocationTracker.hpp"
#include "support/SchedulerPump.hpp"

namespace haylen::core {

class JobSystemTest : public ::testing::Test {
  protected:
    // Holds the workers of the task pool in their jobs until it opens, and counts the workers that started and left.
    struct Gate {
        std::atomic<std::size_t> started{0};
        std::atomic<std::size_t> left{0};
        std::atomic<bool> open{false};
    };

    // A worker that the gate holds leaves at this bound even when the test never opens the gate, so a test that fails early never hangs on its workers.
    static constexpr std::chrono::seconds kGateBound{10};

    static void occupyWorkers(JobSystem& jobs, Gate& gate) {
        for (std::size_t worker = 0; worker < jobs.getWorkerCount(); ++worker) {
            // clang-format off
            jobs.schedule([&gate] {
                ++gate.started;

                const auto deadline = std::chrono::steady_clock::now() + kGateBound;
                while (!gate.open && std::chrono::steady_clock::now() < deadline) {
                    std::this_thread::yield();
                }

                if (!gate.open) {
                    ADD_FAILURE() << "The gate held a worker for longer than its bound.";
                }

                ++gate.left;
            });
            // clang-format on
        }
    }

    // The phase of each event of the written trace with the name, in the order the trace holds them.
    [[nodiscard]] static std::string phasesOf(const debug::TraceRecorder& trace, std::string_view name) {
        const Json written = Json::parse(trace.toJson());
        std::string phases;
        for (const Json& event : written.at("traceEvents")) {
            if (event.at("name").get_ref<const std::string&>() == name) {
                phases += event.at("ph").get<std::string>();
            }
        }

        return phases;
    }

    // Runs a frame like the ones of an app: a chain of tasks that each run after the one before, a wait for its last, a parallel loop over the values, and the release of every handle.
    static void runFrame(JobSystem& jobs, std::span<TaskHandle> chain, std::atomic<std::size_t>& ran, std::vector<int>& values) {
        for (std::size_t index = 0; index < chain.size(); ++index) {
            const std::array<TaskHandle, 1> after{index == 0 ? TaskHandle() : chain[index - 1]};
            chain[index] = jobs.schedule([&ran] { ++ran; }, {.after = after});
        }

        chain.back().wait();
        // clang-format off
        jobs.parallelFor(0, values.size(), 16, [&values](std::size_t begin, std::size_t end) {
            for (std::size_t index = begin; index < end; ++index) {
                ++values[index];
            }
        });
        // clang-format on

        for (TaskHandle& handle : chain) {
            handle = TaskHandle();
        }
    }
};

TEST_F(JobSystemTest, RunDeliversValuesOnTheFrameThread) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });
    const auto frameThread = std::this_thread::get_id();

    std::atomic<bool> done{false};
    // clang-format off
    jobs.run([] { return 21 * 2; }, [&](JobSystem::Result<int> result) {
        ASSERT_TRUE(result.isOk());
        EXPECT_EQ(*result.value, 42);
        EXPECT_EQ(std::this_thread::get_id(), frameThread);
        done = true;
    });
    // clang-format on

    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return done.load(); }));
}

TEST_F(JobSystemTest, RunReportsExceptions) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    std::string error;
    std::string unknownError;
    jobs.run([]() -> int { throw std::runtime_error("decode failed"); }, [&](JobSystem::Result<int> result) { error = result.error; });
    jobs.run([]() -> int { throw 7; }, [&](JobSystem::Result<int> result) { unknownError = result.error; });

    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return !error.empty() && !unknownError.empty(); }));
    EXPECT_EQ(error, "decode failed");
    EXPECT_NE(unknownError.find("unknown"), std::string::npos);
}

TEST_F(JobSystemTest, PostAndPostIoRunInBackground) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    std::atomic<int> count{0};
    jobs.schedule([&] { ++count; });
    jobs.schedule([&] { ++count; }, {.pool = JobSystem::Pool::Io});
    jobs.postToFrame([&] { ++count; });

    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return count.load() == 3; }));
    EXPECT_GE(jobs.getWorkerCount(), 1U);
}

TEST_F(JobSystemTest, ReportsExceptionsThatEscapePostedWork) {
    std::vector<std::string> errors;
    JobSystem jobs([&](const std::string& message) { errors.push_back(message); });

    jobs.schedule([] { throw std::runtime_error("worker failed"); });
    jobs.schedule([] { throw 3; }, {.pool = JobSystem::Pool::Io});
    jobs.postToFrame([] { throw std::logic_error("frame failed"); });

    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return errors.size() == 3; }));
    std::sort(errors.begin(), errors.end());
    EXPECT_EQ(errors[0], "A job failed with an unknown exception.");
    EXPECT_EQ(errors[1], "frame failed");
    EXPECT_EQ(errors[2], "worker failed");
}

TEST_F(JobSystemTest, ParallelForCoversTheWholeRange) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    std::vector<int> values(10000, 0);
    // clang-format off
    jobs.parallelFor(0, values.size(), 64, [&](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            values[index] = static_cast<int>(index);
        }
    });
    // clang-format on

    std::vector<int> expected(values.size());
    std::iota(expected.begin(), expected.end(), 0);
    EXPECT_EQ(values, expected);

    int calls = 0;
    jobs.parallelFor(5, 5, 1, [&](std::size_t, std::size_t) { ++calls; });
    // clang-format off
    jobs.parallelFor(0, 3, 100, [&](std::size_t begin, std::size_t end) {
        EXPECT_EQ(begin, 0U);
        EXPECT_EQ(end, 3U);
        ++calls;
    });
    // clang-format on

    EXPECT_EQ(calls, 1);
}

TEST_F(JobSystemTest, ParallelForPropagatesTheFirstException) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    // clang-format off
    const auto failAfterTheFirstChunk = [](std::size_t begin, std::size_t) {
        if (begin > 0) {
            throw std::runtime_error("later chunk failed");
        }
    };
    const auto failInTheFirstChunk = [](std::size_t begin, std::size_t) {
        if (begin == 0) {
            throw std::logic_error("first chunk failed");
        }
    };
    // clang-format on

    EXPECT_THROW(jobs.parallelFor(0, 1000, 1, failAfterTheFirstChunk), std::runtime_error);
    EXPECT_THROW(jobs.parallelFor(0, 1000, 1, failInTheFirstChunk), std::logic_error);
}

TEST_F(JobSystemTest, ParallelForNeverWaitsBehindBusyWorkers) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    // Every worker runs a long job, like an asynchronous navmesh build, so no worker can take a chunk.
    Gate gate;
    occupyWorkers(jobs, gate);
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.started.load() == jobs.getWorkerCount(); }));

    std::vector<int> values(1000, 0);
    std::atomic<bool> finished{false};
    // clang-format off
    std::thread caller([&] {
        jobs.parallelFor(0, values.size(), 1, [&](std::size_t begin, std::size_t end) {
            for (std::size_t index = begin; index < end; ++index) {
                values[index] = 1;
            }
        });
        finished = true;
    });
    // clang-format on

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!finished && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    const bool finishedWhileBusy = finished;
    gate.open = true;
    caller.join();
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.left.load() == jobs.getWorkerCount(); }));
    EXPECT_TRUE(finishedWhileBusy) << "The caller ran every chunk while the workers were busy.";
    EXPECT_EQ(std::accumulate(values.begin(), values.end(), 0), 1000);
}

// A job system that stopped drops what waits and every later post at once, so nothing it holds outlives the runtimes of scripts, and its stop waits for the jobs that workers run.
TEST_F(JobSystemTest, StopsWithoutRunningQueuedOrLaterWork) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    // Every worker waits at the gate, so the next job stays in the queue.
    Gate gate;
    occupyWorkers(jobs, gate);
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.started.load() == jobs.getWorkerCount(); }));

    auto queued = std::make_shared<int>(0);
    const std::weak_ptr<int> watchedQueued = queued;
    std::atomic<bool> ran{false};
    jobs.schedule([&ran, sentinel = std::move(queued)] { ran = sentinel != nullptr; });

    // The stop drops the queued job before it waits for the workers, which leave once the gate opens.
    // clang-format off
    std::thread opener([&gate, &watchedQueued] {
        const auto deadline = std::chrono::steady_clock::now() + kGateBound;
        while (!watchedQueued.expired() && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::yield();
        }

        gate.open = true;
    });
    // clang-format on
    jobs.stop();
    opener.join();
    EXPECT_TRUE(watchedQueued.expired());
    EXPECT_EQ(gate.left.load(), jobs.getWorkerCount());

    auto later = std::make_shared<int>(0);
    const std::weak_ptr<int> watchedLater = later;
    jobs.schedule([&ran, sentinel = later] { ran = sentinel != nullptr; });
    jobs.schedule([&ran, sentinel = later] { ran = sentinel != nullptr; }, {.pool = JobSystem::Pool::Io});
    jobs.postToFrame([&ran, sentinel = std::move(later)] { ran = sentinel != nullptr; });
    EXPECT_TRUE(watchedLater.expired()) << "Work posted after the stop goes at once.";
    EXPECT_FALSE(ran);
}

TEST_F(JobSystemTest, ATaskRunsAfterTheTasksItNames) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    std::atomic<int> finished{0};
    const TaskHandle first = jobs.schedule([&finished] { ++finished; });
    const TaskHandle second = jobs.schedule([&finished] { ++finished; }, {.pool = JobSystem::Pool::Io});
    const std::array<TaskHandle, 2> both{first, second};

    int seen = -1;
    const TaskHandle last = jobs.schedule([&finished, &seen] { seen = finished.load(); }, {.after = both});
    last.wait();
    EXPECT_EQ(seen, 2);
    EXPECT_EQ(last.getState(), TaskHandle::State::Done);
    EXPECT_TRUE(first.isDone() && second.isDone());
    EXPECT_TRUE(TaskHandle().isDone());
}

// A wait runs a task that no worker started on the calling thread, and first the tasks it runs after, so it never waits behind busy workers.
TEST_F(JobSystemTest, AWaitRunsTheTasksThatNoWorkerStarted) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    Gate gate;
    occupyWorkers(jobs, gate);
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.started.load() == jobs.getWorkerCount(); }));

    const auto caller = std::this_thread::get_id();
    std::vector<std::thread::id> threads;
    const TaskHandle first = jobs.schedule([&threads] { threads.push_back(std::this_thread::get_id()); });
    const std::array<TaskHandle, 1> after{first};
    const TaskHandle second = jobs.schedule([&threads] { threads.push_back(std::this_thread::get_id()); }, {.after = after});
    EXPECT_EQ(second.getState(), TaskHandle::State::Waiting);

    second.wait();
    gate.open = true;
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.left.load() == jobs.getWorkerCount(); }));
    EXPECT_EQ(threads, (std::vector<std::thread::id>{caller, caller}));
}

// The tasks after one that failed or was cancelled still run, and read how it ended.
TEST_F(JobSystemTest, DependentsRunAfterTasksThatFailedOrWereCancelled) {
    std::atomic<int> errors{0};
    JobSystem jobs([&errors](const std::string&) { ++errors; });

    LifetimeSource owner;
    owner.end();
    bool ran = false;
    const TaskHandle failing = jobs.schedule([] { throw std::runtime_error("The task failed."); });
    const TaskHandle cancelled = jobs.schedule([&ran] { ran = true; }, {.owner = owner.getLifetime()});
    const std::array<TaskHandle, 2> both{failing, cancelled};

    std::vector<TaskHandle::State> states;
    const TaskHandle reader = jobs.schedule([&] { states = {failing.getState(), cancelled.getState()}; }, {.after = both});
    reader.wait();
    EXPECT_EQ(states, (std::vector<TaskHandle::State>{TaskHandle::State::Failed, TaskHandle::State::Cancelled}));
    EXPECT_FALSE(ran);
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return errors.load() == 1; }));
}

// A task whose owner ended before a worker took it never runs and lets go of what it holds, and the completion of a run whose owner ended never reaches the frame thread.
TEST_F(JobSystemTest, AnOwnerThatEndedCancelsItsTasksAndCompletions) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    Gate gate;
    occupyWorkers(jobs, gate);
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.started.load() == jobs.getWorkerCount(); }));

    LifetimeSource owner;
    auto held = std::make_shared<int>(0);
    const std::weak_ptr<int> watched = held;
    std::atomic<bool> ran{false};
    const TaskHandle task = jobs.schedule([&ran, sentinel = std::move(held)] { ran = sentinel != nullptr; }, {.owner = owner.getLifetime()});
    owner.end();
    gate.open = true;
    task.wait();
    EXPECT_EQ(task.getState(), TaskHandle::State::Cancelled);
    EXPECT_FALSE(ran);
    EXPECT_TRUE(watched.expired());

    LifetimeSource completing;
    std::atomic<bool> worked{false};
    bool completed = false;
    const TaskHandle running = jobs.run([&worked] { return worked = true; }, [&completed](JobSystem::Result<bool>) { completed = true; }, {.owner = completing.getLifetime()});
    running.wait();
    completing.end();
    jobs.poll(std::chrono::milliseconds(50));
    EXPECT_TRUE(worked);
    EXPECT_FALSE(completed);
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.left.load() == jobs.getWorkerCount(); }));
}

TEST_F(JobSystemTest, ParallelForRunsInsideTasks) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    constexpr std::size_t kTasks = 4;
    constexpr std::size_t kItems = 4096;
    std::vector<std::vector<int>> values(kTasks, std::vector<int>(kItems, 0));
    std::vector<TaskHandle> tasks;
    for (std::size_t task = 0; task < kTasks; ++task) {
        // clang-format off
        tasks.push_back(jobs.schedule([&jobs, &row = values[task]] {
            jobs.parallelFor(0, row.size(), 16, [&row](std::size_t begin, std::size_t end) {
                for (std::size_t index = begin; index < end; ++index) {
                    row[index] = 1;
                }
            });
        }));
        // clang-format on
    }

    for (const TaskHandle& task : tasks) {
        task.wait();
        EXPECT_EQ(task.getState(), TaskHandle::State::Done);
    }

    for (const std::vector<int>& row : values) {
        EXPECT_EQ(std::accumulate(row.begin(), row.end(), 0), static_cast<int>(kItems));
    }
}

// A job system that warmed up keeps the records of its tasks, the edges of their dependencies, the workers of its pools and the room of their queues, so a frame that schedules and waits for no more tasks than an earlier one allocates nothing.
TEST_F(JobSystemTest, SchedulingWaitingAndParallelForAllocateNothingOnceWarm) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    constexpr std::size_t kTasks = 200;
    std::vector<TaskHandle> chain(kTasks * 2);
    std::vector<int> values(4096, 0);
    std::atomic<std::size_t> ran{0};

    // A pool starts a worker only when a task waits and every worker it started is busy, so the warm-up holds every worker, which starts all of them.
    Gate gate;
    occupyWorkers(jobs, gate);
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.started.load() == jobs.getWorkerCount(); }));
    gate.open = true;
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.left.load() == jobs.getWorkerCount(); }));

    runFrame(jobs, chain, ran, values);
    std::size_t allocated = 0;
    {
        const test::AllocationTracker tracker;
        runFrame(jobs, std::span(chain).first(kTasks), ran, values);
        allocated = tracker.getTotal();
    }

    EXPECT_EQ(allocated, 0U);
    EXPECT_EQ(ran.load(), kTasks * 3);
    EXPECT_EQ(values.front(), 2);
}

// Frames whose waits run every task because no worker gets to run, as on a machine busy with other work, leave nothing behind for the workers, so a frame like an earlier one allocates nothing however late the workers come.
TEST_F(JobSystemTest, FramesAllocateNothingOnceWarmWhileNoWorkerRuns) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    constexpr std::size_t kTasks = 200;
    std::vector<TaskHandle> chain(kTasks);
    std::vector<int> values(4096, 0);
    std::atomic<std::size_t> ran{0};

    Gate gate;
    occupyWorkers(jobs, gate);
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.started.load() == jobs.getWorkerCount(); }));

    runFrame(jobs, chain, ran, values);
    std::size_t allocated = 0;
    {
        const test::AllocationTracker tracker;
        runFrame(jobs, chain, ran, values);
        allocated = tracker.getTotal();
    }

    gate.open = true;
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.left.load() == jobs.getWorkerCount(); }));
    EXPECT_EQ(allocated, 0U);
    EXPECT_EQ(ran.load(), kTasks * 2);
    EXPECT_EQ(values.front(), 2);
}

TEST_F(JobSystemTest, AHandleOutlivesItsJobSystem) {
    TaskHandle kept;
    {
        JobSystem jobs([](const std::string& message) { FAIL() << message; });
        kept = jobs.schedule([] {});
        kept.wait();
    }

    EXPECT_EQ(kept.getState(), TaskHandle::State::Done);
    kept.wait();
}

// A stop cancels the tasks that no worker started and the ones that wait for them, and lets go of what they hold.
TEST_F(JobSystemTest, AStopCancelsTheTasksThatWaitForCancelledOnes) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    Gate gate;
    occupyWorkers(jobs, gate);
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.started.load() == jobs.getWorkerCount(); }));

    auto held = std::make_shared<int>(0);
    const std::weak_ptr<int> watched = held;
    const TaskHandle first = jobs.schedule([] {});
    const std::array<TaskHandle, 1> after{first};
    const TaskHandle second = jobs.schedule([sentinel = std::move(held)] { (void)sentinel; }, {.after = after});

    // The workers leave the gate once the stop let go of the waiting task, and the stop waits for them.
    // clang-format off
    std::thread opener([&gate, &watched] {
        const auto deadline = std::chrono::steady_clock::now() + kGateBound;
        while (!watched.expired() && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::yield();
        }

        gate.open = true;
    });
    // clang-format on
    jobs.stop();
    opener.join();
    EXPECT_EQ(first.getState(), TaskHandle::State::Cancelled);
    EXPECT_EQ(second.getState(), TaskHandle::State::Cancelled);
    EXPECT_TRUE(watched.expired());
    EXPECT_EQ(jobs.schedule([] {}).getState(), TaskHandle::State::Cancelled);
}

// A stop sweeps the records of the job system while workers let go of the last references of the tasks they finished, so the sweep skips the records on their way back to the store and none goes back twice, which the sanitizer of threads checks.
TEST_F(JobSystemTest, AStopSweepsWhileWorkersReleaseFinishedTasks) {
    constexpr int kRounds = 20;
    constexpr int kTasks = 500;
    for (int round = 0; round < kRounds; ++round) {
        JobSystem jobs([](const std::string& message) { FAIL() << message; });
        std::atomic<int> ran{0};
        for (int task = 0; task < kTasks; ++task) {
            jobs.schedule([&ran] { ++ran; });
        }

        jobs.stop();
        EXPECT_LE(ran.load(), kTasks);
        EXPECT_EQ(jobs.schedule([] {}).getState(), TaskHandle::State::Cancelled);
    }
}

// A wait runs a task the moment a worker makes it ready, while that worker still hands it to its ready queue, and a chain keeps only the handle of its last task, so the queue holds a reference of its own and the task outlives both.
TEST_F(JobSystemTest, AWaitRacesTheWorkerThatMakesATaskReady) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });

    constexpr int kRounds = 300;
    constexpr int kLength = 32;
    std::atomic<int> ran{0};
    for (int round = 0; round < kRounds; ++round) {
        TaskHandle last;
        for (int index = 0; index < kLength; ++index) {
            const std::array<TaskHandle, 1> after{last};
            last = jobs.schedule([&ran] { ++ran; }, {.after = after});
        }

        last.wait();
    }

    EXPECT_EQ(ran.load(), kRounds * kLength);
}

// The work of a job may hand its result to the frame thread before it returns, so the span of the job begins with it, and a trace written while the job still runs holds the job as begun.
TEST_F(JobSystemTest, ATraceWrittenWhileAJobRunsHoldsTheJob) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });
    const auto trace = std::make_shared<debug::TraceRecorder>();
    jobs.setTraceRecorder(trace);

    Gate gate;
    occupyWorkers(jobs, gate);
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.started.load() == jobs.getWorkerCount(); }));
    jobs.setTraceRecorder(nullptr);
    EXPECT_EQ(phasesOf(*trace, "job"), std::string(jobs.getWorkerCount(), 'B'));

    gate.open = true;
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return gate.left.load() == jobs.getWorkerCount(); }));
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return phasesOf(*trace, "job") == std::string(jobs.getWorkerCount(), 'X'); }));
}

} // namespace haylen::core
