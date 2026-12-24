#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Shows the `mesh3d` components of the 3D tree of a world in the render world of the world, as the frames of the engine draw.
class MeshComponent3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        MeshData3D data;
        data.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
        data.indices = {0, 1, 2};
        mesh = Mesh3D::create(app.engine().getGraphics(), data);
        material = Material3D::create();
        world = graphics().getRenderWorld(*nodesWorld);
        tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    }

    [[nodiscard]] graphics3d::Graphics3DPlugin& graphics() {
        return app.engine().getService<graphics3d::Graphics3DPlugin>();
    }

    nodes::Component addMesh(math::Vec3 position) {
        const nodes::Component component = tree->add({.position = position}).addComponent(graphics().getMeshType());
        graphics().setMesh(component, mesh, {material});
        return component;
    }

    test::EngineFixture app;
    Mesh3D mesh;
    Material3D material;
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world;
    std::shared_ptr<nodes3d::NodeTree3D> tree;
};

// An instance shows at the world transform of its node, follows its node and its parent, hides with its node and takes the values of its component.
TEST_F(MeshComponent3DTest, ShowsAnInstanceThatFollowsItsNode) {
    const nodes::Component component = addMesh({1.0F, 2.0F, 3.0F});
    EXPECT_EQ(world->size(), 0U);

    app.frames(1);
    ASSERT_EQ(world->size(), 1U);
    EXPECT_TRUE(math::Vec3::approximately(world->getInstances().transforms[0].getTranslation(), {1.0F, 2.0F, 3.0F}));

    nodes3d::Node3D node = nodes3d::Node3D::from(component.getNode());
    nodes3d::Node3D parent = tree->add({.position = {10.0F, 0.0F, 0.0F}});
    node.setParent(parent, false);
    node.setVisible(false);
    nodes::Component changed = component;
    changed.set("tint", core::Variant::fromColor({.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}));
    app.frames(1);
    const RenderWorld3D::Instances instances = world->getInstances();
    EXPECT_TRUE(math::Vec3::approximately(instances.transforms[0].getTranslation(), {11.0F, 2.0F, 3.0F}));
    EXPECT_EQ(instances.visible[0], 0U);
    EXPECT_EQ(instances.tints[0].g, 0.0F);

    node.destroy();
    app.frames(1);
    EXPECT_EQ(world->size(), 0U);
    EXPECT_THROW(graphics().setMesh(component, Mesh3D(), {material}), std::logic_error);
}

// A mesh joins the nearest group of levels at its node or above it, at the level of its component, wherever its node moves, and the meshes of a group that leaves join the one around it.
TEST_F(MeshComponent3DTest, JoinsTheNearestGroupOfLevelsAboveIt) {
    nodes3d::Node3D block = tree->add({.name = "block"});
    nodes3d::Node3D house = block.add({.name = "house"});
    block.addComponent(graphics().getLodGroupType(), {{"screenSizes", {0.25}}});
    nodes::Component inner = house.addComponent(graphics().getLodGroupType());
    nodes::Component wall = addMesh({});
    nodes::Component joined = addMesh({});
    nodes3d::Node3D::from(wall.getNode()).setParent(house, false);
    nodes3d::Node3D::from(joined.getNode()).setParent(block, false);
    joined.set("lodGroupLevel", core::Variant::fromInteger(1));
    app.frames(1);
    ASSERT_EQ(world->getLodGroupCount(), 2U);
    const LodGroups3D& groups = world->getLodGroups();
    const RenderWorld3D::Instances instances = world->getInstances();
    ASSERT_NE(instances.getMember(0), nullptr);
    ASSERT_NE(instances.getMember(1), nullptr);
    EXPECT_EQ(groups.getGroups()[instances.getMember(0)->group].parent, instances.getMember(1)->group);
    EXPECT_EQ(instances.getMember(1)->level, 1U);

    // A level that the group lacks is refused where it is written, and the component keeps its value.
    EXPECT_THROW(joined.set("lodGroupLevel", core::Variant::fromInteger(2)), std::invalid_argument);
    EXPECT_EQ(joined.get("lodGroupLevel").getInteger(), 1);

    // Two groups trade places in one frame.
    house.setParent({}, false);
    block.setParent(house, false);
    app.frames(1);
    EXPECT_EQ(groups.getGroups()[world->getInstances().getMember(1)->group].parent, world->getInstances().getMember(0)->group);

    inner.remove();
    app.frames(1);
    EXPECT_EQ(world->getLodGroupCount(), 1U);
    EXPECT_EQ(world->getInstances().getMember(0), nullptr);
    EXPECT_NE(world->getInstances().getMember(1), nullptr);
    EXPECT_FALSE(inner.isValid());
}

