#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "MarkersPlugin.h"
#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/DebugShapes3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/spatial/Octree3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/platform/Window.hpp"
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
            engine.getService<graphics3d::Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    [[nodiscard]] Renderer3D& getRenderer() {
        return fixture.engine().getService<graphics3d::Renderer3D>();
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

    // The box that holds the ends of every line of a drawing.
    [[nodiscard]] static math::Box3D measure(const DebugDraw3D& draw) {
        const math::Vec3 first = draw.getLines().front().from;
        math::Box3D box{first, first};
        for (const DebugDraw3D::Line& line : draw.getLines()) {
            box = box.merged({line.from, line.from}).merged({line.to, line.to});
        }

        return box;
    }

    static void expectBox(const math::Box3D& box, math::Vec3 low, math::Vec3 high) {
        EXPECT_TRUE(math::Vec3::approximately(box.min, low, 0.001F)) << box.min.x << ' ' << box.min.y << ' ' << box.min.z;
        EXPECT_TRUE(math::Vec3::approximately(box.max, high, 0.001F)) << box.max.x << ' ' << box.max.y << ' ' << box.max.z;
    }

    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-markers", .entry = &haylen_plugin_c_markers}}}};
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

// A plugin of any language draws into the views through `haylen.debug.Drawings`, such as the square that a plugin of C outlines while its drawing is on.
TEST_F(DebugDraw3DTest, DrawsTheOutlineOfAPluginWhileItsDrawingIsOn) {
    fixture.frames(1);
    const int plain = countInstances();

    fixture.engine().getService<debug::DebugPlugin>().setDrawing("goals", true);
    fixture.frames(1);
    EXPECT_EQ(countInstances(), plain + 4);

    fixture.engine().getService<debug::DebugPlugin>().setDrawing("goals", false);
    fixture.frames(1);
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

// The lines that code draws between frames show with no debug drawing on, those without a duration in one frame and the others until their seconds are over. They test no depth, for which a view draws its surfaces once more.
TEST_F(DebugDraw3DTest, KeepsTheLinesOfCodeForTheirDuration) {
    fixture.frames(1);
    const int plain = countInstances();

    DebugDraw3D& draw = getRenderer().getDebugDraw();
    draw.drawLine({}, {1.0F, 0.0F, 0.0F}, math::Color::white(), {.depthTest = false});
    draw.drawLine({}, {0.0F, 1.0F, 0.0F}, math::Color::white(), {.depthTest = false, .duration = 0.25F});
    fixture.frames(1, 0.1);
    EXPECT_EQ(countInstances(), plain + 2);

    fixture.frames(1, 0.1);
    EXPECT_EQ(countInstances(), plain + 1);

    fixture.frames(2, 0.1);
    EXPECT_EQ(countInstances(), plain);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A line that stays draws no frame of an app that redraws on change until it ends, whose frame draws without it, and leaves the views settled.
TEST_F(DebugDraw3DTest, AsksForAFrameOnlyWhenAKeptLineEnds) {
    core::Engine& engine = fixture.engine();
    engine.setRedraw(platform::Window::Redraw::OnChange);
    DebugDraw3D& draw = getRenderer().getDebugDraw();
    draw.drawLine({}, {1.0F, 0.0F, 0.0F}, math::Color::white(), {.duration = 2.0F});
    fixture.frames(10, 0.1);
    const std::uint64_t drawn = engine.getFrames().getMarker().drawn;
    fixture.frames(5, 0.1);
    EXPECT_FALSE(getRenderer().isSettling());
    EXPECT_EQ(engine.getFrames().getMarker().drawn, drawn);
    EXPECT_EQ(draw.getLines().size(), 1U);

    fixture.frames(10, 0.1);
    EXPECT_GT(engine.getFrames().getMarker().drawn, drawn);
    EXPECT_TRUE(draw.getLines().empty());
}

// The lines of an object lie where the object is: the space of a camera up to its reach, the box of an instance through its transform and the cells of a tree down to the deepest level that it asks for.
TEST_F(DebugDraw3DTest, DrawsTheObjectsOfTheSceneWhereTheyAre) {
    DebugDraw3D draw;
    Camera3D viewer;
    viewer.position = {10.0F, 0.0F, 0.0F};
    viewer.fieldOfView = math::Math::kPi / 2.0F;
    DebugShapes3D::drawCamera(draw, viewer, {.aspect = 2.0F, .distance = 5.0F}, math::Color::white(), {});
    expectBox(measure(draw), {0.0F, -5.0F, -5.0F}, {20.0F, 5.0F, -viewer.nearPlane});

    const MeshInstance3D crate = world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({})), .materials = {Material3D::create()}, .transform = math::Mat4::compose({4.0F, 0.0F, 0.0F}, math::Quat::identity(), {2.0F, 2.0F, 2.0F})});
    draw.begin(math::Vec3::right(), math::Vec3::up());
    DebugShapes3D::drawBounds(draw, *world, crate, math::Color::white(), {});
    expectBox(measure(draw), {3.0F, -1.0F, -1.0F}, {5.0F, 1.0F, 1.0F});

    spatial3d::Octree3D tree({{-8.0F, -8.0F, -8.0F}, {8.0F, 8.0F, 8.0F}}, {.maxEntries = 1});
    tree.set(1, {{1.0F, 1.0F, 1.0F}, {2.0F, 2.0F, 2.0F}});
    tree.set(2, {{-2.0F, -2.0F, -2.0F}, {-1.0F, -1.0F, -1.0F}});
    draw.begin(math::Vec3::right(), math::Vec3::up());
    DebugShapes3D::drawTree(draw, tree, {.maxDepth = 0}, math::Color::white(), {});
    EXPECT_EQ(draw.getLines().size(), 12U);
    DebugShapes3D::drawTree(draw, tree, {}, math::Color::white(), {});
    EXPECT_GT(draw.getLines().size(), 24U);
}

// The bounds of a node hold the meshes at it and below it, wherever the nodes above place them, and a node without a mesh has none.
TEST_F(DebugDraw3DTest, MeasuresTheMeshesOfANodeAndBelowIt) {
    Graphics3DPlugin& graphics = fixture.engine().getService<Graphics3DPlugin>();
    const std::shared_ptr<nodes::World> nodesWorld = fixture.engine().getService<nodes::NodesPlugin>().createWorld();
    const std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    const Mesh3D box = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
    nodes3d::Node3D root = tree->add({.position = {0.0F, 10.0F, 0.0F}});
    EXPECT_FALSE(graphics.getBounds(root));

    for (const float side : {-3.0F, 3.0F}) {
        nodes3d::Node3D child = root.add({.position = {side, 0.0F, 0.0F}});
        graphics.setMesh(child.addComponent(graphics.getMeshType()), box, {Material3D::create()});
    }

    const std::optional<math::Box3D> bounds = graphics.getBounds(root);
    ASSERT_TRUE(bounds);
    expectBox(*bounds, {-3.5F, 9.5F, -0.5F}, {3.5F, 10.5F, 0.5F});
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
