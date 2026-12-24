#include <gtest/gtest.h>

#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/ErrorScreenClient.hpp"
#include "haylen/core/ErrorScreenProvider.hpp"
#include "haylen/core/ErrorScreensClient.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::core {

// The error screen that a plugin adds last shows each error in place of the screen of the engine, which shows again once that screen leaves or fails, and the actions of the person reach the app through the registry.
class ErrorScreensTest : public ::testing::Test {
  protected:
    // Records what the engine asks of it, and fails its drawing while `failing` is set.
    class Screen final : public ErrorScreenProvider {
      public:
        void show(const ErrorScreenClient::Error& stopped) override {
            message = std::string(stopped.message);
            report = std::string(stopped.report);
            canGoBack = stopped.canGoBack;
            showing = true;
        }

        void update() override {
            ++updates;
        }

        void render() override {
            if (failing) {
                throw std::runtime_error("The screen has no art.");
            }

            ++renders;
        }

        void hide() noexcept override {
            showing = false;
            ++hides;
        }

        std::string message;
        std::string report;
        bool canGoBack = false;
        bool showing = false;
        bool failing = false;
        int updates = 0;
        int renders = 0;
        int hides = 0;
    };

    [[nodiscard]] ErrorScreensClient getScreens() {
        return ErrorScreensClient(fixture.engine().findObject(Names::intern(ErrorScreensClient::kName)));
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    test::EngineFixture fixture;
};

TEST_F(ErrorScreensTest, ShowsEachErrorOnTheScreenAddedLastUntilTheAppGoesBack) {
    const ErrorScreensClient screens = getScreens();
    ASSERT_TRUE(screens.isPresent());
    Screen first;
    Screen last;
    screens.add(first.getClient(), test::Owners::make(fixture.engine()));
    screens.add(last.getClient(), test::Owners::make(fixture.engine()));
    fixture.engine().setRecoverable(true);

    fixture.engine().reportError("The map has no spawn point.");
    fixture.frames(2);
    EXPECT_FALSE(first.showing);
    ASSERT_TRUE(last.showing);
    EXPECT_EQ(last.message, "The map has no spawn point.");
    EXPECT_NE(last.report.find("The map has no spawn point."), std::string::npos) << last.report;
    EXPECT_TRUE(last.canGoBack);
    EXPECT_GT(last.updates, 0);
    EXPECT_GT(last.renders, 0);

    screens.perform(ErrorScreensClient::Action::Back);
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_FALSE(last.showing);
    EXPECT_EQ(last.hides, 1);
}

// A screen that leaves while it shows hands the error to the screen added before it, and a screen that fails leaves the error to the screen of the engine, with the failure in the log.
TEST_F(ErrorScreensTest, HandsTheErrorOnWhenTheScreenThatShowsItLeavesOrFails) {
    const ErrorScreensClient screens = getScreens();
    ASSERT_TRUE(screens.isPresent());
    Screen first;
    Screen last;
    screens.add(first.getClient(), test::Owners::make(fixture.engine()));
    const HaylenHandle lastHandle = screens.add(last.getClient(), test::Owners::make(fixture.engine()));

    fixture.engine().reportError("The save is damaged.");
    fixture.frames(1);
    ASSERT_TRUE(last.showing);

    screens.remove(lastHandle);
    EXPECT_FALSE(last.showing);
    ASSERT_TRUE(first.showing);
    EXPECT_EQ(first.message, "The save is damaged.");

    first.failing = true;
    fixture.frames(1);
    EXPECT_FALSE(first.showing);
    const int renders = first.renders;
    fixture.frames(1);
    EXPECT_EQ(first.renders, renders);
    EXPECT_NE(fixture.engine().getError(), nullptr);
}

TEST_F(ErrorScreensTest, RefusesTheActionsThatTheAppDoesNotOffer) {
    const ErrorScreensClient screens = getScreens();
    ASSERT_TRUE(screens.isPresent());
    EXPECT_EQ(resultOf([&screens] { screens.perform(ErrorScreensClient::Action::Restart); }), HAYLEN_RESULT_UNSUPPORTED);

    fixture.engine().reportError("The level did not load.");
    EXPECT_EQ(resultOf([&screens] { screens.perform(ErrorScreensClient::Action::Back); }), HAYLEN_RESULT_UNSUPPORTED);
    EXPECT_EQ(resultOf([&screens] { screens.perform(ErrorScreensClient::Action::Close); }), HAYLEN_RESULT_UNSUPPORTED);

    screens.perform(ErrorScreensClient::Action::Restart);
    EXPECT_TRUE(fixture.engine().isRestartRequested());
}

} // namespace haylen::core
