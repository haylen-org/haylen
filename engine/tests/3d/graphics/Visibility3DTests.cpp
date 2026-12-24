#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Visibility3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Watches the box of a guard in a world that a scene draws in every frame through a camera 5 meters in front of the origin.
class Visibility3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(app.readShaders3D());
        camera.position = {0.0F, 0.0F, 5.0F};
        world = app.engine().getService<Graphics3DPlugin>().getRenderWorld(*nodesWorld);
        // clang-format off
        app.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            if (drawing) {
                engine.getService<Renderer3D>().render(world, camera);
            }
        }));
        // clang-format on
    }

    [[nodiscard]] std::vector<std::string> play() {
        told.clear();
        app.frames(3);
        return told;
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world;
    nodes3d::Node3D guard = nodesWorld->getTree<nodes3d::NodeTree3D>()->add({.name = "Guard"});
    Camera3D camera;
    std::vector<std::string> told;
    bool drawing = true;
};

TEST_F(Visibility3DTest, TellsWhenABoxComesOnTheScreenAndLeavesIt) {
    using Lines = std::vector<std::string>;
    const Visibility3D visibility(guard.addComponent(app.engine().getService<nodes::NodesPlugin>().getComponentTypes().find("visibility3d"), {{"size", {2.0F, 2.0F, 2.0F}}}));
    static_cast<void>(visibility.onEnter([this] { told.emplace_back("enter"); }));
    static_cast<void>(visibility.onExit([this] { told.emplace_back("exit"); }));
    EXPECT_FALSE(visibility.isOnScreen());
    EXPECT_EQ(play(), (Lines{"enter"}));
    EXPECT_TRUE(visibility.isOnScreen());
    EXPECT_EQ(play(), (Lines{}));

    // The box counts, not the place of the node: it stands behind the camera with a corner of the box in front of it.
    guard.setPosition({0.0F, 0.0F, 5.5F});
    EXPECT_EQ(play(), (Lines{}));
    guard.setPosition({0.0F, 0.0F, 9.0F});
    EXPECT_EQ(play(), (Lines{"exit"}));
    EXPECT_FALSE(visibility.isOnScreen());
    guard.setPosition({});
    EXPECT_EQ(play(), (Lines{"enter"}));

    // Nobody sees a node that is hidden, that shares no layer with the camera or whose world no view draws.
    guard.setVisible(false);
    EXPECT_EQ(play(), (Lines{"exit"}));
    guard.setVisible(true);
    EXPECT_EQ(play(), (Lines{"enter"}));
    camera.layers = 2;
    EXPECT_EQ(play(), (Lines{"exit"}));
    camera.layers = 1;
    EXPECT_EQ(play(), (Lines{"enter"}));
    drawing = false;
    EXPECT_EQ(play(), (Lines{"exit"}));

    // A reflection probe captures the node behind the camera, whose component counts the views into render targets, but nobody sees the faces of the capture.
    guard.setPosition({0.0F, 0.0F, 9.0F});
    nodes::Component watched = visibility.getComponent();
    watched.set("renderTargets", core::Variant::fromBool(true));
    static_cast<void>(world->addReflectionProbe({.resolution = 16}));
    drawing = true;
    ASSERT_TRUE(app.frameUntil([this] { return app.engine().getService<Renderer3D>().getStats().reflectionProbeFaces > 0; }));
    EXPECT_EQ(play(), (Lines{}));
    EXPECT_FALSE(visibility.isOnScreen());
}

// A frame draws the box before the next one tells of it, and the app may remove the node in between.
TEST_F(Visibility3DTest, TellsNothingOfANodeThatIsGone) {
    const Visibility3D visibility(guard.addComponent(app.engine().getService<nodes::NodesPlugin>().getComponentTypes().find("visibility3d")));
    static_cast<void>(visibility.onEnter([this] { told.emplace_back("enter"); }));
    ASSERT_TRUE(app.frameUntil([&visibility] { return visibility.isOnScreen(); }));
    guard.destroy();
    EXPECT_TRUE(play().empty());
}

} // namespace haylen::graphics3d
