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

} // namespace haylen::platform
