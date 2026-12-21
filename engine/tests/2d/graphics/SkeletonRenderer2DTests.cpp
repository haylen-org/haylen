#include <gtest/gtest.h>

#include <memory>

#include "haylen/2d/animation/Skeleton.hpp"
#include "haylen/2d/animation/SkeletonData.hpp"
#include "haylen/2d/animation/SpriteAtlas.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SkeletonRenderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/SkeletonFiles.hpp"

namespace haylen::graphics2d {

class SkeletonRenderer2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::shared_ptr<animation2d::SkeletonData> makeData(test::EngineFixture& fixture) {
        auto atlas = std::make_shared<animation2d::SpriteAtlas>(animation2d::SpriteAtlas::parse(nlohmann::ordered_json::parse(test::SkeletonFiles::kAtlas), fixture.engine().getGraphics().createTexture(graphics::Image(64, 96))));
        return std::make_shared<animation2d::SkeletonData>(animation2d::SkeletonData::parse(core::Json::parse(test::SkeletonFiles::kSkeleton), "hero.skeleton", atlas));
    }
};

TEST_F(SkeletonRenderer2DTest, MeasuresTheRegionsAndDeformedMeshesOfThePose) {
    test::EngineFixture fixture;
    animation2d::Skeleton skeleton(makeData(fixture));
    SkeletonRenderer2D renderer;
    const math::Rect2D before = renderer.getBounds(skeleton);
    skeleton.play("flap", {.track = 0, .loop = false});
    skeleton.update(1.0F);
    const math::Rect2D after = renderer.getBounds(skeleton);

    // The cape grows to the right by its deform, and the fist went away at half time.
    EXPECT_GE(after.getRight(), before.getRight());
}

TEST_F(SkeletonRenderer2DTest, DrawsNeighbouringSlotsOfOneBlendModeAsOneMesh) {
    test::EngineFixture fixture;
    animation2d::Skeleton skeleton(makeData(fixture));
    skeleton.setSkin("sword");
    skeleton.setAttachment("hand", "fist");
    SkeletonRenderer2D renderer;

    // The body, the cape and the fist draw as one mesh of 4, 4 and 4 vertices.
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&skeleton, &renderer](core::Engine& engine) {
        Renderer2D& renderer2d = engine.getService<graphics2d::Graphics2DPlugin>().getRenderer();
        renderer2d.beginScreen();
        skeleton.pose();
        renderer.draw(renderer2d, skeleton);
    });
    // clang-format on
    EXPECT_EQ(stats.drawCalls, 1U);
    EXPECT_EQ(stats.vertices, 12U);
    EXPECT_EQ(stats.indices, 18U);
}

} // namespace haylen::graphics2d
