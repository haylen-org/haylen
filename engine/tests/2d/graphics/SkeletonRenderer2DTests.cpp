#include <gtest/gtest.h>

#include <memory>

#include "haylen/2d/animation/ClipPlayer2D.hpp"
#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SkeletonRenderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/SkeletonFiles.hpp"

namespace haylen::graphics2d {

class SkeletonRenderer2DTest : public ::testing::Test {};

TEST_F(SkeletonRenderer2DTest, MeasuresTheRegionsAndDeformedMeshesOfThePose) {
    test::EngineFixture fixture;
    const std::shared_ptr<animation2d::Skeleton2D> skeleton = test::SkeletonFiles::load(fixture.engine().getGraphics());
    animation2d::Pose2D pose(skeleton);
    SkeletonRenderer2D renderer;
    const math::Rect2D before = renderer.getBounds(pose);
    const animation2d::ClipPlayer2D player(skeleton, "flap", {.time = 1.0F});
    player.sample(pose, 1.0F);
    pose.computeWorldTransforms();
    const math::Rect2D after = renderer.getBounds(pose);

    // The cape grows to the right by its deform, and the fist went away at half time.
    EXPECT_GE(after.getRight(), before.getRight());
}

TEST_F(SkeletonRenderer2DTest, DrawsNeighbouringSlotsOfOneBlendModeAsOneMesh) {
    test::EngineFixture fixture;
    animation2d::Pose2D pose(test::SkeletonFiles::load(fixture.engine().getGraphics()));
    pose.setSkin("sword");
    pose.setAttachment("hand", "fist");
    SkeletonRenderer2D renderer;

    // The body, the cape and the fist draw as one mesh of 4, 4 and 4 vertices.
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&pose, &renderer](core::Engine& engine) {
        Renderer2D& renderer2d = engine.getService<graphics2d::Graphics2DPlugin>().getRenderer();
        renderer2d.beginScreen();
        pose.computeWorldTransforms();
        renderer.draw(renderer2d, pose);
    });
    // clang-format on
    EXPECT_EQ(stats.drawCalls, 1U);
    EXPECT_EQ(stats.vertices, 12U);
    EXPECT_EQ(stats.indices, 18U);
}

} // namespace haylen::graphics2d
