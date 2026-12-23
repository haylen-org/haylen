#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Mat4.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::graphics3d {

// The levels of detail of a streamed model, a cube with a simpler cube and a triangle below it.
class MeshLevels3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static math::Mat4 placeAt(float distance) {
        return math::Mat4::compose({0.0F, 0.0F, -distance}, {}, {1.0F, 1.0F, 1.0F});
    }

    [[nodiscard]] static std::uint32_t countIndices(const Mesh3D& mesh, std::size_t level) {
        return mesh.getSubmeshes(level).front().indexCount;
    }

    void draw() {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    test::EngineFixture fixture{test::GltfFiles::getPackageFiles()};
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    Camera3D camera;
};

// A model far away needs its triangle alone, whose mesh has the bounds of the cube from the start. The cube arrives once the camera comes near and leaves again when the budget has no room for it, while the triangle keeps drawing.
TEST_F(MeshLevels3DTest, LoadsTheLevelThatTheViewShowsAndGivesItBackToTheBudget) {
    ASSERT_TRUE(fixture.readShaders3D());
    const Model3D model = fixture.engine().getAssets().load<Model3D>("model3d", "lod.glb", core::Json{{"stream", true}});
    const Mesh3D& rock = model.getMeshes()[3];
    ASSERT_TRUE(rock.isStreamed());
    EXPECT_FLOAT_EQ(rock.getBox().max.z, 0.5F);

    const std::span<const Material3D> materials = model.getMeshMaterials(3);
    const MeshInstance3D instance = world->add({.mesh = rock, .materials = {materials.begin(), materials.end()}, .transform = placeAt(10.0F)});
    draw();
    fixture.frames(20);
    EXPECT_EQ(rock.getLoadedLevel(), 2U);
    EXPECT_EQ(countIndices(rock, 0), 3U);

    world->setTransform(instance, placeAt(2.0F));
    ASSERT_TRUE(fixture.frameUntil([&] { return rock.getLoadedLevel() == 0; }));
    EXPECT_EQ(countIndices(rock, 0), 36U);

    fixture.engine().getGraphics().setStreamingBudget(1);
    ASSERT_TRUE(fixture.frameUntil([&] { return rock.getLoadedLevel() == 2; }));
    EXPECT_EQ(countIndices(rock, 0), 3U);
}

// The arm of a character is raised while only its coarse level is here, which has no vertex on that joint. The bounds of the instance reach the arm once the level that draws it arrives, though the pose stays, and keep it after that level left, so nothing culls an arm at the edge of the screen.
TEST_F(MeshLevels3DTest, BoundsTheJointsThatOnlyAFinerLevelMoves) {
    ASSERT_TRUE(fixture.readShaders3D());
    const Model3D model = fixture.engine().getAssets().load<Model3D>("model3d", "skinned-lod.glb", core::Json{{"stream", true}});
    const Mesh3D& body = model.getMeshes()[2];
    ASSERT_TRUE(body.isStreamed());
    ASSERT_EQ(body.getLoadedLevel(), 1U);

    const std::span<const Material3D> materials = model.getMeshMaterials(2);
    const MeshInstance3D instance = world->add({.mesh = body, .materials = {materials.begin(), materials.end()}, .transform = placeAt(1.0F)});
    const std::array<math::Mat4, 2> raised{math::Mat4{}, math::Mat4::compose({0.0F, 4.0F, 0.0F}, {}, {1.0F, 1.0F, 1.0F})};
    world->setPalette(instance, raised);
    const math::Vec3 hand{0.0F, 4.1F, -1.0F};
    EXPECT_FALSE(world->getBounds(instance).contains(hand));

    draw();
    ASSERT_TRUE(fixture.frameUntil([&] { return body.getLoadedLevel() == 0; }));
    fixture.frames(1);
    EXPECT_TRUE(world->getBounds(instance).contains(hand));

    fixture.engine().getGraphics().setStreamingBudget(1);
    ASSERT_TRUE(fixture.frameUntil([&] { return body.getLoadedLevel() == 1; }));
    EXPECT_TRUE(world->getBounds(instance).contains(hand));
}

} // namespace haylen::graphics3d
