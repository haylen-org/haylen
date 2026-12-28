#include <gtest/gtest.h>

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/ExecutorClient.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "support/DefinedPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/ProcessServices.hpp"
#include "support/TestApplication.hpp"
#include "support/ThreadExecutor.hpp"

namespace haylen::core {

// A plugin of the process starts once and outlives every engine of the process, while its part of the engine starts with each engine, and what it publishes before any engine runs reaches the first one.
class ProcessTest : public ::testing::Test {
  protected:
    // The event that the plugin of the process publishes when it starts, with the number of its starts.
    struct ClockStarted {
        int starts = 0;

        static void describe(TypeBuilder<ClockStarted>& type) {
            type.name("ClockStarted").category(TypeDescriptor::Category::Event).field<&ClockStarted::starts>("starts");
        }
    };

    // A plugin of the process that provides a service of its own and counts the starts of its two parts.
    class Clock final : public Plugin {
      public:
        static constexpr std::string_view kClockService = "test.Clock";

        void define(PluginDefinition& definition) override {
            definition.setId("test.clock");
            definition.setScope(PluginDefinition::Scope::Process);
            definition.provide(kClockService, {&kTable, this});
        }

        void startProcess(Kernel& kernel) override {
            ++processStarts;
            processOwner = getOwner();
            kernel.publish(ClockStarted{.starts = processStarts});
        }

        void start(Engine& engine) override {
            ++engineStarts;
            engineOwner = getOwner();
            engine.getTypes().add<ClockStarted>();
        }

        void stop(Engine&) override {
            ++engineStops;
            lastsInStop = !getLifetime().isEnded();
            try {
                static_cast<void>(getOwner());
            } catch (const std::logic_error&) {
                ++refusedOwners;
            }
        }

        int processStarts = 0;
        int engineStarts = 0;
        int engineStops = 0;
        int refusedOwners = 0;
        bool lastsInStop = false;
        HaylenOwner processOwner = 0;
        HaylenOwner engineOwner = 0;

      private:
        static constexpr int kTable = 0;
    };

    // The options of a fixture whose process runs the clock, which the test then reaches through `clock`.
    [[nodiscard]] test::EngineFixture::Options withClock() {
        // clang-format off
        return {.processPlugins = [this](PluginSet& set) {
            auto plugin = std::make_unique<Clock>();
            clock = plugin.get();
            set.add(std::move(plugin));
        }};
        // clang-format on
    }

    // A plugin of the engine that requires the service of the clock.
    [[nodiscard]] static std::unique_ptr<Plugin> makeWatcher(HaylenObject& resolved) {
        // clang-format off
        return std::make_unique<test::DefinedPlugin>([&resolved](PluginDefinition& definition) {
            definition.setId("test.watch");
            definition.require(Clock::kClockService, resolved);
        });
        // clang-format on
    }

    // The options of a fixture whose process runs the jobs of its engines on the executor, which a plugin of the process provides.
    [[nodiscard]] static test::EngineFixture::Options withExecutor(test::ThreadExecutor& executor) {
        return {.processPlugins = test::ProcessServices::provide(ExecutorClient::kName, executor.getObject())};
    }

    Clock* clock = nullptr;
};

TEST_F(ProcessTest, StartsAPluginOfTheProcessOnceAcrossRestarts) {
    test::EngineFixture fixture({}, nullptr, withClock());
    ASSERT_NE(clock, nullptr);

    fixture.restart();
    fixture.restart();
    fixture.restart();

    EXPECT_EQ(clock->processStarts, 1);
    EXPECT_EQ(clock->engineStarts, 4);
    EXPECT_EQ(clock->engineStops, 3);
}

// What the plugin registers as the process starts it, such as a provider of content keys, stays while its parts of the engines come and go.
TEST_F(ProcessTest, EndsTheOwnerOfEachPartOfThePluginWithThatPartAlone) {
    test::EngineFixture fixture({}, nullptr, withClock());
    ASSERT_NE(clock, nullptr);
    const LifetimesClient lifetimes = fixture.engine().getClient<LifetimesClient>();
    const HaylenOwner process = clock->processOwner;
    const HaylenOwner first = clock->engineOwner;
    EXPECT_FALSE(lifetimes.isEnded(process));
    EXPECT_FALSE(lifetimes.isEnded(first));

    fixture.restart();

    EXPECT_FALSE(lifetimes.isEnded(process));
    EXPECT_TRUE(lifetimes.isEnded(first));
    EXPECT_FALSE(lifetimes.isEnded(clock->engineOwner));
}

// What the part of an engine registers as it stops would outlive the engine under the owner of the process.
TEST_F(ProcessTest, HandsTheStopOfAPartNoOwnerOfTheProcess) {
    test::EngineFixture fixture({}, nullptr, withClock());
    ASSERT_NE(clock, nullptr);

    fixture.restart();
    EXPECT_EQ(clock->engineStops, 1);
    EXPECT_EQ(clock->refusedOwners, 1);
    EXPECT_FALSE(clock->lastsInStop);
}

TEST_F(ProcessTest, DeliversWhatThePluginPublishedBeforeAnyEngineToTheFirstEngine) {
    test::EngineFixture fixture({}, nullptr, withClock());
    std::vector<int> heard;
    const Connection listener = fixture.engine().getEvents().on<ClockStarted>([&heard](const ClockStarted& started, EventBus::Event&) { heard.push_back(started.starts); });

    fixture.frames(2);

    EXPECT_EQ(heard, std::vector<int>{1});
}

TEST_F(ProcessTest, GivesAPluginOfTheEngineTheServiceOfAPluginOfTheProcess) {
    HaylenObject resolved{};
    auto application = std::make_unique<test::TestApplication>(nullptr, [&resolved](PluginSet& set) { set.add(makeWatcher(resolved)); });

    test::EngineFixture fixture({}, std::move(application), withClock());

    EXPECT_EQ(resolved.self, clock);
}

TEST_F(ProcessTest, RunsTheJobsOfTheEngineOnTheExecutorOfAPluginOfTheProcess) {
    test::ThreadExecutor executor;
    test::EngineFixture fixture({}, nullptr, withExecutor(executor));
    JobSystem& jobs = fixture.engine().getJobs();
    EXPECT_EQ(jobs.getWorkerCount(), test::ThreadExecutor::kWorkers);

    std::mutex mutex;
    std::condition_variable finished;
    std::optional<std::thread::id> thread;
    // clang-format off
    jobs.schedule([&] {
        const std::scoped_lock lock(mutex);
        thread = std::this_thread::get_id();
        finished.notify_all();
    });
    // clang-format on

    std::unique_lock lock(mutex);
    ASSERT_TRUE(finished.wait_for(lock, std::chrono::seconds(10), [&thread] { return thread.has_value(); }));
    EXPECT_EQ(*thread, executor.getThread());
}

} // namespace haylen::core
