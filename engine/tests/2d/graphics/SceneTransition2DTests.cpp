#include <gtest/gtest.h>

#include <memory>
#include <set>
#include <string_view>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SceneTransition2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/scenes/Direction.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

// Renders one frame of a transition between two images and returns how many sprites it drew.
class SceneTransition2DTest : public ::testing::Test {
  protected:
    SceneTransition2DTest() : outgoing(fixture.engine().getGraphics().createRenderTarget(64, 36)), incoming(fixture.engine().getGraphics().createRenderTarget(64, 36)) {}

    [[nodiscard]] std::size_t spritesAt(SceneTransition2D::Kind kind, float progress) {
        SceneTransition2D transition(kind, {});
        const core::TransitionEffect::Frames frames{.outgoing = outgoing, .incoming = incoming};
        return test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) { transition.render(engine, frames, progress); }).sprites;
    }

    test::EngineFixture fixture;
    graphics::RenderTarget outgoing;
    graphics::RenderTarget incoming;
};

// An image that shrinks to nothing or grows from nothing draws nothing at that end, instead of the whole image at its own size.
TEST_F(SceneTransition2DTest, DrawsNothingOfAnImageWithNoSizeLeft) {
    EXPECT_EQ(spritesAt(SceneTransition2D::Kind::OutIn, 1.0F), 1U);
    EXPECT_EQ(spritesAt(SceneTransition2D::Kind::OutIn, 0.5F), 2U);
    EXPECT_EQ(spritesAt(SceneTransition2D::Kind::InOut, 0.0F), 1U);
    EXPECT_EQ(spritesAt(SceneTransition2D::Kind::InOut, 0.5F), 2U);
}

// The 2D graphics plugin offers every kind to the scene manager under its own name, which the scene manager gives back while the plugin runs.
TEST_F(SceneTransition2DTest, OffersEveryKindToTheSceneManagerByItsName) {
    std::set<SceneTransition2D::Kind> kinds;
    for (const auto& [name, kind] : core::EnumNames<SceneTransition2D::Kind>::kNames) {
        kinds.insert(kind);
        const std::shared_ptr<core::TransitionEffect> effect = fixture.engine().getService<core::SceneManager>().makeEffect(name, {.direction = scenes::Direction::Up});
        ASSERT_NE(effect, nullptr) << name;
        EXPECT_NE(dynamic_cast<SceneTransition2D*>(effect.get()), nullptr) << name;
    }

    EXPECT_EQ(kinds.size(), core::EnumNames<SceneTransition2D::Kind>::kNames.size());
    EXPECT_EQ(static_cast<int>(*kinds.rbegin()), static_cast<int>(SceneTransition2D::Kind::Pixelate));
    EXPECT_EQ(fixture.engine().getService<core::SceneManager>().makeEffect("swirl", {}), nullptr);
}

} // namespace haylen::graphics2d
