#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/3d/terrain/TerrainTiles3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::terrain3d {

// Draws terrains of `terrain3d` components in the render world of their tree for a viewer and drops rays on them in its physics world.
class TerrainComponent3DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    // A flat terrain of 65 samples over 64 meters at a height, with chunks of 8 cells.
    [[nodiscard]] static std::shared_ptr<Terrain3D> makeFlat(float height) {
        auto terrain = std::make_shared<Terrain3D>(Terrain3D::Options{.resolution = 65, .size = 64.0F, .height = 40.0F, .chunkCells = 8});
        terrain->setHeights(std::vector<float>(65U * 65U, height));
        return terrain;
    }

    [[nodiscard]] Terrain3DPlugin& terrains() {
        return app.engine().getService<Terrain3DPlugin>();
    }

    [[nodiscard]] nodes::Component add(math::Vec3 position, const core::Json& options = core::Json::object()) {
        return tree->add({.position = position}).addComponent(terrains().getTerrainType(), options);
    }

    // Shows the render world to a viewer, as a view that draws it does.
    void show(math::Vec3 viewer) {
        world->seeParts({.world = world, .camera = camera, .viewer = viewer});
        world->prepareParts();
    }

    // Plays a frame and shows the render world to a viewer.
    void look(math::Vec3 viewer) {
        app.frames(1, kStep);
        show(viewer);
    }

    // Looks until the condition holds, since the chunks build on the task pool, and returns false once the bound of `EngineFixture::frameUntil` passed.
    [[nodiscard]] bool lookUntil(math::Vec3 viewer, const std::function<bool()>& condition) {
        look(viewer);
        // clang-format off
        return app.frameUntil([this, viewer, &condition] {
            show(viewer);
            return condition();
        });
        // clang-format on
    }

    // Looks until the chunks cover an area.
    void lookUntilCovered(math::Vec3 viewer, float area) {
        ASSERT_TRUE(lookUntil(viewer, [this, area] { return getCovered() == area; })) << "The chunks cover " << getCovered() << " square meters instead of " << area << ".";
    }

    // The box of an instance of the world.
    [[nodiscard]] math::Box3D getBounds(std::size_t index) const {
        const graphics3d::RenderWorld3D::Instances instances = world->getInstances();
        const math::Box3D& box = instances.meshes[index].getBox();
        const math::Vec3 place = instances.transforms[index].getTranslation();
        return {.min = box.min + place, .max = box.max + place};
    }

    // The area on the ground that the instances of the world cover.
    [[nodiscard]] float getCovered() const {
        float covered = 0.0F;
        for (std::size_t index = 0; index < world->size(); ++index) {
            const math::Box3D bounds = getBounds(index);
            covered += (bounds.max.x - bounds.min.x) * (bounds.max.z - bounds.min.z);
        }

        return covered;
    }

    // The height that a ray straight down meets in the physics world.
    [[nodiscard]] std::optional<float> dropRay(float x, float z) const {
        const std::optional<physics3d::RaycastHit3D> hit = physics->raycast(math::Ray3D{{x, 100.0F, z}, {0.0F, -1.0F, 0.0F}});
        return hit ? std::optional<float>(hit->hit.point.y) : std::nullopt;
    }

    // Steps the physics world and plays a frame, as an app does, until the condition holds, and returns false once the bound of `EngineFixture::frameUntil` passed.
    [[nodiscard]] bool stepUntil(const std::function<bool()>& condition) {
        // clang-format off
        return app.frameUntil([this, &condition] {
            if (condition()) {
                return true;
            }

            physics->step(static_cast<float>(kStep));
            return false;
        });
        // clang-format on
    }

    [[nodiscard]] static std::string toBytes(std::span<const std::uint16_t> values) {
        std::string bytes;
        for (const std::uint16_t value : values) {
            bytes.push_back(static_cast<char>(value & 0xFFU));
            bytes.push_back(static_cast<char>(value >> 8U));
        }

        return bytes;
    }

    // A terrain of 5 samples on a side whose 16-bit heights climb to 10 meters at the last one.
    [[nodiscard]] static std::string makeRamp() {
        std::vector<std::uint16_t> heights(25, 0);
        heights.back() = 0xFFFFU;
        return toBytes(heights);
    }

    // clang-format off
    test::EngineFixture app{{
        {"content/world/ramp.terrain3d", R"({"resolution": 5, "size": 8, "height": 10, "chunkCells": 4, "heights": "ramp.r16"})"},
        {"content/world/ramp.r16", makeRamp()},
        {"content/world/short.terrain3d", R"({"resolution": 9, "size": 8, "chunkCells": 4, "heights": "ramp.r16"})"},
    }};
    // clang-format on
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<graphics3d::RenderWorld3D> world = app.engine().getService<graphics3d::Graphics3DPlugin>().getRenderWorld(*nodesWorld);
    std::shared_ptr<physics3d::PhysicsWorld3D> physics = app.engine().getService<physics3d::Physics3DPlugin>().getWorld(*nodesWorld);
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    graphics3d::Camera3D camera;
};

