#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/math/Quat.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// The debug drawings of the views of 3D: the lines and shapes of `DebugDraw3D` and the drawers that the renderer hands the drawing of each view while their drawing is on.
class DebugDraw3DTest : public ::testing::Test {
  protected:
    static constexpr std::string_view kDrawing = "test3d";

    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 1.0F, 6.0F};
        const Mesh3D box = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
        static_cast<void>(world->add({.mesh = box, .materials = {Material3D::create()}}));
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<graphics3d::Graphics3DPlugin>().getRenderer().render(world, camera);
        }));
        // clang-format on
    }

    [[nodiscard]] Renderer3D& getRenderer() {
        return fixture.engine().getService<graphics3d::Graphics3DPlugin>().getRenderer();
    }

    void setDrawing(bool enabled) {
        fixture.engine().getService<debug::DebugPlugin>().setDrawing(kDrawing, enabled);
    }

    // The instances that the draws of the frame that the device committed last drew.
    [[nodiscard]] int countInstances() {
        int instances = 0;
        for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            instances += pass.instances;
        }

        return instances;
    }

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// Every shape draws as a known count of lines, the drawing of the contract takes the state of the depth test, and a line with an end that is not finite draws nothing.
TEST_F(DebugDraw3DTest, DrawsItsShapesAsLines) {
    DebugDraw3D draw;
    draw.begin(math::Vec3::right(), math::Vec3::up());
    draw.drawBox(math::Box3D{{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}}, math::Color::white(), {});
    EXPECT_EQ(draw.getLines().size(), 12U);

    draw.begin(math::Vec3::right(), math::Vec3::up());
    draw.drawSphere({}, 1.0F, math::Color::white(), {});
    EXPECT_EQ(draw.getLines().size(), 3U * DebugDraw3D::kCircleLines);

    draw.begin(math::Vec3::right(), math::Vec3::up());
    draw.drawCapsule({}, {0.0F, 2.0F, 0.0F}, 0.5F, math::Color::white(), {});
    EXPECT_EQ(draw.getLines().size(), 2U * DebugDraw3D::kCircleLines + 4U + 4U * DebugDraw3D::kCircleLines / 2U);

    draw.begin(math::Vec3::right(), math::Vec3::up());
    draw.drawArrow({}, {0.0F, 0.0F, -3.0F}, math::Color::white(), {});
    EXPECT_EQ(draw.getLines().size(), 5U);

    draw.begin(math::Vec3::right(), math::Vec3::up());
    draw.getClient().drawText({}, "Spawn", 12.0F, math::Color::white());
    draw.getClient().drawText({}, "", 12.0F, math::Color::white());
    ASSERT_EQ(draw.getLabels().size(), 1U);
    EXPECT_EQ(draw.getText(draw.getLabels()[0]), "Spawn");

    draw.begin(math::Vec3::right(), math::Vec3::up());
    EXPECT_TRUE(draw.getLabels().empty());
    draw.getClient().setDepthTest(false);
    draw.getClient().drawLine({}, {1.0F, 0.0F, 0.0F}, 3.0F, math::Color::white());
    draw.drawLine({}, {std::numeric_limits<float>::infinity(), 0.0F, 0.0F}, math::Color::white(), {});
    ASSERT_EQ(draw.getLines().size(), 1U);
    EXPECT_FALSE(draw.getLines()[0].style.depthTest);
    EXPECT_FLOAT_EQ(draw.getLines()[0].style.thickness, 3.0F);
}

// A drawer draws its lines as instances of one draw over its view while its drawing is on, and nothing once the drawing is off, its connection blocked or disconnected, or its owner ended.
TEST_F(DebugDraw3DTest, DrawsTheLinesOfItsDrawersWhileTheirDrawingIsOn) {
    fixture.frames(1);
    const int plain = countInstances();

    core::LifetimeSource owner;
    int calls = 0;
    // clang-format off
    core::Connection drawer = getRenderer().addDebugDrawer(std::string(kDrawing), [&calls](DebugDraw3D& draw) {
        ++calls;
        draw.drawBox(math::Box3D{{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}}, math::Color::white(), {.depthTest = false});
    }, owner.getLifetime());
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(calls, 0);
    EXPECT_EQ(countInstances(), plain);

    setDrawing(true);
    fixture.frames(1);
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(countInstances(), plain + 12);

    drawer.setBlocked(true);
    fixture.frames(1);
    EXPECT_EQ(countInstances(), plain);

    drawer.setBlocked(false);
    owner.end();
    fixture.frames(1);
    EXPECT_FALSE(drawer.isConnected());
    EXPECT_EQ(countInstances(), plain);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A label that the camera sees draws over the screen in the overlay of the debug plugin, and a label behind the camera draws nothing.
TEST_F(DebugDraw3DTest, DrawsTheLabelsThatTheCameraSeesOverTheScreen) {
    fixture.frames(1);
    const int plain = countInstances();

    math::Vec3 anchor{0.0F, 1.0F, 0.0F};
    // clang-format off
    const core::Connection drawer = getRenderer().addDebugDrawer(std::string(kDrawing), [&anchor](DebugDraw3D& draw) {
        draw.drawText(anchor, "Crate", 14.0F, math::Color::white());
    });
    // clang-format on
    setDrawing(true);
    fixture.frames(1);
    EXPECT_GT(countInstances(), plain);

    anchor = {0.0F, 1.0F, 20.0F};
    fixture.frames(1);
    EXPECT_EQ(countInstances(), plain);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// The debug plugin knows the drawing of a drawer of 3D by its name, so its key turns it on with the drawings of 2D.
TEST_F(DebugDraw3DTest, JoinsTheDrawingsOfTheDebugPlugin) {
    const core::Connection drawer = getRenderer().addDebugDrawer(std::string(kDrawing), [](DebugDraw3D&) {});
    debug::DebugPlugin& plugin = fixture.engine().getService<debug::DebugPlugin>();
    std::vector<std::string> names;
    plugin.readDrawingNames(names);
    EXPECT_NE(std::ranges::find(names, kDrawing), names.end());

    plugin.toggleDrawings();
    EXPECT_TRUE(plugin.isDrawing(kDrawing));
    EXPECT_THROW(static_cast<void>(getRenderer().addDebugDrawer("", [](DebugDraw3D&) {})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(getRenderer().addDebugDrawer("empty", {})), std::invalid_argument);
}

// A frame that draws the lines and labels of the frame before allocates no more than a frame without them.
TEST_F(DebugDraw3DTest, AllocatesNothingForTheLinesOfTheFrameBefore) {
    // clang-format off
    const auto measure = [this] {
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t plain = measure();

    // clang-format off
    const core::Connection drawer = getRenderer().addDebugDrawer(std::string(kDrawing), [](DebugDraw3D& draw) {
        draw.drawSphere({}, 1.0F, math::Color::white(), {});
        draw.drawArrow({}, {0.0F, 2.0F, 0.0F}, math::Color::white(), {.thickness = 4.0F, .depthTest = false});
        draw.drawText({0.0F, 1.0F, 0.0F}, "Crate", 14.0F, math::Color::white());
    });
    // clang-format on
    setDrawing(true);
    const std::size_t drawn = measure();
    EXPECT_EQ(drawn, plain);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

} // namespace haylen::graphics3d
