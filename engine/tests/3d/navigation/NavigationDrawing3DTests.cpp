#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/NavMeshBackends3D.hpp"

namespace haylen::navigation3d {

// The `navigation3d` debug drawing: the edges, links and obstacles of a mesh, the cells of a volume, the agents of a crowd with their paths, and the drawer of the navigation plugin, which draws what the plugin follows only in views of 3D.
class NavigationDrawing3DTest : public ::testing::Test {
  protected:
    // A floor of twenty meters with a wall across its middle and a gap at one end.
    [[nodiscard]] static NavMesh3D build() {
        SourceGeometry3D source;
        const std::vector<math::Vec3> corners{{-10.0F, 0.0F, -10.0F}, {-10.0F, 0.0F, 10.0F}, {10.0F, 0.0F, 10.0F}, {10.0F, 0.0F, -10.0F}};
        const std::vector<std::uint32_t> indices{0, 1, 2, 0, 2, 3};
        source.addMesh(corners, indices);
        source.addBox({.center = {0.0F, 1.5F, -2.0F}, .rotation = math::Quat::identity(), .halfExtents = {0.25F, 1.5F, 8.0F}});
        NavMeshSettings3D settings;
        settings.agentRadius = 0.4F;
        settings.obstacles = true;
        settings.tileSize = 9.6F;
        return NavMesh3D::build(test::NavMeshBackends3D::getRecast(), source, settings);
    }

    // The open space over a floor of twenty meters, with water in its middle.
    [[nodiscard]] static NavVolume3D buildVolume() {
        SourceGeometry3D source;
        source.addBox({.center = {0.0F, -0.5F, 0.0F}, .rotation = math::Quat::identity(), .halfExtents = {10.0F, 0.5F, 10.0F}});
        source.addVolume({.outline = {{-4.0F, 0.0F, -4.0F}, {-4.0F, 0.0F, 4.0F}, {4.0F, 0.0F, 4.0F}, {4.0F, 0.0F, -4.0F}}, .bottom = 0.0F, .top = 4.0F, .area = "water"});
        NavVolume3D::Settings settings;
        settings.cellSize = 1.0F;
        settings.agentRadius = 0.5F;
        settings.bounds = math::Box3D{{-10.0F, 0.0F, -10.0F}, {10.0F, 8.0F, 10.0F}};
        return NavVolume3D::build(source, settings);
    }