// The terrain draws whole at its node, with more chunks near the viewer than far from it, follows the node and leaves with it.
TEST_F(TerrainComponent3DTest, DrawsItsGroundAroundTheViewerAtItsNode) {
    nodes::Component ground = add({100.0F, 0.0F, 0.0F});
    terrains().setTerrain(ground, makeFlat(3.0F));
    lookUntilCovered({101.0F, 5.0F, 1.0F}, 64.0F * 64.0F);
    const std::size_t close = world->size();

    lookUntilCovered({2000.0F, 5.0F, 1.0F}, 64.0F * 64.0F);
    EXPECT_GT(close, 1U);
    ASSERT_TRUE(lookUntil({2000.0F, 5.0F, 1.0F}, [this] { return world->size() == 1U; }));
    EXPECT_EQ(getBounds(0).min, (math::Vec3{100.0F, 3.0F, 0.0F}));

    nodes3d::Node3D::from(ground.getNode()).setPosition({200.0F, 1.0F, 0.0F});
    look({2000.0F, 5.0F, 1.0F});
    EXPECT_EQ(getBounds(0).min, (math::Vec3{200.0F, 4.0F, 0.0F}));

    nodes3d::Node3D::from(ground.getNode()).destroy();
    look({2000.0F, 5.0F, 1.0F});
    EXPECT_EQ(world->size(), 0U);
    EXPECT_EQ(world->getPartCount(), 0U);
}

// The ground that shows covers the whole terrain in every frame while its detail follows the viewer, so no frame opens a gap, and chunks that still build ask for frames only while a view draws them.
TEST_F(TerrainComponent3DTest, NeverOpensAGapWhileItsDetailChanges) {
    terrains().setTerrain(add({}), makeFlat(0.0F));
    lookUntilCovered({1.0F, 2.0F, 1.0F}, 64.0F * 64.0F);
    for (int step = 0; step < 60; ++step) {
        look({static_cast<float>(step), 2.0F, 1.0F});
        ASSERT_EQ(getCovered(), 64.0F * 64.0F) << "The ground has a gap in the step " << step << ".";
    }

    look({1.0F, 2.0F, 63.0F});
    EXPECT_TRUE(tree->getComponents().isAnimating());
    app.frames(1, kStep);
    EXPECT_FALSE(tree->getComponents().isAnimating());
}

// The chunks travel to the shape of the next level by their distance from the viewer, so the viewer that their material holds and the places of the chunks move together in the frame where the origin of a large world moves.
TEST_F(TerrainComponent3DTest, KeepsTheViewerAndTheChunksInOneOriginAsItMoves) {
    ASSERT_TRUE(app.readShaders3D());
    graphics3d::Material3D::Options options;
    options.shader = app.engine().getService<graphics3d::Graphics3DPlugin>().getShaders().getSurface("terrain");
    const nodes::Component ground = add({});
    terrains().setMaterial(ground, graphics3d::Material3D::create(options));
    terrains().setTerrain(ground, makeFlat(3.0F));
    lookUntilCovered({40.0F, 5.0F, 1.0F}, 64.0F * 64.0F);

    // clang-format off
    const auto readOffset = [this] {
        const graphics3d::RenderWorld3D::Instances instances = world->getInstances();
        const std::vector<float> viewers = instances.materials[0][0].get("terrain_viewers");
        EXPECT_EQ(viewers[3], 1.0F);
        EXPECT_EQ(viewers[7], 0.0F);
        return math::Vec3{viewers[0], viewers[1], viewers[2]} - instances.transforms[0].getTranslation();
    };
    // clang-format on
    const math::Vec3 offset = readOffset();
    tree->shiftOrigin({1000.0, 0.0, 0.0});
    look({-960.0F, 5.0F, 1.0F});
    EXPECT_EQ(readOffset(), offset);
    EXPECT_LT(world->getInstances().transforms[0].getTranslation().x, -900.0F);
}

// The collider holds from the first frame, follows an edit of the ground and stays in its place of the world as the origin moves.
TEST_F(TerrainComponent3DTest, CollidesWithTheGroundThatTheAppEdits) {
    const std::shared_ptr<Terrain3D> terrain = makeFlat(3.0F);
    const nodes::Component ground = add({10.0F, 0.0F, 0.0F}, {{"collider", true}});
    terrains().setTerrain(ground, terrain);
    app.frames(1, kStep);
    EXPECT_NEAR(dropRay(20.0F, 10.0F).value_or(-1.0F), 3.0F, 0.01F);
    EXPECT_EQ(terrains().getBodies(ground).size(), 1U);

    terrain->setHeights(std::vector<float>(65U * 65U, 7.0F));
    ASSERT_TRUE(app.frameUntil([this] { return dropRay(20.0F, 10.0F).value_or(0.0F) > 6.0F; }));
    EXPECT_NEAR(dropRay(20.0F, 10.0F).value_or(-1.0F), 7.0F, 0.01F);

    tree->shiftOrigin({1000.0, 0.0, 0.0});
    EXPECT_NEAR(terrain->getHeight(-980.0F, 10.0F).value_or(-1.0F), 7.0F, 0.01F);
    app.frames(1, kStep);
    EXPECT_NEAR(dropRay(-980.0F, 10.0F).value_or(-1.0F), 7.0F, 0.01F);
    EXPECT_FALSE(dropRay(20.0F, 10.0F).has_value());
}

