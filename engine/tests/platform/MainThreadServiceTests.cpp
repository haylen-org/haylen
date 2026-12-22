#include <gtest/gtest.h>

#include <exception>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/platform/MainThreadClient.hpp"
#include "platform/MainThreadService.hpp"

namespace haylen::platform {

// The works for the main thread on a system whose main thread and frame thread the test runs by hand.
class MainThreadServiceTest : public ::testing::Test {
  protected:
    // A work that counts its runs and whose token lives as long as the provider keeps the work.
    struct Work {
        std::shared_ptr<int> token = std::make_shared<int>(0);
        std::weak_ptr<int> kept = token;
        std::vector<bool> frameThreads;
        bool failing = false;

        [[nodiscard]] HaylenCallback make() {
            // clang-format off
            return core::ContractCallback::make<MainThreadClient::Run>([this, held = std::exchange(token, {})](const MainThreadClient::Run& run) {
                ++*held;
                frameThreads.push_back(run.frameThread);
                if (failing) {
                    throw std::runtime_error("The tray icon is gone.");
                }
            });
            // clang-format on
        }

        [[nodiscard]] bool isKept() const {
            return !kept.expired();
        }
    };

    static void run(std::vector<std::function<void()>>& tasks) {
        const std::vector<std::function<void()>> taken = std::exchange(tasks, {});
        for (const std::function<void()>& task : taken) {
            task();
        }
    }

    core::LifetimesService lifetimes{[](std::exception_ptr) {}};
    std::vector<std::function<void()>> mainTasks;
    std::vector<std::function<void()>> frameTasks;
    // clang-format off
    MainThreadService service{{
        .lifetimes = [this]() -> core::LifetimesService& { return lifetimes; },
        .dispatch = [this](std::function<void()> task) { mainTasks.push_back(std::move(task)); },
        .post = [this](std::function<void()> task) { frameTasks.push_back(std::move(task)); },
        .frameOnMain = false}};
    // clang-format on
};

TEST_F(MainThreadServiceTest, RunsTheWorksOnTheMainThreadInOrderAndReleasesThemOnTheFrameThread) {
    Work first;
    Work second;
    service.getClient().run(first.make(), {.owner = 0});
    service.getClient().run(second.make(), {.owner = 0});
    EXPECT_TRUE(first.frameThreads.empty());

    run(mainTasks);
    EXPECT_EQ(first.frameThreads, std::vector<bool>{false});
    EXPECT_EQ(second.frameThreads, std::vector<bool>{false});
    EXPECT_TRUE(first.isKept());

    run(frameTasks);
    EXPECT_FALSE(first.isKept());
    EXPECT_FALSE(second.isKept());
}

TEST_F(MainThreadServiceTest, TheEndOfTheOwnerDropsAWorkThatHasNotStarted) {
    const HaylenOwner owner = lifetimes.create({});
    Work work;
    service.getClient().run(work.make(), {.owner = owner});

    lifetimes.end(owner);
    run(mainTasks);
    run(frameTasks);
    EXPECT_TRUE(work.frameThreads.empty());
    EXPECT_FALSE(work.isKept());
}

TEST_F(MainThreadServiceTest, AFailureOfTheWorkReachesTheFrameThread) {
    Work work;
    work.failing = true;
    service.getClient().run(work.make(), {.owner = 0});

    run(mainTasks);
    EXPECT_EQ(frameTasks.size(), 1U);
    EXPECT_THROW(run(frameTasks), std::runtime_error);
    EXPECT_FALSE(work.isKept());
}

TEST_F(MainThreadServiceTest, AWorkThatRunsOnTheFrameThreadKnowsIt) {
    std::vector<std::function<void()>> tasks;
    // clang-format off
    MainThreadService frames{{
        .lifetimes = [this]() -> core::LifetimesService& { return lifetimes; },
        .dispatch = [&tasks](std::function<void()> task) { tasks.push_back(std::move(task)); },
        .post = [&tasks](std::function<void()> task) { tasks.push_back(std::move(task)); },
        .frameOnMain = true}};
    // clang-format on
    Work work;
    frames.getClient().run(work.make(), {.owner = 0});

    run(tasks);
    EXPECT_EQ(work.frameThreads, std::vector<bool>{true});
    EXPECT_TRUE(tasks.empty());
    EXPECT_FALSE(work.isKept());
}

TEST_F(MainThreadServiceTest, APlatformWithoutAMainThreadThatNativeCodeReachesAnswersUnsupported) {
    const MainThreadClient client;
    Work work;

    EXPECT_FALSE(client.isPresent());
    EXPECT_THROW(client.run(work.make(), {.owner = 0}), core::ContractError);
}

} // namespace haylen::platform
