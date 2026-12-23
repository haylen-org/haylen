#include <gtest/gtest.h>

#include <algorithm>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/TypeInspector.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Reads, edits and marks the world of a crate with a mesh and a light through the root `worlds3d` of the inspector of the debug plugin, while a camera draws the world.
class WorldInspector3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 1.0F, 6.0F};
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<graphics3d::Renderer3D>().render(shown, camera);
        }));
        // clang-format on
        crate = tree->add({.name = "crate.big"});
        body = crate.addComponent(graphics().getMeshType());
        graphics().setMesh(body, box, {material});
        fixture.frames(1);
    }

    [[nodiscard]] Graphics3DPlugin& graphics() {
        return fixture.engine().getService<Graphics3DPlugin>();
    }

    [[nodiscard]] debug::TypeInspector& inspector() {
        return fixture.engine().getService<debug::DebugPlugin>().getInspector();
    }

    // The path of a value of the world, whose key of the crate stands for `{}`.
    [[nodiscard]] std::vector<std::string> path(std::string_view inside) const {
        std::vector<std::string> keys = debug::Inspector::splitPath(inside);
        std::ranges::replace(keys, std::string("{}"), std::format("crate_big#{}", crate.getIndex()));
        keys.insert(keys.begin(), {"worlds3d", std::format("{}", nodesWorld->getNumber())});
        return keys;
    }

    // The value of a key under a path of the world, or nothing the inspector could show for a key that it does not list.
    [[nodiscard]] std::string read(std::string_view inside, std::string_view key) {
        debug::Inspector::Listing listing;
        inspector().list(path(inside), listing);
        const auto found = std::ranges::find(listing.entries, key, &debug::Inspector::Entry::key);
        return found != listing.entries.end() ? found->value : "The key is not listed.";
    }

    void set(std::string_view inside, std::string_view text) {
        inspector().set(path(inside), text);
    }

    // The instances that the draws of the frame that the device committed last drew.
    [[nodiscard]] int countInstances() {
        int instances = 0;
        for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            instances += pass.instances;
        }

        return instances;
    }

    // The instances that the selection of a path adds to the frame, one for each line that marks it.
    [[nodiscard]] int countMarks(std::string_view inside) {
        inspector().highlight({});
        fixture.frames(1);
        const int plain = countInstances();
        inspector().highlight(path(inside));
        fixture.frames(1);
        return countInstances() - plain;
    }

    test::EngineFixture fixture;
    Camera3D camera;
    Mesh3D box = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
    Material3D material = Material3D::create();
    std::shared_ptr<nodes::World> nodesWorld = fixture.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world = graphics().getRenderWorld(*nodesWorld);
    std::shared_ptr<RenderWorld3D> shown = world;
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    nodes3d::Node3D crate;
    nodes::Component body;
};

// A name with a dot stays one key of the path, and an edit reaches the node, its component and its material through their setters with their checks.
TEST_F(WorldInspector3DTest, ShowsAndEditsANodeWithItsMeshAndMaterial) {
    EXPECT_EQ(read("", "nodes"), "1 node");
    EXPECT_EQ(read("nodes.{}.mesh3d.mesh", "triangles"), "12");
    EXPECT_EQ(read("nodes.{}.mesh3d.mesh", "size"), "(1, 1, 1)");

    set("nodes.{}.position", "1, 2, 3");
    set("nodes.{}.mesh3d.castsShadows", "false");
    set("nodes.{}.mesh3d.materials.1.roughness", "0.25");
    EXPECT_TRUE(math::Vec3::approximately(crate.getPosition(), {1.0F, 2.0F, 3.0F}));
    EXPECT_FALSE(body.get("castsShadows").getBool());
    EXPECT_FLOAT_EQ(material.getOptions().roughness, 0.25F);
    EXPECT_EQ(read("nodes.{}", "position"), "(1, 2, 3)");
    EXPECT_EQ(read("nodes.{}.mesh3d.materials.1", "roughness"), "0.25");
    EXPECT_THROW(set("nodes.{}.mesh3d.materials.2.roughness", "1"), std::invalid_argument);
    EXPECT_THROW(set("nodes.{}.position", "1, 2"), std::invalid_argument);
}

// What the app adds to the render world itself takes edits of its own place, also once another instance took the slot of one that is gone, while an instance or a light of a node names the node that places it and refuses an edit that the node would undo.
TEST_F(WorldInspector3DTest, EditsTheInstancesAndLightsThatNoNodeHolds) {
    const MeshInstance3D gone = world->add({.mesh = box, .materials = {material}});
    const MeshInstance3D loose = world->add({.mesh = box, .materials = {material}});
    world->remove(gone);
    ASSERT_EQ(world->add({.mesh = box, .materials = {material}}).slot, gone.slot);
    const LightInstance3D lamp = world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 3.0F, 0.0F}});
    const std::string instance = std::format("instances.{}", loose.slot);
    const std::string light = std::format("lights.{}", lamp.slot);
    EXPECT_EQ(read(instance, "position"), "(0, 0, 0)");
    EXPECT_EQ(countMarks(instance), 12);

    set(instance + ".position", "4, 5, 6");
    set(instance + ".visible", "false");
    set(light + ".position", "1, 1, 1");
    set(light + ".intensity", "7");
    EXPECT_TRUE(math::Vec3::approximately(world->getTransform(loose).getTranslation(), {4.0F, 5.0F, 6.0F}));
    EXPECT_FALSE(world->isVisible(loose));
    EXPECT_TRUE(math::Vec3::approximately(world->getLight(lamp).position, {1.0F, 1.0F, 1.0F}));
    EXPECT_FLOAT_EQ(world->getLight(lamp).intensity, 7.0F);

    const std::string held = std::format("instances.{}", world->getInstances().slots[0]);
    EXPECT_EQ(read(held, "node"), "crate.big");
    EXPECT_THROW(set(held + ".position", "1, 1, 1"), std::invalid_argument);
}

// The selected node shows its three axes, of a line and a head of four each, and the twelve edges of the box of its mesh, in the views of its own world alone.
TEST_F(WorldInspector3DTest, MarksTheSelectedNodeInTheViewsOfItsWorld) {
    EXPECT_EQ(countMarks("nodes.{}"), 27);
    EXPECT_EQ(countMarks("nodes.{}.mesh3d.materials.1"), 27);
    EXPECT_EQ(countMarks(std::format("instances.{}", world->getInstances().slots[0])), 12);

    shown = std::make_shared<RenderWorld3D>();
    static_cast<void>(shown->add({.mesh = box, .materials = {material}}));
    EXPECT_EQ(countMarks("nodes.{}"), 0);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A node added later takes the slot of one that is gone, and the path of the old node never reaches the new one.
TEST_F(WorldInspector3DTest, NeverTakesANewNodeForTheOneThatIsGone) {
    const std::vector<std::string> old = path("nodes.{}");
    inspector().highlight(old);
    crate.destroy();
    const nodes3d::Node3D barrel = tree->add({.name = "barrel"});
    ASSERT_EQ(barrel.getIndex(), crate.getIndex());

    debug::Inspector::Listing listing;
    EXPECT_THROW(inspector().list(old, listing), std::invalid_argument);
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

} // namespace haylen::graphics3d