// A crate that sleeps on the ground falls into the crater that the app digs under it, and one at the other end of the same ground never wakes.
TEST_F(TerrainComponent3DTest, WakesWhatRestsOnTheGroundThatChanges) {
    const std::shared_ptr<Terrain3D> terrain = makeFlat(3.0F);
    terrains().setTerrain(add({}, {{"collider", true}}), terrain);
    const std::shared_ptr<const physics3d::CollisionShape3D> shape = physics->getBackend().createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {0.5F, 0.5F, 0.5F}}});
    app.frames(1, kStep);
    const physics3d::Body3D crate = physics->addBody({.shape = shape, .position = {20.5F, 3.3F, 20.5F}});
    const physics3d::Body3D other = physics->addBody({.shape = shape, .position = {55.5F, 3.3F, 55.5F}});
    ASSERT_TRUE(stepUntil([&] { return !crate.isAwake() && !other.isAwake(); }));

    for (int row = 17; row <= 24; ++row) {
        for (int column = 17; column <= 24; ++column) {
            terrain->setSample(column, row, 0.0F);
        }
    }

    bool disturbed = false;
    // clang-format off
    EXPECT_TRUE(stepUntil([&] {
        disturbed = disturbed || other.isAwake();
        return crate.getPosition().y < 1.0F;
    }));
    // clang-format on
    EXPECT_FALSE(disturbed);
}

// The tiles that the app places draw and collide, and the ones that it lets go of leave both worlds.
TEST_F(TerrainComponent3DTest, FollowsTheTilesThatTheAppStreams) {
    auto tiles = std::make_shared<TerrainTiles3D>(TerrainTiles3D::Options{.tile = {.resolution = 17, .size = 16.0F, .chunkCells = 8}, .loadRadius = 4.0F, .unloadRadius = 8.0F});
    const nodes::Component ground = add({}, {{"collider", true}});
    terrains().setTiles(ground, tiles);
    for (const TerrainTiles3D::Key key : tiles->update({8.0F, 0.0F, 8.0F}).wanted) {
        tiles->place(key, std::make_shared<Terrain3D>(tiles->makeTileOptions(key)));
    }

    lookUntilCovered({8.0F, 2.0F, 8.0F}, 16.0F * 16.0F);
    EXPECT_TRUE(dropRay(8.0F, 8.0F).has_value());

    static_cast<void>(tiles->update({500.0F, 0.0F, 8.0F}));
    lookUntilCovered({500.0F, 2.0F, 8.0F}, 0.0F);
    EXPECT_FALSE(dropRay(8.0F, 8.0F).has_value());
}

// A `.terrain3d` file loads through the property, a clone gets a ground of its own, and a file whose heights do not fit says how many bytes they take.
TEST_F(TerrainComponent3DTest, LoadsItsGroundFromAFile) {
    const nodes::Component ground = add({}, {{"terrain", "world/ramp.terrain3d"}});
    const std::shared_ptr<Terrain3D> loaded = terrains().getTerrain(ground);
    ASSERT_NE(loaded, nullptr);
    EXPECT_FLOAT_EQ(loaded->getSample(4, 4), 10.0F);

    const nodes3d::Node3D twin = nodes3d::Node3D::from(ground.getNode()).clone();
    const std::shared_ptr<Terrain3D> copied = terrains().getTerrain(twin.findComponent(terrains().getTerrainType()));
    ASSERT_NE(copied, nullptr);
    copied->setSample(4, 4, 1.0F);
    EXPECT_FLOAT_EQ(loaded->getSample(4, 4), 10.0F);

    try {
        static_cast<void>(add({}, {{"terrain", "world/short.terrain3d"}}));
        FAIL() << "The terrain loaded from heights that do not fit it.";
    } catch (const std::exception& error) {
        EXPECT_NE(std::string(error.what()).find("take 162 bytes, but it was given 50"), std::string::npos) << error.what();
    }
}

// Two components cannot hold one terrain, since it lies at the place of its node.
TEST_F(TerrainComponent3DTest, RefusesATerrainThatAnotherComponentHolds) {
    const std::shared_ptr<Terrain3D> terrain = makeFlat(0.0F);
    const nodes::Component first = add({});
    const nodes::Component second = add({80.0F, 0.0F, 0.0F});
    terrains().setTerrain(first, terrain);
    EXPECT_THROW(terrains().setTerrain(second, terrain), std::invalid_argument);
    terrains().setTerrain(first, nullptr);
    EXPECT_NO_THROW(terrains().setTerrain(second, terrain));
}

} // namespace haylen::terrain3d
