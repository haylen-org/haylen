#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <stdexcept>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// The passes of the views, which draw the mesh instances of some layers once more with a material of their own.
class RenderPasses3DTest : public ::testing::Test {
  protected:
    // An opaque box of layer 1, an opaque box of layer 2 and a blended box of layer 4, side by side.
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 1.0F, 6.0F};
        const Mesh3D box = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
        static_cast<void>(world->add({.mesh = box, .materials = {Material3D::create()}, .transform = placedAt(-2.0F), .layers = 1}));
        static_cast<void>(world->add({.mesh = box, .materials = {Material3D::create()}, .layers = 2}));
        static_cast<void>(world->add({.mesh = box, .materials = {Material3D::create({.alphaMode = Material3D::AlphaMode::Blend})}, .transform = placedAt(2.0F), .layers = 4}));
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<graphics3d::Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    [[nodiscard]] static math::Mat4 placedAt(float x) {
        return math::Mat4::compose({x, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    }

    [[nodiscard]] Renderer3D& getRenderer() {
        return fixture.engine().getService<graphics3d::Renderer3D>();
    }

    [[nodiscard]] const gpu::NullDevice::FrameRecord& getLastFrame() {
        return fixture.device().getGpu().getLastFrame();
    }

    // The instances that the draws of the frame that the device committed last drew.
    [[nodiscard]] int countInstances() {
        int instances = 0;
        for (const gpu::NullDevice::PassRecord& pass : getLastFrame().passes) {
            instances += pass.instances;
        }

        return instances;
    }

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// A pass draws every instance whose layers share a bit with its layers once more, a blocked pass draws nothing, and a pass that leaves draws nothing from the next frame on.
TEST_F(RenderPasses3DTest, DrawsTheInstancesOfItsLayersOnceMore) {
    fixture.frames(1);
    const int plain = countInstances();

    core::Connection shell = getRenderer().addPass("shell", {.material = Material3D::create(), .layers = 2});
    fixture.frames(1);
    EXPECT_EQ(countInstances(), plain + 1);

    shell.disconnect();
    shell = getRenderer().addPass("shell", {.material = Material3D::create(), .layers = 1 | 2});
    fixture.frames(1);
    EXPECT_EQ(countInstances(), plain + 2);

    shell.setBlocked(true);
    fixture.frames(1);
    EXPECT_EQ(countInstances(), plain);

    shell.setBlocked(false);
    shell.disconnect();
    fixture.frames(1);
    EXPECT_EQ(countInstances(), plain);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A pass that names tags draws only the submeshes whose material holds one of them.
TEST_F(RenderPasses3DTest, DrawsOnlyTheSubmeshesWhoseMaterialHoldsOneOfItsTags) {
    const Mesh3D box = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
    static_cast<void>(world->add({.mesh = box, .materials = {Material3D::create({.tags = {"water"}})}, .layers = 8}));
    fixture.frames(1);
    const int plain = countInstances();

    core::Connection foam = getRenderer().addPass("foam", {.material = Material3D::create(), .layers = 8, .tags = {"water"}});
    fixture.frames(1);
    EXPECT_EQ(countInstances(), plain + 1);

    foam.disconnect();
    foam = getRenderer().addPass("foam", {.material = Material3D::create(), .layers = 8, .tags = {"sand"}});
    fixture.frames(1);
    EXPECT_EQ(countInstances(), plain);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// In a camera that weighs its blended surfaces, a blended pass among the surfaces adds its draw to the sums and the revealage, while the same pass at the overlay draws once over every surface in the pass that lays the sums over the view in one draw.
TEST_F(RenderPasses3DTest, DrawsAtItsPointOfTheFrame) {
    camera.transparency = Camera3D::Transparency::Weighted;
    const Material3D glass = Material3D::create({.alphaMode = Material3D::AlphaMode::Blend});
    core::Connection pass = getRenderer().addPass("glow", {.material = glass, .layers = 2});
    fixture.frames(1);
    const gpu::NullDevice::FrameRecord& among = getLastFrame();
    ASSERT_GE(among.passes.size(), 4U);
    EXPECT_EQ(among.passes[0].draws, 2);
    EXPECT_EQ(among.passes[1].draws, 2);
    EXPECT_EQ(among.passes[2].draws, 2);
    EXPECT_EQ(among.passes[3].draws, 1);

    pass.disconnect();
    pass = getRenderer().addPass("glow", {.material = glass, .point = Renderer3D::PassOptions::Point::Overlay, .layers = 2});
    fixture.frames(1);
    const gpu::NullDevice::FrameRecord& over = getLastFrame();
    ASSERT_GE(over.passes.size(), 4U);
    EXPECT_EQ(over.passes[0].draws, 2);
    EXPECT_EQ(over.passes[1].draws, 1);
    EXPECT_EQ(over.passes[2].draws, 1);
    EXPECT_EQ(over.passes[3].draws, 2);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A pass needs a name, a material, a layer and tags with names, and a name that a connected pass holds is refused.
TEST_F(RenderPasses3DTest, RefusesAPassWithoutWhatItDraws) {
    EXPECT_THROW(static_cast<void>(getRenderer().addPass("", {.material = Material3D::create(), .layers = 1})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(getRenderer().addPass("shell", {.layers = 1})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(getRenderer().addPass("shell", {.material = Material3D::create()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(getRenderer().addPass("shell", {.material = Material3D::create(), .layers = 1, .tags = {""}})), std::invalid_argument);

    const core::Connection shell = getRenderer().addPass("shell", {.material = Material3D::create(), .layers = 1});
    EXPECT_THROW(static_cast<void>(getRenderer().addPass("shell", {.material = Material3D::create(), .layers = 2})), std::invalid_argument);
}

// A frame that draws the passes of the frame before allocates no more than a frame without passes.
TEST_F(RenderPasses3DTest, AllocatesNothingForThePassesOfTheFrameBefore) {
    // clang-format off
    const auto measure = [this] {
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t plain = measure();

    const core::Connection shell = getRenderer().addPass("shell", {.material = Material3D::create(), .layers = 1 | 2 | 4});
    const core::Connection glow = getRenderer().addPass("glow", {.material = Material3D::create({.overlay = true}), .point = Renderer3D::PassOptions::Point::Overlay, .layers = 4});
    const std::size_t passed = measure();
    EXPECT_EQ(passed, plain);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

} // namespace haylen::graphics3d
