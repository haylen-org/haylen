#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/BackgroundTaskProvider.hpp"
#include "haylen/core/BackgroundTasks.hpp"
#include "haylen/core/BackgroundTasksClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::core {

// The background tasks of the system hold the engine of the process, reach the app that runs as events once it started, and end when the app finishes them, when their seconds pass, when the system takes their time back or when their owner ends.
class BackgroundTasksTest : public ::testing::Test {
  protected:
    // The task of a plugin, which writes how the app finished it.
    class Task final : public BackgroundTaskProvider {
      public:
        void finish(bool succeeded) override {
            finished = succeeded;
        }

        std::optional<bool> finished;
    };

    // What the app heard of the tasks, one line for each start and end.
    void listen() {
        // clang-format off
        started = ScopedConnection(fixture.engine().getEvents().on<Engine::BackgroundTaskStarted>([this](const Engine::BackgroundTaskStarted& event, EventBus::Event&) {
            heard.push_back("started " + std::string(event.name));
            lastTask = event.task;
        }));
        ended = ScopedConnection(fixture.engine().getEvents().on<Engine::BackgroundTaskEnded>([this](const Engine::BackgroundTaskEnded& event, EventBus::Event&) {
            heard.push_back("ended " + std::string(event.name) + " " + std::string(EnumNames<BackgroundTasks::End>::name(event.reason)));
        }));
        // clang-format on
    }

    [[nodiscard]] BackgroundTasks& tasks() {
        return fixture.engine().getKernel().getBackgroundTasks();
    }

    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Background", "identifier": "com.haylen.app.background"})"}}};
    std::vector<std::string> heard;
    std::uint64_t lastTask = 0;
    ScopedConnection started;
    ScopedConnection ended;
};

TEST_F(BackgroundTasksTest, TellsTheAppOfATaskAndHandsThePluginHowTheAppFinishedIt) {
    listen();
    LifetimeSource plugin;
    std::optional<bool> told;
    const std::uint64_t id = tasks().start({.name = "refresh", .seconds = 30.0F, .finish = [&told](bool succeeded) { told = succeeded; }}, plugin.getLifetime());
    EXPECT_TRUE(fixture.engine().getKernel().getEngineHolds().isHeld());
    fixture.frames(1);
    ASSERT_EQ(heard, (std::vector<std::string>{"started refresh"}));
    EXPECT_EQ(lastTask, id);

    EXPECT_TRUE(tasks().finish(id, true));
    EXPECT_EQ(told, true);
    EXPECT_FALSE(tasks().finish(id, true));
    fixture.frames(1);
    EXPECT_EQ(heard, (std::vector<std::string>{"started refresh", "ended refresh finished"}));
    EXPECT_FALSE(fixture.engine().getKernel().getEngineHolds().isHeld());
}

// A task that the system gives a moment ends as a failure in the first frame after its seconds passed, before the system would stop the app.
TEST_F(BackgroundTasksTest, EndsATaskThatRunsPastItsSecondsAsAFailure) {
    listen();
    LifetimeSource plugin;
    std::optional<bool> told;
    tasks().start({.name = "sync", .seconds = 0.05F, .finish = [&told](bool succeeded) { told = succeeded; }}, plugin.getLifetime());
    ASSERT_TRUE(fixture.frameUntil([&told] { return told.has_value(); }));
    EXPECT_EQ(told, false);
    fixture.frames(1);
    EXPECT_EQ(heard.back(), "ended sync expired");
}

// The plugin removes a task whose time the system took back, which the app hears as expired, and the task hears no finish, since the system ended it.
TEST_F(BackgroundTasksTest, ExpiresATaskThatThePluginRemoves) {
    listen();
    const BackgroundTasksClient service(*fixture.engine().getKernel().getServices().find(BackgroundTasksClient::kName));
    const LifetimesClient lifetimes(*fixture.engine().getKernel().getServices().find(LifetimesClient::kName));
    Task task;
    const HaylenOwner owner = lifetimes.create({});
    const HaylenHandle handle = service.add(task.getClient(), {.name = "upload", .seconds = 30.0F}, owner);
    fixture.frames(1);
    service.remove(handle);
    fixture.frames(1);
    EXPECT_EQ(heard, (std::vector<std::string>{"started upload", "ended upload expired"}));
    EXPECT_FALSE(task.finished.has_value());
    EXPECT_FALSE(tasks().finish(handle, true));

    try {
        service.remove(handle);
        FAIL() << "A task that ended was removed again.";
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_STALE);
    }

    lifetimes.end(owner);
}

// The end of the plugin that started a task ends the task, since nothing would tell the system how it went.
TEST_F(BackgroundTasksTest, ExpiresATaskWhoseOwnerEnded) {
    listen();
    std::optional<LifetimeSource> plugin(std::in_place);
    tasks().start({.name = "fetch", .seconds = 30.0F, .finish = [](bool) {}}, plugin->getLifetime());
    fixture.frames(1);
    plugin.reset();
    EXPECT_FALSE(tasks().isRunning());
    fixture.frames(1);
    EXPECT_EQ(heard, (std::vector<std::string>{"started fetch", "ended fetch expired"}));
}

// An app that starts again while a task lasts hears that task start once more, so its new scripts can finish it.
TEST_F(BackgroundTasksTest, TellsAnAppThatStartsAgainOfTheTasksThatLast) {
    LifetimeSource plugin;
    const std::uint64_t id = tasks().start({.name = "refresh", .seconds = 30.0F, .finish = [](bool) {}}, plugin.getLifetime());
    fixture.frames(1);
    fixture.restart();
    listen();
    fixture.frames(1);
    EXPECT_EQ(heard, (std::vector<std::string>{"started refresh"}));
    EXPECT_EQ(lastTask, id);
    EXPECT_TRUE(tasks().finish(id, true));
}

TEST_F(BackgroundTasksTest, RefusesATaskThatTheSystemCouldNotEnd) {
    LifetimeSource plugin;
    EXPECT_THROW(tasks().start({.name = "", .seconds = 30.0F, .finish = [](bool) {}}, plugin.getLifetime()), std::invalid_argument);
    EXPECT_THROW(tasks().start({.name = "refresh", .seconds = 0.0F, .finish = [](bool) {}}, plugin.getLifetime()), std::invalid_argument);
    EXPECT_THROW(tasks().start({.name = "refresh", .seconds = 30.0F, .finish = {}}, plugin.getLifetime()), std::invalid_argument);
    EXPECT_THROW(tasks().start({.name = "refresh", .seconds = 30.0F, .finish = [](bool) {}}, Lifetime{}), std::invalid_argument);
    EXPECT_FALSE(tasks().isRunning());
}

// The reason of an engine that a task started names the task only while no other hold lasts, so an app that a car display also shows starts for the car.
TEST_F(BackgroundTasksTest, NamesAnotherHoldBeforeTheTasksAsTheReasonOfTheEngine) {
    LifetimeSource plugin;
    tasks().start({.name = "refresh", .seconds = 30.0F, .finish = [](bool) {}}, plugin.getLifetime());
    EngineHolds& holds = fixture.engine().getKernel().getEngineHolds();
    EXPECT_EQ(holds.getReason(), BackgroundTasks::kLaunchReason);

    LifetimeSource car;
    holds.hold("car", car.getLifetime());
    EXPECT_EQ(holds.getReason(), "car");
}

} // namespace haylen::core
