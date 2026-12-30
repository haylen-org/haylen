#include <gtest/gtest.h>

#include "runtime/ControllerRoute.hpp"

namespace haylen::platform {

// A press that opens a screen under the root of the app wants the other side while its button is still down, and so does the press that goes back.
TEST(ControllerRouteTest, ChangesTheSideOnlyOnceEveryButtonIsUp) {
    ControllerRoute route;
    route.follow(ControllerRoute::Side::System, false);
    EXPECT_EQ(route.getSide(), ControllerRoute::Side::System);

    route.follow(ControllerRoute::Side::App, true);
    EXPECT_EQ(route.getSide(), ControllerRoute::Side::System);
    route.follow(ControllerRoute::Side::App, false);
    EXPECT_EQ(route.getSide(), ControllerRoute::Side::App);

    route.follow(ControllerRoute::Side::Keyboard, true);
    EXPECT_EQ(route.getSide(), ControllerRoute::Side::App);
    route.follow(ControllerRoute::Side::Keyboard, false);
    EXPECT_EQ(route.getSide(), ControllerRoute::Side::Keyboard);
}

// The keyboard of the Apple TV takes about half a second to leave, and UIKit gives it every press until then, so the app takes them itself at the root of an app too, besides the one that goes to the Home screen.
TEST(ControllerRouteTest, TakesThePressesWhileTheKeyboardLeaves) {
    ControllerRoute route;
    EXPECT_TRUE(route.takesPress(true, false, false));
    for (const ControllerRoute::Side side : {ControllerRoute::Side::System, ControllerRoute::Side::Keyboard}) {
        route.follow(side, false);
        EXPECT_FALSE(route.takesPress(false, false, true));
        EXPECT_TRUE(route.takesPress(false, true, true));
        EXPECT_FALSE(route.takesPress(true, true, true));
        EXPECT_TRUE(route.takesPress(true, true, false));
    }
}

} // namespace haylen::platform
