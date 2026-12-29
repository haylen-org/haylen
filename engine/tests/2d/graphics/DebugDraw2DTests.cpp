#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/DebugDraw2D.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

// The debug drawing of a canvas, whose functions no failure of the renderer leaves.
class DebugDraw2DTest : public ::testing::Test {
  protected:
    test::EngineFixture fixture;

    // Draws a line and a label in the draw order, and returns how many draw calls they took.
    [[nodiscard]] std::size_t draw(const DrawOrder2D& order) {
        // clang-format off
        return test::FrameRenderer::renderOnce(fixture, [&order](core::Engine& engine) {
            auto& renderer = engine.getService<Renderer2D>();
            renderer.beginWorld(Camera2D{});
            DebugDraw2D drawing(renderer, *engine.getService<text::FontLibrary>().getDefaultFamily(), order);
            const debug::DebugDrawClient target = drawing.getClient();
            target.drawLine({0.0F, 0.0F, 0.0F}, {10.0F, 0.0F, 0.0F}, 1.0F, math::Color::white());
            target.drawText({0.0F, 0.0F, 0.0F}, "Hit", 16.0F, math::Color::white());
        }).drawCalls;
        // clang-format on
    }
};

TEST_F(DebugDraw2DTest, NeedsAnOpenCanvas) {
    core::Engine& engine = fixture.engine();
    EXPECT_THROW(DebugDraw2D(engine.getService<Renderer2D>(), *engine.getService<text::FontLibrary>().getDefaultFamily(), {}), std::logic_error);
}

TEST_F(DebugDraw2DTest, LeavesOutWhatTheRendererRefuses) {
    EXPECT_GT(draw({}), 0U);
    EXPECT_EQ(draw({.specular = -1.0F}), 0U);
}

} // namespace haylen::graphics2d
