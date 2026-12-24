#include <gtest/gtest.h>

#include <functional>
#include <limits>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/viewport/ScalingPolicy.hpp"
#include "haylen/viewport/ViewportClient.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::viewport {

// The viewport that plugins of every language read and change through `haylen.viewport.Viewport`, which maps the design space onto the window of the app.
class ViewportServiceTest : public ::testing::Test {
  protected:
    [[nodiscard]] static ViewportClient findViewport(const core::Engine& engine) {
        return ViewportClient(engine.findObject(core::Names::intern(ViewportClient::kName)));
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }
};

// A change of the scaling or the design size maps the viewport again at once, so the next read sees it without a frame.
TEST_F(ViewportServiceTest, MapsTheDesignOfTheAppAndChangesItAtOnce) {
    test::EngineFixture fixture;
    const ViewportClient viewport = findViewport(fixture.engine());
    ASSERT_TRUE(viewport.isPresent());
    fixture.device().resize({1920.0F, 1200.0F});
    fixture.frames(1);
    EXPECT_EQ(viewport.getMapping().framebufferSize, (math::Vec2{1920.0F, 1200.0F}));
    EXPECT_EQ(viewport.getMapping().scaling, ScalingPolicy::Expand);

    viewport.setScaling(ScalingPolicy::Fit);
    EXPECT_EQ(viewport.getMapping().scaling, ScalingPolicy::Fit);
    EXPECT_EQ(viewport.getMapping().pixelRect, (math::Rect2D{0.0F, 60.0F, 1920.0F, 1080.0F}));

    viewport.setDesignSize({960.0F, 540.0F});
    EXPECT_EQ(viewport.getMapping().designSize, (math::Vec2{960.0F, 540.0F}));
    EXPECT_EQ(viewport.toFramebuffer({480.0F, 270.0F}), (math::Vec2{960.0F, 600.0F}));
    EXPECT_EQ(viewport.toDesign({960.0F, 600.0F}), (math::Vec2{480.0F, 270.0F}));
    EXPECT_EQ(resultOf([&] { viewport.setDesignSize({0.0F, 540.0F}); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { viewport.setDesignSize({std::numeric_limits<float>::infinity(), 540.0F}); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(viewport.getMapping().designSize, (math::Vec2{960.0F, 540.0F}));
}

} // namespace haylen::viewport
