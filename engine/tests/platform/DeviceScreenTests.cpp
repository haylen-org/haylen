#include <gtest/gtest.h>

#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Ambient.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "haylen/platform/DeviceScreenClient.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/ContractScreen.hpp"
#include "platform/DeviceScreenService.hpp"

namespace haylen::platform {

class DeviceScreenTest : public ::testing::Test {
  protected:
    // A foldable phone held as a book, whose camera cuts into the top of the screen and whose screen dims in an ambient mode that can burn in, which records what the app asks of its screen.
    struct Phone {
        Orientation locked = Orientation::Any;
        Window::StatusBar statusBar = Window::StatusBar::Hidden;
        bool navigationBarVisible = false;
        Window::SystemGestures gestures = Window::SystemGestures::System;

        [[nodiscard]] DeviceScreenService::Functions describe() {
            // clang-format off
            return {
                .safeArea = [] { return math::Insets{.left = 0.0F, .top = 96.0F, .right = 0.0F, .bottom = 48.0F}; },
                .orientation = [] { return Orientation::Portrait; },
                .lockOrientation = [this](Orientation value, const std::function<void(SystemAnswer answer)>& callback) { locked = value; callback({.state = SystemAnswer::State::Granted}); },
                .statusBar = [this](Window::StatusBar value) { statusBar = value; },
                .statusBarHeight = [] { return 72.0F; },
                .navigationBar = [this](bool visible) { navigationBarVisible = visible; },
                .systemGestures = [this](Window::SystemGestures value) { gestures = value; },
                .fold = [] { return std::optional<Fold>(Fold{.bounds = {1080.0F, 0.0F, 0.0F, 2400.0F}, .axis = Fold::Axis::Vertical, .state = Fold::State::HalfOpened, .separating = true}); },
                .cutouts = [](std::vector<math::Rect2D>& cutouts) { cutouts.assign({{500.0F, 0.0F, 80.0F, 80.0F}, {1600.0F, 0.0F, 80.0F, 80.0F}}); },
                .round = [] { return false; },
                .ambient = [] { return Ambient{.active = true, .burnInProtection = true}; }};
            // clang-format on
        }
    };
};

TEST_F(DeviceScreenTest, HandsWhatTheScreenHoldsThroughTheContract) {
    Phone phone;
    DeviceScreenService service(phone.describe());
    const DeviceScreenClient client = service.getClient();
    std::vector<math::Rect2D> cutouts;

    ContractScreen::read(client.getCutouts(), cutouts);

    EXPECT_EQ(ContractScreen::read(client.getSafeAreaInsets()), (math::Insets{.left = 0.0F, .top = 96.0F, .right = 0.0F, .bottom = 48.0F}));
    EXPECT_EQ(ContractScreen::read(client.getOrientation()), Orientation::Portrait);
    EXPECT_EQ(client.getStatusBarHeight(), 72.0F);
    EXPECT_EQ(ContractScreen::read(client.getFold()), (Fold{.bounds = {1080.0F, 0.0F, 0.0F, 2400.0F}, .axis = Fold::Axis::Vertical, .state = Fold::State::HalfOpened, .separating = true}));
    EXPECT_EQ(cutouts, (std::vector<math::Rect2D>{{500.0F, 0.0F, 80.0F, 80.0F}, {1600.0F, 0.0F, 80.0F, 80.0F}}));
    EXPECT_EQ(ContractScreen::read(client.getAmbient()), (Ambient{.active = true, .burnInProtection = true}));
}

TEST_F(DeviceScreenTest, HandsWhatTheAppAsksOfTheScreenThroughTheContract) {
    Phone phone;
    DeviceScreenService service(phone.describe());
    const DeviceScreenClient client = service.getClient();
    std::optional<SystemAnswer> answer;

    client.setStatusBar(ContractScreen::write(Window::StatusBar::Dark));
    client.setNavigationBarVisible(true);
    client.setSystemGestures(ContractScreen::write(Window::SystemGestures::Deferred));
    client.lockOrientation(ContractScreen::write(Orientation::Landscape), ContractAnswers::make([&answer](SystemAnswer value) { answer = std::move(value); }));

    EXPECT_EQ(phone.statusBar, Window::StatusBar::Dark);
    EXPECT_TRUE(phone.navigationBarVisible);
    EXPECT_EQ(phone.gestures, Window::SystemGestures::Deferred);
    EXPECT_EQ(phone.locked, Orientation::Landscape);
    ASSERT_TRUE(answer);
    EXPECT_EQ(answer->state, SystemAnswer::State::Granted);
}

// A platform without the service has a rectangular landscape screen that is safe everywhere, without a status bar, a fold, cutouts or an ambient mode.
TEST_F(DeviceScreenTest, AnswersForAScreenThatThePlatformLacks) {
    const DeviceScreenClient client;
    std::vector<math::Rect2D> cutouts{{1.0F, 1.0F, 1.0F, 1.0F}};

    ContractScreen::read(client.getCutouts(), cutouts);

    EXPECT_FALSE(client.isPresent());
    EXPECT_EQ(ContractScreen::read(client.getSafeAreaInsets()), math::Insets{});
    EXPECT_EQ(ContractScreen::read(client.getOrientation()), Orientation::Landscape);
    EXPECT_EQ(client.getStatusBarHeight(), 0.0F);
    EXPECT_FALSE(ContractScreen::read(client.getFold()));
    EXPECT_TRUE(cutouts.empty());
    EXPECT_FALSE(client.isRound());
    EXPECT_EQ(ContractScreen::read(client.getAmbient()), Ambient{});
}

} // namespace haylen::platform
