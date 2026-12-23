#include <gtest/gtest.h>

#include <cstddef>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/ColorLook3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/PostSettings3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// The stylized effects of 3D views, which draw through a shader package of the engine, in the post chain of a camera on the null device, which checks every pass, binding and uniform block.
class ShaderEffect3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 1.0F, 4.0F};
        static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({})), .materials = {Material3D::create()}}));
    }

    void drawEachFrame(std::function<void(core::Engine&)> draw) {
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>(std::move(draw)));
    }

    void renderWorldEachFrame() {
        drawEachFrame([this](core::Engine& engine) { engine.getService<Renderer3D>().render(world, camera); });
    }

    // Every stylized effect that the renderer offers, with a look for the color look, which changes nothing without one.
    [[nodiscard]] static std::vector<Camera3D::PostEffect> getEffects() {
        return {{"edgeLines"}, {"eyeDome"}, {"afterimage"}, {"mirror"}, {"pixelation"}, {"blur"}, {.name = "colorLook", .settings = PostSettings3D::of(ColorLook3D::Options{.look = ColorLook3D::Look::Sepia})}, {"posterize"}, {"halftone"}, {"ascii"}, {"glitch"}, {"crt"}};
    }

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// Each effect that a camera names draws in the frame, alone and with all the others after it, with the values and the images that its shader declares.
TEST_F(ShaderEffect3DTest, DrawsEveryStylizedEffectOfTheEngine) {
    renderWorldEachFrame();
    fixture.frames(2);
    const std::size_t plain = fixture.device().getGpu().getLastFrame().passes.size();
    for (const Camera3D::PostEffect& effect : getEffects()) {
        SCOPED_TRACE(effect.name);
        camera.post.effects = {effect};
        fixture.frames(2);
        ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
        EXPECT_GT(fixture.device().getGpu().getLastFrame().passes.size(), plain);
    }

    camera.post.effects = getEffects();
    fixture.frames(2);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_GT(fixture.device().getGpu().getLastFrame().passes.size(), plain + getEffects().size());
}

// A frame that runs every effect of the frame before allocates nothing more than an empty frame.
TEST_F(ShaderEffect3DTest, DrawsTheEffectsOfAFrameThatRepeatsWithoutAllocating) {
    camera.post.effects = getEffects();
    // clang-format off
    const auto measure = [this](std::function<void(core::Engine&)> draw) {
        drawEachFrame(std::move(draw));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t empty = measure([](core::Engine&) {});
    const std::size_t drawn = measure([this](core::Engine& engine) { engine.getService<Renderer3D>().render(world, camera); });
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(drawn, empty);
}

// An app that draws only when something changes keeps drawing while an outline pulses, and rests while the person asks the system for less motion, which holds the pulse still.
TEST_F(ShaderEffect3DTest, KeepsDrawingWhileAnOutlinePulses) {
    static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({})), .materials = {Material3D::create()}, .outline = RenderWorld3D::Outline{.pulse = 1.0F}}));
    renderWorldEachFrame();
    fixture.frames(5);
    EXPECT_TRUE(fixture.engine().getService<Renderer3D>().isSettling());

    fixture.device().setAccessibilitySettings({.reducedMotion = true});
    fixture.frames(5);
    EXPECT_FALSE(fixture.engine().getService<Renderer3D>().isSettling());
}

} // namespace haylen::graphics3d
