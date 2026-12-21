#include <gtest/gtest.h>

#include <atomic>
#include <thread>

#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "platform/NativeOverlays.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::platform {

// The views reserve edges in the units of the window, which the engine reads in framebuffer pixels at the scale of the window.
TEST(NativeOverlaysTest, KeepsTheLargestReservationOfEveryEdge) {
    NativeOverlays views{[]() noexcept { return 2.0F; }};
    EXPECT_EQ(views.getReservedInsets(), haylen::math::Insets{});
    views.reserveInsets("banner", {.bottom = 100.0F});
    views.reserveInsets("toolbar", {.left = 30.0F, .top = 20.0F, .bottom = 60.0F});
    views.reserveInsets("rail", {.right = -40.0F});
    EXPECT_EQ(views.getReservedInsets(), (haylen::math::Insets{.left = 60.0F, .top = 40.0F, .bottom = 200.0F}));

    // A view reserves again under its key, and releasing it frees its edges.
    views.reserveInsets("banner", {.bottom = 50.0F});
    EXPECT_EQ(views.getReservedInsets().bottom, 120.0F);
    views.releaseInsets("toolbar");
    views.releaseInsets("missing");
    EXPECT_EQ(views.getReservedInsets(), (haylen::math::Insets{.bottom = 100.0F}));
}

TEST(NativeOverlaysTest, CountsNestedCovers) {
    NativeOverlays views{[]() noexcept { return 1.0F; }};
    EXPECT_FALSE(views.isAppCovered());
    views.coverApp();
    views.coverApp();
    views.uncoverApp();
    EXPECT_TRUE(views.isAppCovered());
    views.uncoverApp();
    EXPECT_FALSE(views.isAppCovered());

    // An uncover without a cover is logged and never lets a later cover end early.
    views.uncoverApp();
    views.coverApp();
    EXPECT_TRUE(views.isAppCovered());
}

TEST(NativeOverlaysTest, TakesReservationsAndCoversFromOtherThreads) {
    test::EngineFixture fixture;
    NativeOverlays& views = fixture.device().getNativeOverlays();
    std::atomic<bool> done = false;
    // clang-format off
    std::jthread native([&views, &done] {
        for (int index = 0; index < 300; ++index) {
            views.reserveInsets("banner", {.bottom = static_cast<float>(index % 3) * 50.0F});
            views.coverApp();
            views.uncoverApp();
        }

        views.releaseInsets("banner");
        done.store(true);
    });
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&done] { return done.load(); })) << "The native thread never finished.";
    native.join();
    fixture.frames(1);
    EXPECT_FALSE(fixture.engine().isAppCovered());
    EXPECT_EQ(fixture.engine().getReservedInsets(), haylen::math::Insets{});
    EXPECT_EQ(fixture.engine().getService<graphics::Viewport>().getSafeRect(), (haylen::math::Rect2D{0.0F, 0.0F, 1920.0F, 1080.0F}));
}

} // namespace haylen::platform