// A clip group cuts the meshes and the other parts at its node and below it by planes of the space of its node, so it follows its node and leaves what stands beside it whole.
TEST_F(MeshComponent3DTest, CutsWhatStandsBelowAClipGroup) {
    nodes3d::Node3D machine = tree->add({.position = {0.0F, 2.0F, 0.0F}});
    nodes3d::Node3D cover = machine.add({});
    nodes::Component section = machine.addComponent(graphics().getClipGroupType(), {{"planes", {{0, 1, 0, 1}}}});
    nodes::Component inner = cover.addComponent(graphics().getClipGroupType(), {{"planes", {{2, 0, 0, 2}}}, {"shadows", true}});
    const nodes::Component wall = addMesh({});
    addMesh({});
    nodes3d::Node3D::from(wall.getNode()).setParent(cover, false);
    static_cast<void>(machine.addComponent(graphics().getLinesType(), {{"points", {{0, 0, 0}, {1, 0, 0}}}}));
    app.frames(1);
    world->prepareParts();
    ASSERT_EQ(world->getClipGroupCount(), 2U);
    ASSERT_EQ(world->size(), 3U);
    const ClipGroup3D outerGroup = graphics().findClipGroup(machine);
    const ClipGroup3D innerGroup = graphics().findClipGroup(cover);
    const RenderWorld3D::Instances instances = world->getInstances();
    EXPECT_EQ(instances.clipGroups[0], innerGroup);
    EXPECT_FALSE(instances.clipGroups[1].isValid());
    EXPECT_EQ(instances.clipGroups[2], outerGroup);
    EXPECT_EQ(world->getClipGroup(innerGroup).parent, outerGroup);
    EXPECT_TRUE(world->getClipGroup(innerGroup).shadows);
    EXPECT_EQ(world->getClipGroup(innerGroup).planes[0], (math::Plane3D{.normal = {1.0F, 0.0F, 0.0F}, .distance = 1.0F}));
    EXPECT_FLOAT_EQ(world->getClipGroup(outerGroup).planes[0].distance, 3.0F);

    // A scale of the node moves the plane with the surfaces, and a plane without a normal is refused where it is written.
    machine.setPosition({0.0F, 5.0F, 0.0F});
    machine.setScale({1.0F, 2.0F, 1.0F});
    app.frames(1);
    EXPECT_EQ(world->getClipGroup(outerGroup).planes[0], (math::Plane3D{.normal = {0.0F, 1.0F, 0.0F}, .distance = 7.0F}));
    EXPECT_THROW(section.set("planes", core::Variant::fromList({core::Variant::fromVec4({0.0F, 0.0F, 0.0F, 1.0F})})), std::invalid_argument);
    EXPECT_EQ(section.get("planes").getList().size(), 1U);

    // A mesh that leaves the subtree shows whole, and one whose group leaves is cut by the group around it.
    inner.remove();
    app.frames(1);
    EXPECT_EQ(world->getInstances().clipGroups[0], outerGroup);
    nodes3d::Node3D::from(wall.getNode()).setParent({}, false);
    app.frames(1);
    EXPECT_FALSE(world->getInstances().clipGroups[0].isValid());
    EXPECT_EQ(world->getClipGroupCount(), 1U);
}

// The outline of a node goes around every mesh at it and below it, before and after they show, stays with a mesh that changes and with a clone, and leaves the other nodes alone.
TEST_F(MeshComponent3DTest, OutlinesEveryMeshOfANode) {
    const RenderWorld3D::Outline outline{.width = 3.0F, .glow = 4.0F};
    nodes3d::Node3D ship = tree->add({.name = "ship"});
    const nodes::Component hull = addMesh({});
    addMesh({5.0F, 0.0F, 0.0F});
    nodes3d::Node3D::from(hull.getNode()).setParent(ship, false);
    graphics().setOutline(ship, outline);
    app.frames(1);
    EXPECT_EQ(world->getOutlinedCount(), 1U);
    EXPECT_EQ(graphics().getOutline(ship), outline);

    graphics().setMesh(hull, mesh, {material});
    nodes3d::Node3D copy = ship.clone();
    app.frames(1);
    EXPECT_EQ(world->size(), 3U);
    EXPECT_EQ(world->getOutlinedCount(), 2U);

    EXPECT_THROW(graphics().setOutline(ship, RenderWorld3D::Outline{.width = 0.0F}), std::invalid_argument);
    graphics().setOutline(ship, std::nullopt);
    EXPECT_EQ(world->getOutlinedCount(), 1U);
    EXPECT_FALSE(graphics().getOutline(ship).has_value());
    EXPECT_EQ(graphics().getOutline(copy), outline);
}

// A component refuses a setting that no instance takes as it is set, before its mesh shows too, so the frame that shows the mesh never fails on it.
TEST_F(MeshComponent3DTest, RefusesASettingBeforeItsMeshShows) {
    nodes::Component component = addMesh({});
    EXPECT_THROW(component.set("lodBias", core::Variant::fromNumber(0.0)), std::invalid_argument);
    EXPECT_THROW(component.set("lightMapPlace", core::Variant::fromVec4({0.0F, 0.0F, -1.0F, 1.0F})), std::invalid_argument);

    app.frames(1);
    ASSERT_EQ(world->size(), 1U);
    EXPECT_EQ(world->getInstances().lodBiases[0], 1.0F);
}

// Once the meshes are in place, a frame whose nodes hold still places no instance and allocates nothing in the sync, and a world that is destroyed takes the instances of its tree along.
TEST_F(MeshComponent3DTest, LeavesStillNodesAlone) {
    for (int index = 0; index < 500; ++index) {
        addMesh({static_cast<float>(index), 0.0F, 0.0F});
    }

    app.frames(1);
    ASSERT_EQ(world->size(), 500U);
    {
        const test::AllocationTracker tracker;
        graphics().syncMeshes(app.engine(), {});
        EXPECT_EQ(tracker.getTotal(), 0U);
    }

    EXPECT_THROW(graphics().setMesh(tree->add({}).addComponent(graphics().getMeshType()), mesh, {}), std::invalid_argument);
    nodesWorld->destroy();
    app.frames(1);
    EXPECT_EQ(world->size(), 0U);
}

} // namespace haylen::graphics3d
