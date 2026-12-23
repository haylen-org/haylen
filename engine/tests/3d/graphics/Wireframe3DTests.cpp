#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::graphics3d {

// The wireframes of materials: the draws that their lines take in a frame, the surfaces they replace and what they need of a mesh.
class Wireframe3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        box = Mesh3D::create(fixture.engine().getGraphics(), MeshTools3D::addBarycentrics(Primitives3D::box({}), {}).mesh);
        camera.position = {0.0F, 1.0F, 6.0F};
        static_cast<void>(world->addLight({.direction = math::Vec3{0.3F, -1.0F, -0.2F}.getNormalized(), .castsShadows = true}));
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    // The draws of a frame once the world settled, without those of the screen.
    [[nodiscard]] int countDraws() {
        fixture.frames(3);
        EXPECT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
        int draws = 0;
        for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            draws += pass.swapchain ? 0 : pass.draws;
        }

        return draws;
    }

    test::EngineFixture fixture;
    Mesh3D box;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// The lines take one more draw in the view and none in the shadow map, and lines that draw alone take the place of the surface and drop its shadow.
TEST_F(Wireframe3DTest, DrawsTheLinesInTheViewOverTheSurfaceOrInItsPlace) {
    Material3D material = Material3D::create({});
    const MeshInstance3D instance = world->add({.mesh = box, .materials = {material}});
    const int shadowed = countDraws();
    world->setCastsShadows(instance, false);
    const int unshadowed = countDraws();
    world->setCastsShadows(instance, true);
    ASSERT_LT(unshadowed, shadowed);

    material.setOptions({.wireframeWidth = 2.0F});
    EXPECT_EQ(countDraws(), shadowed + 1);
    material.setOptions({.wireframeWidth = 2.0F, .wireframeOnly = true});
    EXPECT_EQ(countDraws(), unshadowed);
    material.setOptions({});
    EXPECT_EQ(countDraws(), shadowed);
}

TEST_F(Wireframe3DTest, NamesTheCoordinatesThatAMeshLacks) {
    const Mesh3D bare = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
    static_cast<void>(world->add({.mesh = bare, .materials = {Material3D::create({.wireframeWidth = 2.0F})}}));
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("Give them to the data of the mesh with \"meshTools.addBarycentrics\""), std::string::npos);
}

// A shader of an app reads the coordinates in the view and in the shadow map, and names what a mesh without them lacks.
TEST_F(Wireframe3DTest, GivesTheCoordinatesToTheShadersThatReadThem) {
    const graphics::Shader edges = graphics::Shader::parse(test::MaterialShaders::read("surface-edges"));
    const Material3D material = Material3D::create({.shader = edges});
    static_cast<void>(world->add({.mesh = box, .materials = {material}}));
    EXPECT_GE(countDraws(), 2);

    const Mesh3D bare = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
    static_cast<void>(world->add({.mesh = bare, .materials = {material}}));
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("reads the barycentric coordinates of its mesh, which the mesh lacks"), std::string::npos);
}

TEST_F(Wireframe3DTest, DrawsTheLinesOfAFrameThatRepeatsWithoutAllocating) {
    const Material3D material = Material3D::create({.wireframeWidth = 1.5F});
    for (int index = 0; index < 8; ++index) {
        const float mirror = index % 2 == 0 ? 1.0F : -1.0F;
        static_cast<void>(world->add({.mesh = box, .materials = {material}, .transform = math::Mat4::compose({static_cast<float>(index) * 0.5F - 2.0F, 0.0F, 0.0F}, math::Quat::identity(), {mirror, 1.0F, 1.0F})}));
    }

    fixture.frames(5);
    const test::AllocationTracker drawn;
    fixture.frames(10);
    const std::size_t lined = drawn.getTotal();

    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([](core::Engine&) {}));
    // clang-format on
    fixture.frames(5);
    const test::AllocationTracker empty;
    fixture.frames(10);
    EXPECT_EQ(lined, empty.getTotal());
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::graphics3d