    // The lines that a mesh, a volume or a crowd draws alone.
    template <typename Drawn> [[nodiscard]] static std::size_t countLines(const Drawn& drawn) {
        graphics3d::DebugDraw3D draw;
        draw.begin(math::Vec3::right(), math::Vec3::up());
        drawn.debugDraw(draw.getClient());
        return draw.getLines().size();
    }
};

// The edges of the polygons lie above the floor, an obstacle adds the twelve edges of its box, and a link adds its ends and its arcs.
TEST_F(NavigationDrawing3DTest, DrawsTheEdgesLinksAndObstaclesOfAMesh) {
    NavMesh3D mesh = build();
    graphics3d::DebugDraw3D draw;
    draw.begin(math::Vec3::right(), math::Vec3::up());
    mesh.debugDraw(draw.getClient());
    const std::size_t edges = draw.getLines().size();
    ASSERT_GT(edges, 0U);
    for (const graphics3d::DebugDraw3D::Line& line : draw.getLines()) {
        EXPECT_GT(line.from.y, 0.0F);
        EXPECT_GT(line.to.y, 0.0F);
    }

    static_cast<void>(mesh.addObstacle(NavObstacle3D::box({5.0F, 1.0F, 5.0F}, {1.0F, 1.0F, 1.0F}, 0.5F)));
    EXPECT_EQ(countLines(mesh), edges + 12U);

    static_cast<void>(mesh.addLink({.start = {-2.0F, 0.0F, 0.0F}, .end = {2.0F, 0.0F, 0.0F}, .bidirectional = false}));
    EXPECT_GT(countLines(mesh), edges + 12U);
}

// A volume draws the box it fills and the twelve edges of every open cell, thicker in an area other than `open`, under a label of the radius of its agent and its count of cells.
TEST_F(NavigationDrawing3DTest, DrawsTheCellsOfAVolumeUnderItsLabel) {
    const NavVolume3D volume = buildVolume();
    graphics3d::DebugDraw3D draw;
    draw.begin(math::Vec3::right(), math::Vec3::up());
    volume.debugDraw(draw.getClient());
    EXPECT_EQ(draw.getLines().size(), (volume.getCellCount() + 1U) * 12U);

    std::size_t regular = 0;
    for (const graphics3d::DebugDraw3D::Line& line : draw.getLines()) {
        regular += line.style.thickness > 1.0F ? 1U : 0U;
    }
    EXPECT_GT(regular, 12U);

    ASSERT_EQ(draw.getLabels().size(), 1U);
    const std::string expected = std::format("Agent radius 0.50 m, {} cells", volume.getCellCount());
    EXPECT_EQ(draw.getText(draw.getLabels()[0]), expected);
    EXPECT_FLOAT_EQ(draw.getLabels()[0].position.y, volume.getBounds().max.y);
}

// An agent draws as a cylinder with its velocity, and an agent with a target draws its path and a cross at its target.
TEST_F(NavigationDrawing3DTest, DrawsTheAgentsOfACrowdWithTheirPaths) {
    const NavMesh3D mesh = build();
    Crowd3D crowd(mesh, {.maxAgents = 4});
    static_cast<void>(crowd.addAgent({.position = {-5.0F, 0.0F, 5.0F}, .radius = 0.4F}));
    const std::size_t standing = countLines(crowd);
    ASSERT_GT(standing, 0U);

    const Crowd3D::AgentId walking = crowd.addAgent({.position = {-5.0F, 0.0F, -5.0F}, .radius = 0.4F});
    ASSERT_TRUE(crowd.setTarget(walking, {5.0F, 0.0F, -5.0F}));
    crowd.step(0.1F);
    EXPECT_GT(countLines(crowd), standing * 2U + 2U);
}

// The plugin draws the meshes, volumes and crowds it follows into a view of 3D while the drawing is on, and nothing once they are gone.
TEST_F(NavigationDrawing3DTest, DrawsWhatThePluginFollowsWhileTheDrawingIsOn) {
    test::EngineFixture fixture;
    debug::DebugPlugin& debugging = fixture.engine().getService<debug::DebugPlugin>();
    Navigation3DPlugin& navigation = fixture.engine().getService<Navigation3DPlugin>();
    auto mesh = std::make_shared<NavMesh3D>(build());
    auto volume = std::make_shared<const NavVolume3D>(buildVolume());
    auto crowd = std::make_shared<Crowd3D>(*mesh);
    static_cast<void>(crowd->addAgent({.position = {-5.0F, 0.0F, 5.0F}, .radius = 0.4F}));
    navigation.track(mesh);
    navigation.track(volume);
    navigation.track(crowd);

    graphics3d::DebugDraw3D draw;
    draw.begin(math::Vec3::right(), math::Vec3::up());
    debugging.draw(draw.getClient());
    EXPECT_TRUE(draw.getLines().empty());

    debugging.setDrawing(Navigation3DPlugin::kDrawing, true);
    debugging.draw(draw.getClient());
    EXPECT_EQ(draw.getLines().size(), countLines(*mesh) + countLines(*volume) + countLines(*crowd));
    EXPECT_EQ(draw.getLabels().size(), 1U);

    crowd.reset();
    volume.reset();
    mesh.reset();
    draw.begin(math::Vec3::right(), math::Vec3::up());
    debugging.draw(draw.getClient());
    EXPECT_TRUE(draw.getLines().empty());
}

} // namespace haylen::navigation3d
